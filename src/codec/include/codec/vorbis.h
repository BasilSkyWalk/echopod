#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    VORBIS_MAX_ERRORS = 64
};

typedef enum VorbisResult {
    VORBIS_OK,
    VORBIS_SKIPPED,
    VORBIS_FAILED
} VorbisResult;

struct vorbis_info;
struct vorbis_dsp_state;

typedef struct VorbisDecoder {
    struct vorbis_info *info;
    struct vorbis_dsp_state *dsp;
    int64_t packet_number;
    uint32_t position;
    uint32_t channels;
    uint32_t sample_rate;
    uint32_t errors;
    bool known;
} VorbisDecoder;

bool vorbis_decoder_open(VorbisDecoder *decoder, const uint8_t *identification,
                         uint32_t identification_bytes, const uint8_t *setup,
                         uint32_t setup_bytes);
void vorbis_decoder_restart(VorbisDecoder *decoder, bool at_start);
VorbisResult vorbis_decoder_feed(VorbisDecoder *decoder, const uint8_t *packet, uint32_t length,
                                 uint32_t granule, bool end_of_stream);
uint32_t vorbis_decoder_read(VorbisDecoder *decoder, int16_t *pcm, uint32_t frames,
                             uint32_t *first_sample);
void vorbis_decoder_close(VorbisDecoder *decoder);
