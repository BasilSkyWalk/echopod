#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "library/library.h"
#include "library/library_browse.h"
#include "library/library_builder.h"
#include "library_compare.h"
#include "memory_source.h"
#include "random_library.h"
#include "reference_builder.h"

enum {
    PLAYER_MEMORY = 360 * 1024,
    REFERENCE_MEMORY = 64 * 1024 * 1024,
    SCRATCH_SIZE = 32 * 1024 * 1024,
    OUTPUT_CAPACITY = 16 * 1024 * 1024,
    GUARD_BYTES = 4096,
    MINUTE_MS = 60000
};

typedef struct Output {
    uint8_t *bytes;
    uint32_t length;
    int writes;
} Output;

typedef struct Scratch {
    uint8_t *bytes;
    uint32_t size;
    uint32_t highest;
} Scratch;

typedef struct Built {
    BuilderResult result;
    Output output;
    uint32_t length;
} Built;

static bool write_output(void *context, uint32_t offset, const void *bytes, uint32_t length)
{
    Output *output = context;
    if (offset > OUTPUT_CAPACITY || length > OUTPUT_CAPACITY - offset) {
        return false;
    }
    memcpy(output->bytes + offset, bytes, length);
    output->length = offset + length > output->length ? offset + length : output->length;
    output->writes++;
    return true;
}

static bool write_reference(void *context, uint32_t offset, const void *bytes, uint32_t length)
{
    return write_output(context, offset, bytes, length);
}

static bool scratch_read(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    Scratch *scratch = context;
    if (offset > scratch->size || length > scratch->size - offset) {
        return false;
    }
    memcpy(buffer, scratch->bytes + offset, length);
    return true;
}

static bool scratch_write(void *context, uint32_t offset, const void *bytes, uint32_t length)
{
    Scratch *scratch = context;
    if (offset > scratch->size || length > scratch->size - offset) {
        return false;
    }
    memcpy(scratch->bytes + offset, bytes, length);
    scratch->highest = offset + length > scratch->highest ? offset + length : scratch->highest;
    return true;
}

static Scratch *scratch_of_size(uint32_t size)
{
    static Scratch scratch;
    free(scratch.bytes);
    scratch = (Scratch){.bytes = calloc(size, 1), .size = size, .highest = 0};
    return &scratch;
}

static BuilderScratch scratch_io(Scratch *scratch)
{
    return (BuilderScratch){scratch_read, scratch_write, scratch, scratch->size};
}

static Output fresh_output(void)
{
    return (Output){.bytes = calloc(OUTPUT_CAPACITY, 1), .length = 0, .writes = 0};
}

static BuilderTrack track(const char *path, const char *title, const char *artist,
                          const char *album_artist, const char *album, const char *genre,
                          uint16_t year, uint8_t number)
{
    return (BuilderTrack){.path = path,
                          .title = title,
                          .artist = artist,
                          .album_artist = album_artist,
                          .album = album,
                          .genre = genre,
                          .year = year,
                          .disc = 1,
                          .number = number,
                          .duration_ms = MINUTE_MS};
}

static void add_fixture_tracks(LibraryBuilder *builder)
{
    const BuilderTrack tracks[] = {
        track("AC DC/Back In Black/1-02 - Shoot to Thrill.flac", "Shoot to Thrill", "AC/DC",
              "AC/DC", "Back In Black", "Metal", 1980, 2),
        track("AC DC/Back In Black/1-01 - Hells Bells.flac", "Hells Bells", "AC/DC", "AC/DC",
              "Back In Black", "Metal", 1980, 1),
        track("AC DC/High Voltage/1-01 - Long Way.flac", "It's a Long Way to the Top", "AC/DC",
              "AC/DC", "High Voltage", "Metal", 1976, 1),
        track("Bj\xc3\xb6rk/Homogenic/02 - J\xc3\xb3ga.flac", "J\xc3\xb3ga", "Bj\xc3\xb6rk",
              "Bj\xc3\xb6rk", "Homogenic", "Electronic", 1997, 2),
        track("Bj\xc3\xb6rk/Homogenic/01 - Hunter.flac", "Hunter", "Bj\xc3\xb6rk", "Bj\xc3\xb6rk",
              "Homogenic", "Electronic", 1997, 1),
        track("Various Artists/The Best of Something/01 - Help!.flac", "Help!", "The Beatles",
              "Various Artists", "The Best of Something", "Pop", 2001, 1),
        track("Various Artists/The Best of Something/02 - Army of Me.flac", "Army of Me",
              "Bj\xc3\xb6rk", "Various Artists", "The Best of Something", "Pop", 2001, 2),
        track("acloudyskye/This Won't Be The Last Time/01 - Shoots.flac", "Shoots", "acloudyskye",
              "acloudyskye", "This Won't Be The Last Time", "Unknown Genre", 2025, 1),
    };
    for (size_t index = 0; index < sizeof tracks / sizeof tracks[0]; index++) {
        CHECK_EQUAL(BUILDER_OK, library_builder_add_track(builder, &tracks[index]));
    }
}

static uint8_t *read_fixture(const char *name, uint32_t *size)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", ECHO_FIXTURE_DIR, name);
    FILE *file = fopen(path, "rb");
    CHECK(file != NULL);
    fseek(file, 0, SEEK_END);
    *size = (uint32_t)ftell(file);
    fseek(file, 0, SEEK_SET);
    uint8_t *bytes = malloc(*size + 1);
    CHECK(fread(bytes, 1, *size, file) == *size);
    fclose(file);
    bytes[*size] = 0;
    return bytes;
}

static uint8_t *player_memory(void)
{
    static uint8_t memory[PLAYER_MEMORY];
    return memory;
}

static void start(LibraryBuilder *builder)
{
    library_builder_init(builder, player_memory(), PLAYER_MEMORY,
                         scratch_io(scratch_of_size(SCRATCH_SIZE)));
}

static void finish(LibraryBuilder *builder, Built *built)
{
    built->output = fresh_output();
    built->length = 0;
    built->result = library_builder_finish(builder, (ByteSink){write_output, &built->output}, 0,
                                           &built->length);
}

static void check_means_fixture(const Built *built, const char *fixture)
{
    CHECK_EQUAL(BUILDER_OK, built->result);
    uint32_t expected_size = 0;
    uint8_t *expected = read_fixture(fixture, &expected_size);
    CHECK_EQUAL(built->length, built->output.length);
    CHECK(library_compare(expected, expected_size, built->output.bytes, built->length));
    free(expected);
    free(built->output.bytes);
}

static void the_fixture_tracks_mean_the_same_as_the_pc_indexer(void)
{
    LibraryBuilder builder;
    start(&builder);
    add_fixture_tracks(&builder);
    Built built;
    finish(&builder, &built);
    check_means_fixture(&built, "small_library_tracks.db");
}

static char *next_field(char **cursor)
{
    char *start_of_field = *cursor;
    while (**cursor != '\t' && **cursor != '\n' && **cursor != '\0') {
        (*cursor)++;
    }
    if (**cursor != '\0') {
        *(*cursor)++ = '\0';
    }
    return start_of_field;
}

static BuilderTrack parse_track(char **cursor)
{
    BuilderTrack parsed = {0};
    parsed.path = next_field(cursor);
    parsed.title = next_field(cursor);
    parsed.artist = next_field(cursor);
    parsed.album_artist = next_field(cursor);
    parsed.album = next_field(cursor);
    parsed.genre = next_field(cursor);
    parsed.year = (uint16_t)atoi(next_field(cursor));
    parsed.disc = (uint8_t)atoi(next_field(cursor));
    parsed.number = (uint8_t)atoi(next_field(cursor));
    parsed.duration_ms = (uint32_t)strtoul(next_field(cursor), NULL, 10);
    parsed.album_artist_guessed = false;
    parsed.chapters = 0;
    return parsed;
}

static void add_tsv_line(LibraryBuilder *builder, char **cursor)
{
    if (strncmp(*cursor, "#PLAYLIST\t", 10) == 0) {
        *cursor += 10;
        char *name = next_field(cursor);
        char *folder = next_field(cursor);
        CHECK_EQUAL(BUILDER_OK, library_builder_begin_playlist(builder, name, folder));
    } else if (**cursor == '\t') {
        (*cursor)++;
        CHECK_EQUAL(BUILDER_OK, library_builder_playlist_entry(builder, next_field(cursor)));
    } else {
        BuilderTrack parsed = parse_track(cursor);
        CHECK_EQUAL(BUILDER_OK, library_builder_add_track(builder, &parsed));
    }
}

static void build_tsv(const char *tsv, const char *fixture)
{
    uint32_t size = 0;
    char *text = (char *)read_fixture(tsv, &size);
    LibraryBuilder builder;
    start(&builder);
    char *cursor = text;
    while (*cursor != '\0') {
        add_tsv_line(&builder, &cursor);
    }
    Built built;
    finish(&builder, &built);
    check_means_fixture(&built, fixture);
    free(text);
}

static void random_tracks_mean_the_same_as_the_pc_indexer(void)
{
    build_tsv("builder_random/tracks.tsv", "builder_random/library.db");
}

static void the_fixture_playlist_resolves_like_the_pc_indexer(void)
{
    LibraryBuilder builder;
    start(&builder);
    add_fixture_tracks(&builder);
    CHECK_EQUAL(BUILDER_OK, library_builder_begin_playlist(&builder, "Road Trip", "Playlists"));
    const char *entries[] = {
        "../acloudyskye/This Won't Be The Last Time/01 - Shoots.flac",
        "../AC DC/Back In Black/1-01 - Hells Bells.flac",
        "../Missing/Gone.flac",
        "../Bj\xc3\xb6rk/Homogenic/02 - J\xc3\xb3ga.flac",
    };
    for (size_t index = 0; index < sizeof entries / sizeof entries[0]; index++) {
        CHECK_EQUAL(BUILDER_OK, library_builder_playlist_entry(&builder, entries[index]));
    }
    CHECK_EQUAL(BUILDER_OK, library_builder_begin_playlist(&builder, "Weekend", "Playlists"));
    const char *weekend[] = {
        "../AC DC/Back In Black/1-01 - Hells Bells.flac",
        "../AC DC/Back In Black/1-02 - Shoot to Thrill.flac",
        "../Bj\xc3\xb6rk/Homogenic/01 - Hunter.flac",
        "../Bj\xc3\xb6rk/Homogenic/02 - J\xc3\xb3ga.flac",
        "../AC DC/Back In Black/1-02 - Shoot to Thrill.flac",
    };
    for (size_t index = 0; index < sizeof weekend / sizeof weekend[0]; index++) {
        CHECK_EQUAL(BUILDER_OK, library_builder_playlist_entry(&builder, weekend[index]));
    }
    Built built;
    finish(&builder, &built);
    check_means_fixture(&built, "small_library.db");
}

static void random_playlists_resolve_like_the_pc_indexer(void)
{
    build_tsv("builder_random/with_playlists.tsv", "builder_random/with_playlists.db");
}

static ReferenceTrack reference_track(const BuilderTrack *track)
{
    return (ReferenceTrack){.path = track->path,
                            .title = track->title,
                            .artist = track->artist,
                            .album_artist = track->album_artist,
                            .album = track->album,
                            .genre = track->genre,
                            .year = track->year,
                            .disc = track->disc,
                            .number = track->number,
                            .duration_ms = track->duration_ms,
                            .album_artist_guessed = track->album_artist_guessed,
                            .chapters = track->chapters};
}

static void build_reference(const RandomLibrary *library, Built *built)
{
    uint8_t *memory = malloc(REFERENCE_MEMORY);
    ReferenceBuilder builder;
    reference_builder_init(&builder, memory, REFERENCE_MEMORY);
    for (uint32_t index = 0; index < library->track_count; index++) {
        ReferenceTrack added = reference_track(&library->tracks[index]);
        CHECK_EQUAL(REFERENCE_OK, reference_builder_add_track(&builder, &added));
    }
    for (uint32_t index = 0; index < library->playlist_count; index++) {
        const RandomPlaylist *playlist = &library->playlists[index];
        CHECK_EQUAL(REFERENCE_OK,
                    reference_builder_begin_playlist(&builder, playlist->name, playlist->folder));
        for (uint32_t entry = 0; entry < playlist->count; entry++) {
            CHECK_EQUAL(REFERENCE_OK,
                        reference_builder_playlist_entry(&builder, playlist->entries[entry]));
        }
    }
    built->output = fresh_output();
    built->length = 0;
    CHECK_EQUAL(REFERENCE_OK,
                reference_builder_finish(&builder, (ReferenceSink){write_reference, &built->output},
                                         0, &built->length));
    free(memory);
}

static BuilderResult add_library(LibraryBuilder *builder, const RandomLibrary *library)
{
    for (uint32_t index = 0; index < library->track_count; index++) {
        BuilderResult result = library_builder_add_track(builder, &library->tracks[index]);
        if (result != BUILDER_OK) {
            return result;
        }
    }
    for (uint32_t index = 0; index < library->playlist_count; index++) {
        const RandomPlaylist *playlist = &library->playlists[index];
        BuilderResult result =
            library_builder_begin_playlist(builder, playlist->name, playlist->folder);
        for (uint32_t entry = 0; result == BUILDER_OK && entry < playlist->count; entry++) {
            result = library_builder_playlist_entry(builder, playlist->entries[entry]);
        }
        if (result != BUILDER_OK) {
            return result;
        }
    }
    return BUILDER_OK;
}

static void check_matches_reference(uint32_t tracks, uint32_t playlists, uint32_t seed)
{
    RandomLibrary library;
    random_library_make(&library, tracks, playlists, seed);
    Built expected;
    build_reference(&library, &expected);
    LibraryBuilder builder;
    start(&builder);
    CHECK_EQUAL(BUILDER_OK, add_library(&builder, &library));
    Built built;
    finish(&builder, &built);
    CHECK_EQUAL(BUILDER_OK, built.result);
    CHECK(
        library_compare(expected.output.bytes, expected.length, built.output.bytes, built.length));
    free(expected.output.bytes);
    free(built.output.bytes);
    random_library_free(&library);
}

static void random_libraries_match_the_reference_builder(void)
{
    check_matches_reference(1, 1, 1);
    check_matches_reference(60, 3, 2);
    check_matches_reference(900, 12, 3);
    check_matches_reference(3000, 20, 4);
}

static void a_20000_track_library_builds_in_the_players_memory(void)
{
    check_matches_reference(20000, 30, 5);
}

static void the_builder_stays_inside_its_memory(void)
{
    static uint8_t block[PLAYER_MEMORY + 2 * GUARD_BYTES];
    memset(block, 0xA5, sizeof block);
    RandomLibrary library;
    random_library_make(&library, 3000, 10, 6);
    LibraryBuilder builder;
    library_builder_init(&builder, block + GUARD_BYTES, PLAYER_MEMORY,
                         scratch_io(scratch_of_size(SCRATCH_SIZE)));
    CHECK_EQUAL(BUILDER_OK, add_library(&builder, &library));
    Built built;
    finish(&builder, &built);
    CHECK_EQUAL(BUILDER_OK, built.result);
    bool untouched = true;
    for (uint32_t index = 0; index < GUARD_BYTES; index++) {
        untouched =
            untouched && block[index] == 0xA5 && block[GUARD_BYTES + PLAYER_MEMORY + index] == 0xA5;
    }
    CHECK(untouched);
    free(built.output.bytes);
    random_library_free(&library);
}

static void a_scratch_file_too_small_says_there_is_no_room(void)
{
    RandomLibrary library;
    random_library_make(&library, 3000, 0, 7);
    LibraryBuilder builder;
    library_builder_init(&builder, player_memory(), PLAYER_MEMORY,
                         scratch_io(scratch_of_size(64 * 1024)));
    BuilderResult result = add_library(&builder, &library);
    if (result == BUILDER_OK) {
        Built built;
        finish(&builder, &built);
        result = built.result;
        free(built.output.bytes);
    }
    CHECK_EQUAL(BUILDER_NO_ROOM, result);
    random_library_free(&library);
}

static void too_little_memory_says_so(void)
{
    static uint8_t memory[2048];
    LibraryBuilder builder;
    library_builder_init(&builder, memory, sizeof memory,
                         scratch_io(scratch_of_size(SCRATCH_SIZE)));
    BuilderTrack added =
        track("Artist/Album/01.flac", "One", "Artist", "Artist", "Album", "Rock", 2000, 1);
    BuilderResult result = library_builder_add_track(&builder, &added);
    if (result == BUILDER_OK) {
        Built built;
        finish(&builder, &built);
        result = built.result;
        free(built.output.bytes);
    }
    CHECK_EQUAL(BUILDER_OUT_OF_MEMORY, result);
}

static void the_65536th_track_is_too_many(void)
{
    LibraryBuilder builder;
    start(&builder);
    char path[64];
    BuilderResult result = BUILDER_OK;
    uint32_t added = 0;
    for (; added < 65536 && result == BUILDER_OK; added++) {
        snprintf(path, sizeof path, "A/%05u.flac", added);
        BuilderTrack next = track(path, "T", "A", "A", "B", "G", 2000, 1);
        result = library_builder_add_track(&builder, &next);
    }
    CHECK_EQUAL(BUILDER_TOO_MANY, result);
    CHECK_EQUAL(65536u, added);
}

static void a_library_bigger_than_its_room_writes_nothing(void)
{
    LibraryBuilder builder;
    start(&builder);
    add_fixture_tracks(&builder);
    Output output = fresh_output();
    uint32_t length = 0;
    CHECK_EQUAL(BUILDER_NO_ROOM,
                library_builder_finish(&builder, (ByteSink){write_output, &output}, 1000, &length));
    CHECK_EQUAL(0, output.writes);
    free(output.bytes);
}

static void an_empty_library_still_writes_a_valid_header(void)
{
    LibraryBuilder builder;
    start(&builder);
    Built built;
    finish(&builder, &built);
    CHECK_EQUAL(BUILDER_OK, built.result);
    CHECK(built.length >= 128);
    CHECK_EQUAL(0, memcmp("EMDB", built.output.bytes, 4));
    free(built.output.bytes);
}

static BuilderTrack guessed(const char *path, const char *artist, const char *album, uint8_t number)
{
    BuilderTrack added = track(path, "Song", artist, artist, album, "Pop", 2025, number);
    added.album_artist_guessed = true;
    return added;
}

typedef struct Opened {
    Built built;
    MemorySource memory;
    Library library;
} Opened;

static void build_tracks(const BuilderTrack *tracks, size_t count, Opened *opened)
{
    LibraryBuilder builder;
    start(&builder);
    for (size_t index = 0; index < count; index++) {
        CHECK_EQUAL(BUILDER_OK, library_builder_add_track(&builder, &tracks[index]));
    }
    finish(&builder, &opened->built);
    CHECK_EQUAL(BUILDER_OK, opened->built.result);
    opened->memory =
        (MemorySource){.bytes = opened->built.output.bytes, .size = opened->built.length};
    CHECK_EQUAL(LIBRARY_OK, library_open(&opened->library, memory_source(&opened->memory),
                                         opened->built.length));
}

static bool album_is(const Opened *opened, uint32_t index, const char *artist, uint16_t tracks)
{
    LibraryAlbum album;
    LibraryGroup group;
    char name[64];
    return library_read_album(&opened->library, index, &album) &&
           library_read_group(&opened->library, LIBRARY_ALBUM_ARTISTS, album.album_artist,
                              &group) &&
           library_read_string(&opened->library, group.name, name, sizeof name) &&
           strcmp(artist, name) == 0 && album.track_count == tracks;
}

static bool chapters_of(const Opened *opened, const char *path, uint16_t *chapters)
{
    char text[128];
    LibraryTrack track;
    for (uint32_t index = 0; index < library_count(&opened->library, LIBRARY_TRACKS); index++) {
        if (library_read_track(&opened->library, index, &track) &&
            library_read_string(&opened->library, track.path, text, sizeof text) &&
            strcmp(path, text) == 0) {
            *chapters = track.chapters;
            return true;
        }
    }
    return false;
}

static void a_books_chapter_count_reaches_its_track_record(void)
{
    BuilderTrack tracks[] = {
        track("Audiobooks/Alpha/Alpha.m4b", "Alpha", "Reader", "Reader", "Alpha", "Audiobook", 1965,
              1),
        track("Rock/Band/Album/01 - Song.m4a", "Song", "Band", "Band", "Album", "Rock", 2000, 1),
        track("Audiobooks/Long/Long.m4b", "Long", "Reader", "Reader", "Long", "Audiobook", 2010, 1),
        track("Audiobooks/Plain/01 - One.mp3", "One", "Reader", "Reader", "Plain", "Audiobook",
              2011, 1),
    };
    tracks[0].chapters = 13;
    tracks[2].chapters = 255;
    Opened opened;
    build_tracks(tracks, sizeof tracks / sizeof tracks[0], &opened);
    uint16_t chapters = 99;
    CHECK(chapters_of(&opened, "Audiobooks/Alpha/Alpha.m4b", &chapters));
    CHECK_EQUAL(13, chapters);
    CHECK(chapters_of(&opened, "Rock/Band/Album/01 - Song.m4a", &chapters));
    CHECK_EQUAL(0, chapters);
    CHECK(chapters_of(&opened, "Audiobooks/Long/Long.m4b", &chapters));
    CHECK_EQUAL(255, chapters);
    CHECK(chapters_of(&opened, "Audiobooks/Plain/01 - One.mp3", &chapters));
    CHECK_EQUAL(0, chapters);
    free(opened.built.output.bytes);
}

static void replay_gains_reach_the_track_and_album_records(void)
{
    BuilderTrack tracks[] = {
        track("Band/Album/01 - One.flac", "One", "Band", "Band", "Album", "Rock", 2000, 1),
        track("Band/Album/02 - Two.flac", "Two", "Band", "Band", "Album", "Rock", 2000, 2),
        track("Band/Other/01 - Three.flac", "Three", "Band", "Band", "Other", "Rock", 2001, 1),
    };
    tracks[0].track_gain = -15;
    tracks[0].album_gain = -12;
    tracks[0].album_gain_known = true;
    tracks[1].track_gain = 6;
    tracks[1].album_gain = -12;
    tracks[1].album_gain_known = true;
    tracks[2].track_gain = -3;
    Opened opened;
    build_tracks(tracks, sizeof tracks / sizeof tracks[0], &opened);
    LibraryTrack track_record;
    CHECK(library_read_track(&opened.library, 0, &track_record));
    CHECK_EQUAL(-15, track_record.replay_gain);
    CHECK(library_read_track(&opened.library, 1, &track_record));
    CHECK_EQUAL(6, track_record.replay_gain);
    CHECK(library_read_track(&opened.library, 2, &track_record));
    CHECK_EQUAL(-3, track_record.replay_gain);
    CHECK_EQUAL(0, track_record.chapters);
    LibraryAlbum album;
    CHECK(library_read_album(&opened.library, 0, &album));
    CHECK_EQUAL((uint8_t)-12, album.replay_gain);
    CHECK(library_read_album(&opened.library, 1, &album));
    CHECK_EQUAL(LIBRARY_NONE, album.replay_gain);
    free(opened.built.output.bytes);
}

static void a_featured_artist_stays_with_the_album(void)
{
    const BuilderTrack tracks[] = {
        guessed("The Weeknd/Hurry Up Tomorrow/01.flac", "The Weeknd & Justice", "Hurry Up Tomorrow",
                1),
        guessed("The Weeknd/Hurry Up Tomorrow/02.flac", "The Weeknd", "Hurry Up Tomorrow", 2),
        guessed("The Weeknd/Hurry Up Tomorrow/03.flac", "The Weeknd", "Hurry Up Tomorrow", 3),
    };
    Opened opened;
    build_tracks(tracks, sizeof tracks / sizeof tracks[0], &opened);
    CHECK_EQUAL(1, library_count(&opened.library, LIBRARY_ALBUMS));
    CHECK(album_is(&opened, 0, "The Weeknd", 3));
    CHECK_EQUAL(1, library_count(&opened.library, LIBRARY_ALBUM_ARTISTS));
    CHECK_EQUAL(2, library_count(&opened.library, LIBRARY_ARTISTS));
    free(opened.built.output.bytes);
}

static void a_tie_goes_to_the_artist_first_in_order(void)
{
    const BuilderTrack tracks[] = {
        guessed("Duo/Split/01.flac", "Second", "Split", 1),
        guessed("Duo/Split/02.flac", "First", "Split", 2),
    };
    Opened opened;
    build_tracks(tracks, sizeof tracks / sizeof tracks[0], &opened);
    CHECK_EQUAL(1, library_count(&opened.library, LIBRARY_ALBUMS));
    CHECK(album_is(&opened, 0, "First", 2));
    free(opened.built.output.bytes);
}

static void tagged_album_artists_and_other_folders_keep_their_albums(void)
{
    const BuilderTrack tracks[] = {
        guessed("A/Same Name/01.flac", "Alpha", "Same Name", 1),
        guessed("B/Same Name/01.flac", "Beta", "Same Name", 1),
        track("C/Mix/01.flac", "One", "Gamma", "Various Artists", "Mix", "Pop", 2025, 1),
        guessed("C/Mix/02.flac", "Delta", "Mix", 2),
        guessed("D/Discs/CD1/01.flac", "Echo", "Discs", 1),
        guessed("D/Discs/CD2/01.flac", "Echo", "Discs", 1),
    };
    Opened opened;
    build_tracks(tracks, sizeof tracks / sizeof tracks[0], &opened);
    CHECK_EQUAL(5, library_count(&opened.library, LIBRARY_ALBUMS));
    free(opened.built.output.bytes);
}

static BrowseItem folder_named(Library *library, BrowseQuery query, const char *name)
{
    char label[64];
    char detail[8];
    for (uint32_t position = 0; position < browse_count(library, query); position++) {
        BrowseItem item;
        BrowseText text = {label, sizeof label, detail, sizeof detail};
        if (browse_item(library, query, position, &item) && item.kind == BROWSE_ITEM_FOLDER &&
            browse_item_text(library, query, item, text) && strcmp(label, name) == 0) {
            return item;
        }
    }
    BrowseItem missing = {
        .kind = BROWSE_ITEM_FOLDER, .group = LIBRARY_ARTISTS, .index = LIBRARY_NONE};
    return missing;
}

static bool browse_label(Library *library, BrowseQuery query, uint32_t position, char *label,
                         size_t capacity)
{
    BrowseItem item;
    char detail[8];
    BrowseText text = {label, capacity, detail, sizeof detail};
    return browse_item(library, query, position, &item) &&
           browse_item_text(library, query, item, text);
}

static BuilderTrack disc_track(const char *path, const char *title, const char *album, uint8_t disc,
                               uint8_t number)
{
    BuilderTrack added = track(path, title, "Artist", "Artist", album, "Pop", 2025, number);
    added.disc = disc;
    return added;
}

static void mixed_album_folders_sort_by_numbered_file_name(void)
{
    const BuilderTrack tracks[] = {
        disc_track("Mix/10 - Ten.flac", "Ten", "Ten Album", 2, 10),
        disc_track("Mix/2 - Two.flac", "Two", "Two Album", 1, 2),
        disc_track("Mix/1 - One.flac", "One", "One Album", 2, 1),
    };
    Opened opened;
    build_tracks(tracks, sizeof tracks / sizeof tracks[0], &opened);
    BrowseQuery root = browse_root_query(BROWSE_FOLDER);
    BrowseItem folder = folder_named(&opened.library, root, "Mix");
    BrowseQuery mix_folder;
    CHECK(browse_child(root, folder, &mix_folder));
    CHECK_EQUAL(3, browse_count(&opened.library, mix_folder));
    char label[64];
    CHECK(browse_label(&opened.library, mix_folder, 0, label, sizeof label) &&
          strcmp(label, "1 - One") == 0);
    CHECK(browse_label(&opened.library, mix_folder, 1, label, sizeof label) &&
          strcmp(label, "2 - Two") == 0);
    CHECK(browse_label(&opened.library, mix_folder, 2, label, sizeof label) &&
          strcmp(label, "10 - Ten") == 0);
    free(opened.built.output.bytes);
}

static void single_album_folders_keep_their_discs_together(void)
{
    const BuilderTrack tracks[] = {
        disc_track("Double/01 - Second.flac", "Second", "Double", 2, 1),
        disc_track("Double/11 - Later.flac", "Later", "Double", 2, 11),
        disc_track("Double/03 - First.flac", "First", "Double", 1, 3),
        disc_track("Double/10 - Also First.flac", "Also First", "Double", 1, 10),
    };
    Opened opened;
    build_tracks(tracks, sizeof tracks / sizeof tracks[0], &opened);
    BrowseQuery root = browse_root_query(BROWSE_FOLDER);
    BrowseItem folder = folder_named(&opened.library, root, "Double");
    BrowseQuery double_folder;
    CHECK(browse_child(root, folder, &double_folder));
    CHECK_EQUAL(4, browse_count(&opened.library, double_folder));
    char label[64];
    CHECK(browse_label(&opened.library, double_folder, 0, label, sizeof label) &&
          strcmp(label, "03 - First") == 0);
    CHECK(browse_label(&opened.library, double_folder, 1, label, sizeof label) &&
          strcmp(label, "10 - Also First") == 0);
    CHECK(browse_label(&opened.library, double_folder, 2, label, sizeof label) &&
          strcmp(label, "01 - Second") == 0);
    CHECK(browse_label(&opened.library, double_folder, 3, label, sizeof label) &&
          strcmp(label, "11 - Later") == 0);
    free(opened.built.output.bytes);
}

static void single_album_folders_follow_track_numbers_before_file_names(void)
{
    const BuilderTrack tracks[] = {
        disc_track("Album/Artist - Alpha.flac", "Alpha", "Album", 1, 3),
        disc_track("Album/Artist - Beta.flac", "Beta", "Album", 1, 1),
        disc_track("Album/Artist - Gamma.flac", "Gamma", "Album", 1, 2),
    };
    Opened opened;
    build_tracks(tracks, sizeof tracks / sizeof tracks[0], &opened);
    BrowseQuery root = browse_root_query(BROWSE_FOLDER);
    BrowseItem folder = folder_named(&opened.library, root, "Album");
    BrowseQuery album_folder;
    CHECK(browse_child(root, folder, &album_folder));
    CHECK_EQUAL(3, browse_count(&opened.library, album_folder));
    char label[64];
    CHECK(browse_label(&opened.library, album_folder, 0, label, sizeof label) &&
          strcmp(label, "Artist - Beta") == 0);
    CHECK(browse_label(&opened.library, album_folder, 1, label, sizeof label) &&
          strcmp(label, "Artist - Gamma") == 0);
    CHECK(browse_label(&opened.library, album_folder, 2, label, sizeof label) &&
          strcmp(label, "Artist - Alpha") == 0);
    free(opened.built.output.bytes);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_fixture_tracks_mean_the_same_as_the_pc_indexer),
        TEST_CASE(random_tracks_mean_the_same_as_the_pc_indexer),
        TEST_CASE(the_fixture_playlist_resolves_like_the_pc_indexer),
        TEST_CASE(random_playlists_resolve_like_the_pc_indexer),
        TEST_CASE(random_libraries_match_the_reference_builder),
        TEST_CASE(a_20000_track_library_builds_in_the_players_memory),
        TEST_CASE(the_builder_stays_inside_its_memory),
        TEST_CASE(a_scratch_file_too_small_says_there_is_no_room),
        TEST_CASE(too_little_memory_says_so),
        TEST_CASE(the_65536th_track_is_too_many),
        TEST_CASE(a_library_bigger_than_its_room_writes_nothing),
        TEST_CASE(an_empty_library_still_writes_a_valid_header),
        TEST_CASE(a_books_chapter_count_reaches_its_track_record),
        TEST_CASE(replay_gains_reach_the_track_and_album_records),
        TEST_CASE(a_featured_artist_stays_with_the_album),
        TEST_CASE(a_tie_goes_to_the_artist_first_in_order),
        TEST_CASE(tagged_album_artists_and_other_folders_keep_their_albums),
        TEST_CASE(mixed_album_folders_sort_by_numbered_file_name),
        TEST_CASE(single_album_folders_keep_their_discs_together),
        TEST_CASE(single_album_folders_follow_track_numbers_before_file_names),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    free(scratch_of_size(1)->bytes);
    return result;
}
