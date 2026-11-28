#include <stddef.h>

#include "tags_internal.h"

enum {
    KEY_CAPACITY = 32,
    VALUE_CAPACITY = 1024,
    BLOCK_STREAMINFO = 0,
    BLOCK_VORBIS_COMMENT = 4,
    BLOCK_PICTURE = 6,
    FRONT_COVER = 3,
    ID3_HEADER_SIZE = 10,
    OGG_HEADER_SIZE = 27,
    OGG_SEARCH_CHUNK = 512,
    OGG_SEARCH_LIMIT = 65536,
    VORBIS_PACKET_PREFIX = 7,
    OPUS_PACKET_PREFIX = 8,
    OPUS_RATE = 48000,
    OPUS_PRE_SKIP_AT = 10,
    BASE64_CHUNK = 256,
    PICTURE_DIMENSIONS = 16
};

typedef struct VorbisKey {
    const char *name;
    TagField field;
} VorbisKey;

static const VorbisKey KEYS[] = {
    {"title", TAG_TITLE},
    {"artist", TAG_ARTIST},
    {"albumartist", TAG_ALBUM_ARTIST},
    {"album", TAG_ALBUM},
    {"genre", TAG_GENRE},
    {"date", TAG_DATE},
    {"discnumber", TAG_DISC},
    {"tracknumber", TAG_TRACK},
    {"albumversion", TAG_ALBUM_VERSION},
    {"replaygain_track_gain", TAG_TRACK_GAIN},
    {"replaygain_album_gain", TAG_ALBUM_GAIN},
};

static const char PICTURE_KEY[] = "metadata_block_picture";

static bool source_read(ByteSource source, uint32_t offset, void *buffer, uint32_t length)
{
    return source.read(source.context, offset, buffer, length);
}

static uint32_t key_length(const uint8_t *entry, uint32_t length)
{
    for (uint32_t index = 0; index < length; index++) {
        if (entry[index] == '=') {
            return index;
        }
    }
    return length;
}

static int field_for_key(const uint8_t *key, uint32_t length)
{
    for (size_t index = 0; index < sizeof KEYS / sizeof KEYS[0]; index++) {
        if (tag_same_text_folded((const char *)key, length, KEYS[index].name)) {
            return (int)KEYS[index].field;
        }
    }
    return -1;
}

static int base64_value(uint8_t character)
{
    if (character == '=') {
        return 0;
    }
    if (character >= 'A' && character <= 'Z') {
        return character - 'A';
    }
    if (character >= 'a' && character <= 'z') {
        return character - 'a' + 26;
    }
    if (character >= '0' && character <= '9') {
        return character - '0' + 52;
    }
    return character == '+' ? 62 : character == '/' ? 63 : -1;
}

static bool base64_picture_is_front(const uint8_t *text, uint32_t length)
{
    if (length < 8) {
        return false;
    }
    uint32_t bits = 0;
    for (int index = 0; index < 6; index++) {
        int value = base64_value(text[index]);
        if (value < 0) {
            return false;
        }
        bits = bits << 6 | (uint32_t)value;
    }
    return (bits >> 4) == FRONT_COVER;
}

static void offer_entry(TagReader *reader, ByteSource source, uint32_t offset, uint32_t length)
{
    uint8_t value[VALUE_CAPACITY];
    uint32_t prefix = length < KEY_CAPACITY ? length : KEY_CAPACITY;
    if (!source_read(source, offset, value, prefix)) {
        return;
    }
    uint32_t key = key_length(value, prefix);
    if (key == prefix) {
        return;
    }
    uint32_t value_offset = offset + key + 1;
    uint32_t value_length = length - key - 1;
    if (tag_same_text_folded((const char *)value, key, PICTURE_KEY)) {
        uint32_t head = value_length < 8 ? value_length : 8;
        if (source_read(source, value_offset, value, head)) {
            tag_offer_picture(reader, (TagPicture){.kind = TAG_PICTURE_BASE64_FLAC_BLOCK,
                                                   .front = base64_picture_is_front(value, head),
                                                   .offset = value_offset,
                                                   .length = value_length});
        }
        return;
    }
    int field = field_for_key(value, key);
    if (field < 0) {
        return;
    }
    uint32_t wanted = value_length < VALUE_CAPACITY ? value_length : VALUE_CAPACITY;
    if (source_read(source, value_offset, value, wanted)) {
        tag_offer(reader, (TagField)field, value, wanted, TAG_UTF8);
    }
}

bool tags_read_vorbis_comment(TagReader *reader, ByteSource source, uint32_t offset, uint32_t limit)
{
    uint8_t word[4];
    if (!source_read(source, offset, word, 4)) {
        return false;
    }
    uint32_t cursor = offset + 4 + tag_le32(word);
    if (cursor < offset || !source_read(source, cursor, word, 4)) {
        return false;
    }
    uint32_t count = tag_le32(word);
    cursor += 4;
    for (uint32_t entry = 0; entry < count; entry++) {
        if (cursor > limit - 4 || !source_read(source, cursor, word, 4)) {
            return false;
        }
        uint32_t length = tag_le32(word);
        cursor += 4;
        if (length > limit - cursor) {
            return false;
        }
        offer_entry(reader, source, cursor, length);
        cursor += length;
    }
    return true;
}

static bool read_file_bytes(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    return tag_read(context, offset, buffer, length);
}

static ByteSource file_source(TagReader *reader)
{
    return (ByteSource){.read = read_file_bytes, .context = reader};
}

static uint32_t synchsafe(const uint8_t *bytes)
{
    return (uint32_t)(bytes[0] & 0x7F) << 21 | (uint32_t)(bytes[1] & 0x7F) << 14 |
           (uint32_t)(bytes[2] & 0x7F) << 7 | (uint32_t)(bytes[3] & 0x7F);
}

static uint32_t skip_id3(const TagReader *reader)
{
    uint32_t offset = 0;
    uint8_t header[ID3_HEADER_SIZE];
    while (tag_read(reader, offset, header, sizeof header) && header[0] == 'I' &&
           header[1] == 'D' && header[2] == '3') {
        offset += ID3_HEADER_SIZE + synchsafe(header + 6);
    }
    return offset;
}

static void read_streaminfo(TagReader *reader, const uint8_t *info)
{
    uint32_t rate = (uint32_t)info[10] << 12 | (uint32_t)info[11] << 4 | info[12] >> 4;
    uint64_t samples = (uint64_t)(info[13] & 0x0F) << 32 | tag_be32(info + 14);
    if (rate > 0) {
        tag_set_duration(reader, (double)samples / (double)rate);
    }
}

static void read_flac_picture(TagReader *reader, uint32_t offset, uint32_t end)
{
    uint8_t word[4];
    if (!tag_read(reader, offset, word, 4)) {
        return;
    }
    bool front = tag_be32(word) == FRONT_COVER;
    uint32_t cursor = offset + 4;
    for (int skipped = 0; skipped < 2; skipped++) {
        if (!tag_read(reader, cursor, word, 4)) {
            return;
        }
        cursor += 4 + tag_be32(word);
    }
    cursor += 16;
    if (cursor > end - 4 || !tag_read(reader, cursor, word, 4)) {
        return;
    }
    uint32_t length = tag_be32(word);
    if (length <= end - cursor - 4) {
        tag_offer_picture(reader, (TagPicture){.kind = TAG_PICTURE_RAW,
                                               .front = front,
                                               .offset = cursor + 4,
                                               .length = length});
    }
}

bool tags_read_flac(TagReader *reader)
{
    uint32_t offset = skip_id3(reader);
    uint8_t header[34];
    if (!tag_read(reader, offset, header, 4) || !tag_same_text((const char *)header, 4, "fLaC")) {
        return false;
    }
    offset += 4;
    bool found_info = false;
    bool last = false;
    while (!last && tag_read(reader, offset, header, 4)) {
        last = (header[0] & 0x80) != 0;
        uint32_t type = header[0] & 0x7F;
        uint32_t length = (uint32_t)header[1] << 16 | (uint32_t)header[2] << 8 | header[3];
        uint32_t body = offset + 4;
        if (length > reader->size - body) {
            return false;
        }
        if (type == BLOCK_STREAMINFO && length >= sizeof header &&
            tag_read(reader, body, header, 34)) {
            read_streaminfo(reader, header);
            found_info = true;
        } else if (type == BLOCK_VORBIS_COMMENT) {
            tags_read_vorbis_comment(reader, file_source(reader), body, body + length);
        } else if (type == BLOCK_PICTURE) {
            read_flac_picture(reader, body, body + length);
        }
        offset = body + length;
    }
    return found_info;
}

static bool read_page(const TagReader *reader, uint32_t offset, OggPage *page)
{
    uint8_t header[OGG_HEADER_SIZE];
    uint8_t segments[255];
    if (!tag_read(reader, offset, header, sizeof header) ||
        !tag_same_text((const char *)header, 4, "OggS")) {
        return false;
    }
    uint32_t count = header[26];
    if (!tag_read(reader, offset + OGG_HEADER_SIZE, segments, count)) {
        return false;
    }
    uint32_t body = 0;
    for (uint32_t index = 0; index < count; index++) {
        body += segments[index];
    }
    *page = (OggPage){.offset = offset,
                      .header_length = OGG_HEADER_SIZE + count,
                      .body_length = body,
                      .granule = tag_le64(header + 6)};
    return true;
}

static bool open_stream(OggStream *stream, TagReader *reader, uint32_t offset)
{
    stream->reader = reader;
    stream->page_start = 0;
    if (!read_page(reader, offset, &stream->first)) {
        return false;
    }
    stream->page = stream->first;
    return true;
}

static bool stream_seek(OggStream *stream, uint32_t offset)
{
    while (offset >= stream->page_start + stream->page.body_length) {
        uint32_t next = stream->page.offset + stream->page.header_length + stream->page.body_length;
        stream->page_start += stream->page.body_length;
        if (!read_page(stream->reader, next, &stream->page)) {
            return false;
        }
    }
    return true;
}

static bool read_stream_bytes(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    OggStream *stream = context;
    uint8_t *out = buffer;
    if (offset < stream->page_start) {
        stream->page = stream->first;
        stream->page_start = 0;
    }
    while (length > 0) {
        if (!stream_seek(stream, offset)) {
            return false;
        }
        uint32_t within = offset - stream->page_start;
        uint32_t chunk = stream->page.body_length - within;
        chunk = chunk < length ? chunk : length;
        uint32_t file_offset = stream->page.offset + stream->page.header_length + within;
        if (!tag_read(stream->reader, file_offset, out, chunk)) {
            return false;
        }
        out += chunk;
        offset += chunk;
        length -= chunk;
    }
    return true;
}

static bool last_page_granule(const TagReader *reader, uint64_t *granule)
{
    uint8_t chunk[OGG_SEARCH_CHUNK + 3];
    uint32_t limit = reader->size < OGG_SEARCH_LIMIT ? reader->size : OGG_SEARCH_LIMIT;
    uint32_t floor = reader->size - limit;
    uint32_t end = reader->size;
    while (end > floor) {
        uint32_t start = end - floor > OGG_SEARCH_CHUNK ? end - OGG_SEARCH_CHUNK : floor;
        uint32_t length = end - start + 3 <= reader->size - start ? end - start + 3 : end - start;
        if (!tag_read(reader, start, chunk, length)) {
            return false;
        }
        for (uint32_t index = length < 4 ? 0 : length - 3; index-- > 0;) {
            OggPage page;
            if (chunk[index] == 'O' && index + 3 < length &&
                tag_same_text((const char *)chunk + index, 4, "OggS") &&
                read_page(reader, start + index, &page)) {
                *granule = page.granule;
                return true;
            }
        }
        end = start;
    }
    return false;
}

bool tags_read_ogg(TagReader *reader)
{
    OggPage first;
    uint8_t identification[16];
    if (!read_page(reader, 0, &first) || first.body_length < sizeof identification ||
        !tag_read(reader, first.header_length, identification, sizeof identification)) {
        return false;
    }
    bool opus = tag_same_text((const char *)identification, OPUS_PACKET_PREFIX, "OpusHead");
    bool vorbis =
        identification[0] == 1 && tag_same_text((const char *)identification + 1, 6, "vorbis");
    if (!opus && !vorbis) {
        return false;
    }
    uint32_t rate = opus ? OPUS_RATE : tag_le32(identification + 12);
    uint64_t pre_skip = opus ? (uint64_t)identification[OPUS_PRE_SKIP_AT] |
                                   (uint64_t)identification[OPUS_PRE_SKIP_AT + 1] << 8
                             : 0;
    OggStream stream;
    if (!open_stream(&stream, reader, first.header_length + first.body_length)) {
        return false;
    }
    ByteSource source = {.read = read_stream_bytes, .context = &stream};
    uint8_t prefix[OPUS_PACKET_PREFIX];
    if (opus && source_read(source, 0, prefix, sizeof prefix) &&
        tag_same_text((const char *)prefix, OPUS_PACKET_PREFIX, "OpusTags")) {
        tags_read_vorbis_comment(reader, source, OPUS_PACKET_PREFIX, UINT32_MAX);
    }
    if (vorbis && source_read(source, 0, prefix, VORBIS_PACKET_PREFIX) && prefix[0] == 3 &&
        tag_same_text((const char *)prefix + 1, 6, "vorbis")) {
        tags_read_vorbis_comment(reader, source, VORBIS_PACKET_PREFIX, UINT32_MAX);
    }
    uint64_t granule = 0;
    if (rate > 0 && last_page_granule(reader, &granule) && granule != UINT64_MAX &&
        granule >= pre_skip) {
        tag_set_duration(reader, (double)(granule - pre_skip) / (double)rate);
    }
    return true;
}

static bool read_picture_bytes(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    TagPictureReader *reader = context;
    uint8_t text[BASE64_CHUNK];
    uint8_t *out = buffer;
    while (length > 0) {
        uint32_t skip = offset % 3;
        uint32_t groups = (skip + length + 2) / 3;
        groups = groups < BASE64_CHUNK / 4 ? groups : BASE64_CHUNK / 4;
        uint32_t at = offset / 3 * 4;
        if (at > reader->text_length || groups * 4 > reader->text_length - at ||
            !read_stream_bytes(&reader->stream, reader->text + at, text, groups * 4)) {
            return false;
        }
        for (uint32_t group = 0; group < groups && length > 0; group++) {
            uint32_t bits = 0;
            for (uint32_t index = 0; index < 4; index++) {
                int value = base64_value(text[group * 4 + index]);
                if (value < 0) {
                    return false;
                }
                bits = bits << 6 | (uint32_t)value;
            }
            for (; skip < 3 && length > 0; skip++, length--, offset++) {
                *out++ = (uint8_t)(bits >> (16 - 8 * skip));
            }
            skip = 0;
        }
    }
    return true;
}

static bool next_field(TagPictureReader *reader, uint32_t *cursor, uint32_t *length)
{
    uint32_t available = reader->text_length / 4 * 3;
    uint8_t word[4];
    if (*cursor > available || available - *cursor < 4 ||
        !read_picture_bytes(reader, *cursor, word, 4)) {
        return false;
    }
    *length = tag_be32(word);
    *cursor += 4;
    return *length <= available - *cursor;
}

static bool open_base64_picture(TagPictureReader *reader, TagPicture *picture)
{
    OggPage first;
    uint32_t cursor = 4;
    uint32_t length = 0;
    reader->text = picture->offset;
    reader->text_length = picture->length;
    if (!read_page(&reader->file, 0, &first) ||
        !open_stream(&reader->stream, &reader->file, first.header_length + first.body_length) ||
        !next_field(reader, &cursor, &length)) {
        return false;
    }
    cursor += length;
    if (!next_field(reader, &cursor, &length)) {
        return false;
    }
    cursor += length + PICTURE_DIMENSIONS;
    if (!next_field(reader, &cursor, &length)) {
        return false;
    }
    *picture = (TagPicture){
        .kind = TAG_PICTURE_RAW, .front = picture->front, .offset = cursor, .length = length};
    return true;
}

bool tags_open_picture(TagPictureReader *reader, ByteSource file, uint32_t size,
                       TagPicture *picture, ByteSource *bytes)
{
    reader->file = (TagReader){.source = file, .size = size};
    *bytes = file;
    if (picture->kind == TAG_PICTURE_BASE64_FLAC_BLOCK) {
        *bytes = (ByteSource){.read = read_picture_bytes, .context = reader};
        if (!open_base64_picture(reader, picture)) {
            return false;
        }
    }
    return picture->kind == TAG_PICTURE_RAW && picture->length > 0;
}
