#include "engine/album_colors.h"

#include "engine/cover_cache.h"

enum {
    BATCH = 64,
    MAGIC = 0x4C4F4345
};

const char ALBUM_COLORS_PATH[] = "/.echo/colors.bin";

static void put_le32(uint8_t *bytes, uint32_t value)
{
    for (int index = 0; index < 4; index++) {
        bytes[index] = (uint8_t)(value >> (8 * index));
    }
}

static uint32_t le32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 |
           (uint32_t)bytes[3] << 24;
}

static bool read_covers(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    return hal_file_read(*(const HalFile *)context, offset, buffer, length);
}

static Color color_of(AlbumColorsBuild build, Covers *covers, uint16_t album)
{
    uint32_t record;
    if (!covers_find(covers, library_album_key(build.library, album), &record) ||
        !covers_read(covers, record, COVER_HALF, build.scratch)) {
        return ALBUM_COLORS_NONE;
    }
    return album_colors_main(build.scratch, ALBUM_COLORS_SCRATCH_PIXELS);
}

static bool make_room(uint32_t size)
{
    HalReserveResult reserved = hal_file_reserve(ALBUM_COLORS_PATH, size);
    if (reserved == HAL_RESERVE_EXISTS) {
        reserved = hal_file_grow(ALBUM_COLORS_PATH, size);
    }
    return reserved == HAL_RESERVE_EXISTS || reserved == HAL_RESERVE_CREATED;
}

static bool write_colors(AlbumColorsBuild build, Covers *covers, uint32_t count)
{
    uint16_t batch[BATCH];
    for (uint32_t first = 0; first < count; first += BATCH) {
        uint32_t size = count - first < BATCH ? count - first : BATCH;
        for (uint32_t index = 0; index < size; index++) {
            batch[index] = covers != NULL ? color_of(build, covers, (uint16_t)(first + index))
                                          : ALBUM_COLORS_NONE;
        }
        if (!hal_file_write_at(ALBUM_COLORS_PATH, ALBUM_COLORS_HEADER_BYTES + 2 * first, batch,
                               2 * size)) {
            return false;
        }
        if (build.progress != NULL) {
            build.progress(first + size, count);
        }
    }
    return true;
}

static bool write_header(const Library *library, uint32_t count)
{
    uint8_t header[ALBUM_COLORS_HEADER_BYTES] = {0};
    put_le32(header, MAGIC);
    put_le32(header + 4, ALBUM_COLORS_VERSION);
    put_le32(header + 8, library_fingerprint(library));
    put_le32(header + 12, count);
    return hal_file_write_at(ALBUM_COLORS_PATH, 0, header, sizeof header);
}

bool album_colors_build(AlbumColorsBuild build)
{
    uint32_t count = library_count(build.library, LIBRARY_ALBUMS);
    uint8_t blank[ALBUM_COLORS_HEADER_BYTES] = {0};
    if (!make_room(ALBUM_COLORS_HEADER_BYTES + 2 * count) ||
        !hal_file_write_at(ALBUM_COLORS_PATH, 0, blank, sizeof blank)) {
        return false;
    }
    HalFile file;
    Covers covers;
    bool opened = hal_file_open(&file, COVER_CACHE_PATH);
    ByteSource source = {.read = read_covers, .context = &file};
    bool have_covers = opened && covers_open(&covers, source, file.size);
    bool written = write_colors(build, have_covers ? &covers : NULL, count);
    if (opened) {
        hal_file_close(&file);
    }
    return written && write_header(build.library, count);
}

bool album_colors_open(AlbumColors *colors, const Library *library)
{
    uint8_t header[ALBUM_COLORS_HEADER_BYTES];
    *colors = (AlbumColors){.available = false};
    if (!hal_file_open(&colors->file, ALBUM_COLORS_PATH)) {
        return false;
    }
    bool valid = hal_file_read(colors->file, 0, header, sizeof header) && le32(header) == MAGIC &&
                 le32(header + 4) == ALBUM_COLORS_VERSION &&
                 le32(header + 8) == library_fingerprint(library);
    if (!valid) {
        hal_file_close(&colors->file);
        return false;
    }
    colors->count = le32(header + 12);
    colors->available = true;
    return true;
}

void album_colors_close(AlbumColors *colors)
{
    if (colors->available) {
        hal_file_close(&colors->file);
    }
    colors->available = false;
}

bool album_colors_get(const AlbumColors *colors, uint16_t album, Color *color)
{
    uint8_t bytes[2];
    if (!colors->available || album >= colors->count ||
        !hal_file_read(colors->file, ALBUM_COLORS_HEADER_BYTES + 2u * album, bytes, sizeof bytes)) {
        return false;
    }
    Color value = (Color)(bytes[0] | bytes[1] << 8);
    if (value == ALBUM_COLORS_NONE) {
        return false;
    }
    *color = value;
    return true;
}
