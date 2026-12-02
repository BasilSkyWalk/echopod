#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "gfx/color.h"
#include "hal/storage.h"
#include "library/covers.h"
#include "library/library.h"

enum {
    ALBUM_COLORS_VERSION = 1,
    ALBUM_COLORS_HEADER_BYTES = 16,
    ALBUM_COLORS_NONE = 0,
    ALBUM_COLORS_SCRATCH_PIXELS = COVER_HALF_PIXELS
};

extern const char ALBUM_COLORS_PATH[];

typedef struct AlbumColors {
    HalFile file;
    bool available;
    uint32_t count;
} AlbumColors;

typedef struct AlbumColorsBuild {
    const Library *library;
    uint16_t *scratch;
    void (*progress)(uint32_t done, uint32_t total);
} AlbumColorsBuild;

Color album_colors_main(const Color *pixels, uint32_t count);
bool album_colors_build(AlbumColorsBuild build);
bool album_colors_open(AlbumColors *colors, const Library *library);
void album_colors_close(AlbumColors *colors);
bool album_colors_get(const AlbumColors *colors, uint16_t album, Color *color);
