#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    CLICK_MS = 6,
    CLICK_FULL_SCALE = 1 << 23,
    CLICK_LEVEL_ONE = 65536
};

typedef struct Click {
    uint32_t left;
    uint32_t length;
    uint32_t envelope;
    uint32_t decay;
    uint32_t seed;
} Click;

void click_start(Click *click, uint32_t sample_rate, uint32_t level, uint32_t seed);
bool click_next(Click *click, int32_t *sample);
int32_t click_add(int32_t sample, int32_t tick);
