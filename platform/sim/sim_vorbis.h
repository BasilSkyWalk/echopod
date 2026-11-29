#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "codec/ogg.h"
#include "vorbis/vorbis_decoder.h"

enum {
    SIM_VORBIS_PACKET_BYTES = 65536,
    SIM_VORBIS_BLOCK = 1024
};

typedef struct SimVorbis {
    FILE *file;
    uint32_t file_size;
    OggVorbisInfo info;
    OggReader reader;
    VorbisDecoder decoder;
    uint8_t *setup;
    uint8_t packet[SIM_VORBIS_PACKET_BYTES];
    int16_t output[SIM_VORBIS_BLOCK * 2];
    uint32_t frame_first;
    uint32_t buffered;
    uint32_t used;
    uint32_t target;
    bool ended;
} SimVorbis;

bool sim_vorbis_open(SimVorbis *vorbis, const char *path);
uint64_t sim_vorbis_read(SimVorbis *vorbis, float *frames, uint64_t count, uint32_t channels);
bool sim_vorbis_seek(SimVorbis *vorbis, uint64_t frame);
void sim_vorbis_close(SimVorbis *vorbis);
