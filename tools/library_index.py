import argparse
import posixpath
import re
import struct
import sys
import unicodedata
from collections import Counter
from dataclasses import dataclass, field, replace
from pathlib import Path, PurePosixPath

MAGIC = b"EMDB"
VERSION = 3
HEADER_SIZE = 128
SECTION_ALIGNMENT = 4
NONE = 0xFFFF
MAX_U8 = 0xFF
MAX_U16 = 0xFFFF
MAX_U32 = 0xFFFFFFFF
MAX_CHAPTERS = 255
UNKNOWN_ARTIST = "Unknown Artist"
UNKNOWN_ALBUM = "Unknown Album"
UNKNOWN_GENRE = "Unknown Genre"
AUDIO_SUFFIXES = {".flac", ".ogg", ".opus", ".mp3", ".m4a", ".m4b", ".wav", ".wma", ".ape", ".dsf",
                  ".dff", ".qoa"}
PLAYLIST_SUFFIXES = {".m3u", ".m3u8"}
URL_MARKER = "://"
SPOKEN_FOLDERS = {b"audiobooks", b"audiobook", b"podcasts", b"podcast"}
INTERNAL_FOLDER = ":internal"
FOLDERS_NAME = "folders.bin"
FOLDERS_MAGIC = b"EMMF"
FOLDERS_VERSION = 1
FOLDERS_MAX = 32
FNV_OFFSET = 2166136261
FNV_PRIME = 16777619

HEADER_PREFIX = struct.Struct("<4sHH")
SECTION_ENTRY = struct.Struct("<IIHH")
TRACK_RECORD = struct.Struct("<IIHHHHIBBH")
ALBUM_RECORD = struct.Struct("<IHHHHHH")
GROUP_RECORD = struct.Struct("<IIHH")
FOLDER_RECORD = struct.Struct("<IHHIHH")
INDEX_RECORD = struct.Struct("<H")
FOLDERS_HEAD = struct.Struct("<4sBBH")
FOLDERS_KEYS = struct.Struct(f"<{FOLDERS_MAX}I")
FOLDERS_CHECK = struct.Struct("<I")
FOLDERS_CHECKED_BYTES = FOLDERS_HEAD.size + FOLDERS_KEYS.size
FOLDERS_BYTES = FOLDERS_CHECKED_BYTES + FOLDERS_CHECK.size

LEADING_ARTICLE = re.compile(r"^the\s+(?=\S)")
DISC_TRACK_PREFIX = re.compile(r"^(\d+)-(\d+)\s*-\s*")
TRACK_PREFIX = re.compile(r"^(\d+)\s*[-.]\s*")
LEADING_NUMBER = re.compile(r"\s*(\d+)")
LEADING_YEAR = re.compile(r"\s*(\d{4})")


@dataclass
class TrackInfo:
    path: str
    title: str
    artist: str
    album_artist: str
    album: str
    genre: str
    year: int
    disc: int
    number: int
    duration_ms: int
    album_artist_guessed: bool = False
    chapters: int = 0
    track_gain: int = 0
    album_gain: "int | None" = None


@dataclass
class Album:
    title: str
    album_artist: int
    genre: int
    year: int
    first_track: int = 0
    track_count: int = 0
    spoken: int = 0


@dataclass
class Group:
    name: str
    albums: list = field(default_factory=list)


@dataclass
class Folder:
    name: str
    parent: int
    subfolders: list = field(default_factory=list)
    tracks: list = field(default_factory=list)


@dataclass
class RawPlaylist:
    name: str
    folder: str
    entries: list


@dataclass
class Playlist:
    name: str
    tracks: list = field(default_factory=list)
    unresolved: int = 0


@dataclass
class LibraryModel:
    tracks: list
    track_albums: list
    track_artists: list
    track_genres: list
    track_folders: list
    albums: list
    artists: list
    album_artists: list
    genres: list
    folders: list
    title_order: list
    playlists: list = field(default_factory=list)
    music_tracks: int = 0
    music_albums: int = 0
    music_artists: int = 0
    music_album_artists: int = 0
    music_genres: int = 0


def sort_key(text):
    decomposed = unicodedata.normalize("NFKD", text)
    stripped = "".join(character for character in decomposed if not unicodedata.combining(character))
    return LEADING_ARTICLE.sub("", stripped.casefold().strip())


NATURAL_RUNS = re.compile(r"[0-9]+|[^0-9]+")


def natural_sort_key(text):
    folded = sort_key(text)
    tokens = []
    for match in NATURAL_RUNS.finditer(folded):
        run = match.group()
        if "0" <= run[0] <= "9":
            significant = run.lstrip("0") or "0"
            tokens.append((1, len(significant), significant))
        else:
            tokens.append((0, run))
    return tuple(tokens)


def parse_number(text):
    match = LEADING_NUMBER.match(text)
    return int(match.group(1)) if match else 0


def parse_year(text):
    match = LEADING_YEAR.match(text)
    return int(match.group(1)) if match else 0


def numbers_from_filename(stem):
    disc_track = DISC_TRACK_PREFIX.match(stem)
    if disc_track:
        return int(disc_track.group(1)), int(disc_track.group(2))
    track = TRACK_PREFIX.match(stem)
    return (0, int(track.group(1))) if track else (0, 0)


def title_from_filename(stem):
    for pattern in (DISC_TRACK_PREFIX, TRACK_PREFIX):
        match = pattern.match(stem)
        if match:
            return stem[match.end():]
    return stem


def first_tag(tags, key):
    for value in tags.get(key, []):
        if str(value).strip():
            return str(value).strip()
    return ""


def folder_album(path):
    return "" if str(path.parent) == INTERNAL_FOLDER else path.parent.name


def chapter_count(audio):
    chapters = getattr(audio, "chapters", None)
    if not chapters:
        return 0
    starts = [chapter.start for chapter in chapters]
    if any(later < earlier for earlier, later in zip(starts, starts[1:])):
        return 0
    return min(len(chapters), MAX_CHAPTERS)


GAIN_TEXT = re.compile(r"([+-]?)([0-9]*)(?:\.([0-9]*))?")
GAIN_LIMIT = 127


def parse_gain(text):
    """A ReplayGain tag such as "-7.89 dB" in half decibels, or None without a number."""
    match = GAIN_TEXT.match(text)
    whole, fraction = match.group(2), match.group(3) or ""
    if not whole and not fraction:
        return None
    value = 0
    for digit in whole:
        value = value * 10 + int(digit) if value < 1000 else value
    hundredths = value * 100 + int((fraction + "00")[:2])
    half = min((hundredths + 25) // 50, GAIN_LIMIT)
    return -half if match.group(1) == "-" else half


def track_from_tags(relative_path, tags, duration_seconds, chapters=0):
    path = PurePosixPath(relative_path)
    file_disc, file_number = numbers_from_filename(path.stem)
    artist = first_tag(tags, "artist")
    album_artist = first_tag(tags, "albumartist")
    album = first_tag(tags, "album")
    version = first_tag(tags, "albumversion")
    return TrackInfo(
        path=relative_path,
        title=first_tag(tags, "title") or title_from_filename(path.stem),
        artist=artist or album_artist or UNKNOWN_ARTIST,
        album_artist=album_artist or artist or UNKNOWN_ARTIST,
        album=f"{album} ({version})" if album and version
        else album or folder_album(path) or UNKNOWN_ALBUM,
        genre=first_tag(tags, "genre") or UNKNOWN_GENRE,
        year=parse_year(first_tag(tags, "date")),
        disc=min(parse_number(first_tag(tags, "discnumber")) or file_disc or 1, MAX_U8),
        number=min(parse_number(first_tag(tags, "tracknumber")) or file_number, MAX_U8),
        duration_ms=min(round(duration_seconds * 1000), MAX_U32),
        album_artist_guessed=not album_artist,
        chapters=chapters,
        track_gain=parse_gain(first_tag(tags, TRACK_GAIN_KEY)) or 0,
        album_gain=parse_gain(first_tag(tags, ALBUM_GAIN_KEY)),
    )


def nfc(text):
    return unicodedata.normalize("NFC", text)


HIDDEN_CONTROLS = [code for code in range(0x20) if code not in range(0x09, 0x0E) and code < 0x1C]
HIDDEN_MARKS = [0x7F, 0xFEFF, 0x2060, 0xFFFE, 0xFFFF, *range(0x200B, 0x2010)]
ODD_SPACES = [*range(0x2000, 0x200B), 0x2028, 0x2029, 0x202F, 0x205F]
TAG_TEXT_FIXES = {
    **{code: bytes([code]).decode("cp1252", "ignore") for code in range(0x80, 0xA0)},
    **{code: None for code in HIDDEN_CONTROLS + HIDDEN_MARKS},
    **{code: " " for code in ODD_SPACES},
}


def tag_text(text):
    return nfc(text.translate(TAG_TEXT_FIXES))


FIELDS = ("title", "artist", "albumartist", "album", "genre", "date", "discnumber", "tracknumber")
ID3_FRAMES = ("TIT2", "TPE1", "TPE2", "TALB", "TCON", "TDRC", "TPOS", "TRCK")
MP4_ATOMS = ("\xa9nam", "\xa9ART", "aART", "\xa9alb", "\xa9gen", "\xa9day", "disk", "trkn")
APE_KEYS = ("title", "artist", "album artist", "album", "genre", "year", "disc", "track")
VERSION_KEY = "albumversion"
TRACK_GAIN_KEY = "replaygain_track_gain"
ALBUM_GAIN_KEY = "replaygain_album_gain"
USER_KEYS = (VERSION_KEY, TRACK_GAIN_KEY, ALBUM_GAIN_KEY)
ASF_KEYS = ("Title", "Author", "WM/AlbumArtist", "WM/AlbumTitle", "WM/Genre", "WM/Year",
            "WM/PartOfSet", "WM/TrackNumber")


def id3_values(tags):
    values = {}
    for field_name, frame_id in zip(FIELDS, ID3_FRAMES):
        frame = tags.get(frame_id)
        if frame is not None:
            values[field_name] = frame.genres if frame_id == "TCON" else [str(text) for text in frame.text]
    for frame in tags.getall("TXXX"):
        if frame.desc.lower() in USER_KEYS:
            values.setdefault(frame.desc.lower(), []).extend(str(text) for text in frame.text)
    return values


def mp4_text(value):
    return str(value[0]) if isinstance(value, tuple) else str(value)


def mp4_values(tags):
    values = {}
    for field_name, atom in zip(FIELDS, MP4_ATOMS):
        if atom in tags:
            values[field_name] = [mp4_text(value) for value in tags[atom]]
    for key, value in tags.items():
        name = key.split(":", 2)[-1].lower()
        if key.startswith("----:") and name in USER_KEYS:
            values.setdefault(name, []).extend(bytes(text).decode("utf-8", "replace")
                                               for text in value)
    return values


def ape_values(tags):
    by_key = {key.lower(): value for key, value in tags.items()}
    values = {}
    for field_name, key in zip((*FIELDS, *USER_KEYS), (*APE_KEYS, *USER_KEYS)):
        value = by_key.get(key)
        if value is not None and value.kind == 0:
            values[field_name] = list(value)
    return values


def asf_values(tags):
    values = {}
    for field_name, key in zip(FIELDS, ASF_KEYS):
        if key in tags:
            values[field_name] = [str(value) for value in tags[key]]
    return values


def vorbis_values(tags):
    values = {}
    for key, value in tags:
        values.setdefault(key.lower(), []).append(value)
    return {field_name: values[field_name] for field_name in (*FIELDS, *USER_KEYS)
            if field_name in values}


def raw_tag_values(tags):
    from mutagen.apev2 import APEv2
    from mutagen.asf import ASFTags
    from mutagen.id3 import ID3
    from mutagen.mp4 import MP4Tags
    if isinstance(tags, ID3):
        return id3_values(tags)
    if isinstance(tags, MP4Tags):
        return mp4_values(tags)
    if isinstance(tags, APEv2):
        return ape_values(tags)
    if isinstance(tags, ASFTags):
        return asf_values(tags)
    return vorbis_values(tags)


def normalized_tags(audio):
    if audio is None or audio.tags is None:
        return {}
    return {key: [tag_text(value) for value in values] for key, values in raw_tag_values(audio.tags).items()}


def music_path(prefix, relative):
    text = relative.as_posix()
    if not prefix:
        return text
    return prefix if text == "." else f"{prefix}/{text}"


def qoa_duration(path):
    with open(path, "rb") as handle:
        data = handle.read(16)
    if len(data) < 16 or data[:4] != b"qoaf":
        raise ValueError("not a QOA file")
    samples = struct.unpack(">I", data[4:8])[0]
    rate = int.from_bytes(data[9:12], "big")
    if samples == 0 or data[8] == 0 or rate == 0:
        raise ValueError("invalid QOA header")
    return samples / rate


def read_track(root, path, prefix=""):
    if path.suffix.casefold() == ".qoa":
        return track_from_tags(nfc(music_path(prefix, path.relative_to(root))), {},
                               qoa_duration(path))
    from mutagen import File
    from tag_skim import open_skimming
    with open_skimming(path) as handle:
        audio = File(handle)
    duration = audio.info.length if audio is not None else 0.0
    relative = music_path(prefix, path.relative_to(root))
    return track_from_tags(nfc(relative), normalized_tags(audio), duration, chapter_count(audio))


def parse_m3u(text):
    lines = (line.strip() for line in text.splitlines())
    return [line for line in lines if line and not line.startswith("#")]


def decode_playlist(data):
    try:
        return data.decode("utf-8-sig")
    except UnicodeDecodeError:
        return data.decode("cp1252", errors="replace")


def path_parts(path):
    return [part.casefold() for part in path.split("/") if part not in ("", ".", "..")]


def common_suffix_length(first, second):
    length = 0
    while length < min(len(first), len(second)) and first[-1 - length] == second[-1 - length]:
        length += 1
    return length


class PathIndex:
    def __init__(self, paths):
        self.exact = {path.casefold(): index for index, path in enumerate(paths)}
        self.by_name = {}
        for index, path in enumerate(paths):
            parts = path_parts(path)
            self.by_name.setdefault(parts[-1], []).append((parts, index))

    def resolve(self, entry, playlist_folder):
        if URL_MARKER in entry:
            return None
        normalized = entry.replace("\\", "/")
        for candidate in (posixpath.join(playlist_folder, normalized), normalized):
            index = self.exact.get(posixpath.normpath(candidate).casefold())
            if index is not None:
                return index
        return self.resolve_by_suffix(path_parts(normalized))

    def resolve_by_suffix(self, parts):
        if not parts:
            return None
        scored = sorted(((common_suffix_length(parts, candidate), index)
                         for candidate, index in self.by_name.get(parts[-1], [])), reverse=True)
        if not scored or (len(scored) > 1 and scored[0][0] == scored[1][0]):
            return None
        return scored[0][1]


def resolve_playlists(raw_playlists, tracks):
    paths = PathIndex([track.path for track in tracks])
    playlists = []
    for raw in raw_playlists:
        playlist = Playlist(raw.name)
        for entry in raw.entries:
            index = paths.resolve(entry, raw.folder)
            if index is None:
                playlist.unresolved += 1
            else:
                playlist.tracks.append(index)
        playlists.append(playlist)
    return sorted(playlists, key=lambda playlist: (sort_key(playlist.name), playlist.name))


def spoken_of(track):
    parts = track.path.lstrip("/").split("/")
    return int(len(parts) > 1 and parts[0].encode("utf-8").lower() in SPOKEN_FOLDERS)


class NameIndex:
    def __init__(self, entries):
        displays = {}
        for spoken, name in entries:
            displays.setdefault((spoken, sort_key(name)), name)
        ordered = sorted(displays.items(), key=lambda item: (item[0], item[1]))
        self.names = [display for _, display in ordered]
        self.positions = {key: position for position, (key, _) in enumerate(ordered)}
        self.music = sum(1 for (spoken, _), _ in ordered if not spoken)

    def index_of(self, spoken, name):
        return self.positions[(spoken, sort_key(name))]


def album_key(track):
    return spoken_of(track), sort_key(track.album_artist), sort_key(track.album)


def track_order_key(track):
    return track.disc, track.number, sort_key(track.title)


def build_albums(tracks, album_artists, genres):
    grouped = {}
    for track in tracks:
        grouped.setdefault(album_key(track), []).append(track)
    albums = []
    for members in grouped.values():
        years = [track.year for track in members if track.year]
        genre = Counter(track.genre for track in members).most_common(1)[0][0]
        spoken = spoken_of(members[0])
        albums.append((Album(members[0].album,
                             album_artists.index_of(spoken, members[0].album_artist),
                             genres.index_of(spoken, genre), min(years) if years else 0,
                             spoken=spoken),
                       sorted(members, key=track_order_key)))
    albums.sort(key=lambda pair: (pair[0].spoken, sort_key(pair[0].title),
                                  sort_key(album_artists.names[pair[0].album_artist])))
    return albums


def chronological(albums, indices):
    return sorted(indices, key=lambda index: (albums[index].year, sort_key(albums[index].title)))


def build_groups(index, albums, album_tracks, membership, order):
    groups = [Group(name) for name in index.names]
    for album_position, tracks in enumerate(album_tracks):
        for group_position in sorted({index.index_of(spoken_of(track), membership(track))
                                      for track in tracks}):
            groups[group_position].albums.append(album_position)
    for group in groups:
        group.albums = order(albums, group.albums)
    return groups


def build_folders(tracks):
    tree = {"children": {}, "tracks": []}
    for position, track in enumerate(tracks):
        node = tree
        for part in PurePosixPath(track.path).parts[:-1]:
            node = node["children"].setdefault(part, {"children": {}, "tracks": []})
        node["tracks"].append(position)
    folders = []
    add_folder(folders, tree, "", NONE, tracks)
    return folders


def add_folder(folders, node, name, parent, tracks):
    position = len(folders)
    folder = Folder(name, parent)
    folders.append(folder)
    for child_name in sorted(node["children"], key=lambda child: (sort_key(child), child)):
        folder.subfolders.append(add_folder(folders, node["children"][child_name], child_name,
                                            position, tracks))
    same_album = len({album_key(tracks[index]) for index in node["tracks"]}) <= 1
    folder.tracks = sorted(
        node["tracks"],
        key=lambda index: (tracks[index].disc if same_album else 0,
                           tracks[index].number if same_album else 0,
                           natural_sort_key(PurePosixPath(tracks[index].path).name)))
    return position


def folder_of_tracks(folders, track_count):
    owners = [0] * track_count
    for position, folder in enumerate(folders):
        for track in folder.tracks:
            owners[track] = position
    return owners


def alphabetical(albums, indices):
    return sorted(indices, key=lambda index: sort_key(albums[index].title))


def order_tracks(album_pairs):
    tracks, track_albums = [], []
    for position, (album, members) in enumerate(album_pairs):
        album.first_track, album.track_count = len(tracks), len(members)
        tracks.extend(members)
        track_albums.extend([position] * len(members))
    return tracks, track_albums


def title_order(tracks):
    return sorted(range(len(tracks)), key=lambda index: (
        spoken_of(tracks[index]), sort_key(tracks[index].title), sort_key(tracks[index].artist),
        index))


def name_index(track_infos, name_of):
    return NameIndex((spoken_of(track), name_of(track)) for track in track_infos)


def guess_album_artists(track_infos):
    groups = {}
    for index, track in enumerate(track_infos):
        if track.album_artist_guessed:
            folder = str(PurePosixPath(track.path).parent)
            groups.setdefault((folder, sort_key(track.album)), []).append(index)
    guessed = list(track_infos)
    for members in groups.values():
        votes = Counter(sort_key(track_infos[index].artist) for index in members)
        best = min(votes, key=lambda key: (-votes[key], key))
        first = next(index for index in members if sort_key(track_infos[index].artist) == best)
        for index in members:
            guessed[index] = replace(track_infos[index], album_artist=track_infos[first].artist,
                                     album_artist_guessed=False)
    return guessed


def build_library(track_infos, raw_playlists=()):
    track_infos = guess_album_artists(track_infos)
    album_artists = name_index(track_infos, lambda track: track.album_artist)
    artists = name_index(track_infos, lambda track: track.artist)
    genres = name_index(track_infos, lambda track: track.genre)
    album_pairs = build_albums(track_infos, album_artists, genres)
    albums = [album for album, _ in album_pairs]
    album_tracks = [members for _, members in album_pairs]
    tracks, track_albums = order_tracks(album_pairs)
    folders = build_folders(tracks)
    return LibraryModel(
        tracks=tracks,
        track_albums=track_albums,
        track_artists=[artists.index_of(spoken_of(track), track.artist) for track in tracks],
        track_genres=[genres.index_of(spoken_of(track), track.genre) for track in tracks],
        track_folders=folder_of_tracks(folders, len(tracks)),
        albums=albums,
        artists=build_groups(artists, albums, album_tracks, lambda t: t.artist, chronological),
        album_artists=build_groups(album_artists, albums, album_tracks,
                                   lambda t: t.album_artist, chronological),
        genres=build_groups(genres, albums, album_tracks, lambda t: t.genre, alphabetical),
        folders=folders,
        title_order=title_order(tracks),
        playlists=resolve_playlists(raw_playlists, tracks),
        music_tracks=sum(1 for track in tracks if not spoken_of(track)),
        music_albums=sum(1 for album in albums if not album.spoken),
        music_artists=artists.music,
        music_album_artists=album_artists.music,
        music_genres=genres.music,
    )


class StringTable:
    def __init__(self):
        self.blob = bytearray(b"\0")
        self.offsets = {"": 0}

    def add(self, text):
        if text not in self.offsets:
            self.offsets[text] = len(self.blob)
            self.blob += text.encode("utf-8") + b"\0"
        return self.offsets[text]


def checked_index(value):
    if value > MAX_U16:
        raise ValueError(f"{value} does not fit the 16-bit index format")
    return value


def encode_tracks(model, strings):
    data = bytearray()
    for position, track in enumerate(model.tracks):
        data += TRACK_RECORD.pack(strings.add(track.title), strings.add(track.path),
                                  model.track_albums[position], model.track_artists[position],
                                  model.track_genres[position], model.track_folders[position],
                                  track.duration_ms, track.disc, track.number,
                                  track.chapters | (track.track_gain & 0xFF) << 8)
    return data


def encode_albums(model, strings):
    data = bytearray()
    for album in model.albums:
        gain = model.tracks[album.first_track].album_gain
        data += ALBUM_RECORD.pack(strings.add(album.title), album.album_artist, album.genre,
                                  min(album.year, MAX_U16), album.first_track, album.track_count,
                                  NONE if gain is None else gain & 0xFF)
    return data


def encode_groups(groups, strings, links):
    data = bytearray()
    for group in groups:
        data += GROUP_RECORD.pack(strings.add(group.name), len(links), len(group.albums), 0)
        links.extend(group.albums)
    return data


def encode_folders(folders, strings, links):
    data = bytearray()
    for folder in folders:
        data += FOLDER_RECORD.pack(strings.add(folder.name), folder.parent,
                                   len(folder.subfolders), len(links), len(folder.tracks), 0)
        links.extend(folder.subfolders + folder.tracks)
    return data


def encode_playlists(playlists, strings, links):
    data = bytearray()
    for playlist in playlists:
        data += GROUP_RECORD.pack(strings.add(playlist.name), len(links), len(playlist.tracks), 0)
        links.extend(playlist.tracks)
    return data


def encode_indices(values):
    return b"".join(INDEX_RECORD.pack(checked_index(value)) for value in values)


def encode_sections(model):
    strings = StringTable()
    links = []
    sections = [
        (encode_tracks(model, strings), len(model.tracks), TRACK_RECORD.size,
         model.music_tracks),
        (encode_albums(model, strings), len(model.albums), ALBUM_RECORD.size,
         model.music_albums),
        (encode_groups(model.artists, strings, links), len(model.artists), GROUP_RECORD.size,
         model.music_artists),
        (encode_groups(model.album_artists, strings, links), len(model.album_artists),
         GROUP_RECORD.size, model.music_album_artists),
        (encode_groups(model.genres, strings, links), len(model.genres), GROUP_RECORD.size,
         model.music_genres),
        (encode_folders(model.folders, strings, links), len(model.folders), FOLDER_RECORD.size,
         0),
        (encode_indices(model.title_order), len(model.title_order), INDEX_RECORD.size,
         model.music_tracks),
        (encode_playlists(model.playlists, strings, links), len(model.playlists),
         GROUP_RECORD.size, 0),
    ]
    sections.append((encode_indices(links), len(links), INDEX_RECORD.size, 0))
    sections.append((bytes(strings.blob), len(strings.blob), 1, 0))
    return sections


def encode_library(model):
    for count in (len(model.tracks), len(model.albums), len(model.folders)):
        checked_index(count)
    sections = encode_sections(model)
    header = bytearray(HEADER_PREFIX.pack(MAGIC, VERSION, len(sections)))
    body = bytearray()
    for data, count, record_size, music in sections:
        body += bytes(-len(body) % SECTION_ALIGNMENT)
        header += SECTION_ENTRY.pack(HEADER_SIZE + len(body), count, record_size, music)
        body += data
    return bytes(header) + bytes(HEADER_SIZE - len(header)) + bytes(body)


def fnv1a(data, value=FNV_OFFSET):
    for byte in data:
        value = ((value ^ byte) * FNV_PRIME) & 0xFFFFFFFF
    return value


def name_bytes(name, platform=sys.platform):
    if platform == "win32":
        return name.encode("utf-8", "surrogatepass")
    if platform == "darwin":
        name = unicodedata.normalize("NFC", name)
    return name.encode("utf-8", "surrogateescape")


def folder_key(name, internal=False):
    prefix = f"{INTERNAL_FOLDER}/".encode("ascii") if internal else b""
    return fnv1a(prefix + name)


def encode_excluded_folders(keys):
    keys = list(keys)
    if len(keys) > FOLDERS_MAX:
        raise ValueError(f"at most {FOLDERS_MAX} folders can be left out")
    data = (FOLDERS_HEAD.pack(FOLDERS_MAGIC, FOLDERS_VERSION, len(keys), 0) +
            FOLDERS_KEYS.pack(*keys, *[0] * (FOLDERS_MAX - len(keys))))
    return data + FOLDERS_CHECK.pack(fnv1a(data))


def decode_excluded_folders(data):
    if len(data) < FOLDERS_BYTES:
        return frozenset()
    magic, version, count, _ = FOLDERS_HEAD.unpack_from(data)
    checked = bytes(data[:FOLDERS_CHECKED_BYTES])
    if (magic != FOLDERS_MAGIC or version != FOLDERS_VERSION or count > FOLDERS_MAX or
            FOLDERS_CHECK.unpack_from(data, FOLDERS_CHECKED_BYTES)[0] != fnv1a(checked)):
        return frozenset()
    return frozenset(FOLDERS_KEYS.unpack_from(data, FOLDERS_HEAD.size)[:count])


def read_excluded_folders(path):
    try:
        with open(path, "rb") as file:
            return decode_excluded_folders(file.read(FOLDERS_BYTES))
    except OSError:
        return frozenset()


def visible_files(root, suffixes):
    for path in sorted(root.rglob("*")):
        hidden = any(part.startswith(".") for part in path.relative_to(root).parts)
        if path.is_file() and not hidden and path.suffix.lower() in suffixes:
            yield path


def read_playlist(root, path, prefix=""):
    folder = nfc(music_path(prefix, path.parent.relative_to(root)))
    entries = [nfc(entry) for entry in parse_m3u(decode_playlist(path.read_bytes()))]
    return RawPlaylist(nfc(path.stem), "" if folder == "." else folder, entries)


class MusicRoots:
    def __init__(self, card, internal=None, excluded=frozenset()):
        self.card = Path(card)
        self.internal = None if internal is None else Path(internal)
        self.excluded = frozenset(excluded)

    def left_out(self, root, path, internal):
        parts = path.relative_to(root).parts
        return len(parts) > 1 and folder_key(name_bytes(parts[0]), internal) in self.excluded

    def __truediv__(self, relative):
        text = str(relative)
        if self.internal is not None and text.split("/", 1)[0] == INTERNAL_FOLDER:
            return self.internal / text[len(INTERNAL_FOLDER) + 1:]
        return self.card / text

    def files(self, suffixes):
        found = [(path, self.card, path, "") for path in visible_files(self.card, suffixes)
                 if not self.left_out(self.card, path, False)]
        if self.internal is not None:
            found += [(self.card.joinpath(INTERNAL_FOLDER, path.relative_to(self.internal)),
                       self.internal, path, INTERNAL_FOLDER)
                      for path in visible_files(self.internal, suffixes)
                      if not self.left_out(self.internal, path, True)]
        found.sort(key=lambda item: item[0])
        return [(root, path, prefix) for _, root, path, prefix in found]


def scan(root, internal=None, excluded=frozenset()):
    roots = MusicRoots(root, internal, excluded)
    tracks, failures = [], []
    for base, path, prefix in roots.files(AUDIO_SUFFIXES):
        try:
            tracks.append(read_track(base, path, prefix))
        except Exception as error:
            failures.append(f"{music_path(prefix, path.relative_to(base))}: {error}")
    playlists = [read_playlist(base, path, prefix)
                 for base, path, prefix in roots.files(PLAYLIST_SUFFIXES)]
    return tracks, playlists, failures


def parse_arguments():
    parser = argparse.ArgumentParser(description="Index a music folder into an Echo Mini library")
    parser.add_argument("--music", type=Path, required=True, help="music root (read only)")
    parser.add_argument("--internal", type=Path,
                        help="the player's internal storage, indexed as the folder "
                             f"{INTERNAL_FOLDER} (read only)")
    parser.add_argument("--folders", type=Path,
                        help=f"a {FOLDERS_NAME} naming the top-level folders to leave out, as "
                             "Settings, Music folders on the player does")
    parser.add_argument("--output", type=Path, required=True, help="library.db to write")
    return parser.parse_args()


def main():
    arguments = parse_arguments()
    internal = None if arguments.internal is None else arguments.internal.resolve()
    excluded = frozenset() if arguments.folders is None else read_excluded_folders(arguments.folders)
    tracks, playlists, failures = scan(arguments.music.resolve(), internal, excluded)
    for failure in failures:
        print(f"skipped {failure}", file=sys.stderr)
    model = build_library(tracks, playlists)
    for playlist in model.playlists:
        if playlist.unresolved:
            print(f"playlist {playlist.name}: {playlist.unresolved} entries not found",
                  file=sys.stderr)
    data = encode_library(model)
    arguments.output.parent.mkdir(parents=True, exist_ok=True)
    arguments.output.write_bytes(data)
    print(f"{len(model.tracks)} tracks, {len(model.albums)} albums, {len(model.artists)} artists, "
          f"{len(model.album_artists)} album artists, {len(model.genres)} genres, "
          f"{len(model.folders)} folders, {len(model.playlists)} playlists, "
          f"{len(data):,} bytes -> {arguments.output}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
