#pragma once

#include <stdint.h>

enum {
    STATIC_NOISE_LOW_HZ = 1200,
    STATIC_NOISE_HIGH_HZ = 4800,
    STATIC_NOISE_RAMP_SHIFT = 9
};

typedef struct StaticNoise {
    uint32_t seed;
    uint32_t level;
    uint32_t target;
    uint32_t low_alpha;
    uint32_t high_alpha;
    int32_t smooth;
    int32_t floor;
} StaticNoise;

void static_noise_start(StaticNoise *noise, uint32_t sample_rate, uint32_t seed);
void static_noise_set_level(StaticNoise *noise, uint32_t level);
int32_t static_noise_next(StaticNoise *noise);
