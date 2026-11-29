#pragma once

#include <stdint.h>

#include "codec/ogg.h"

enum {
    CORE1_VORBIS_BLOCK = 1024
};

typedef struct Core1VorbisHeaders {
    uint32_t magic;
    OggVorbisInfo info;
    uint8_t setup[] __attribute__((aligned(4)));
} Core1VorbisHeaders;
