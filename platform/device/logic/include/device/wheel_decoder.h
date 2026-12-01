#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    WHEEL_STEPS_PER_CLICK = 1,
    WHEEL_CLOCKWISE_SIGN = 1
};

typedef struct WheelDecoder {
    uint8_t lines;
    int8_t partial;
    int32_t steps;
    uint32_t skips;
} WheelDecoder;

void wheel_decoder_init(WheelDecoder *decoder, bool a, bool b);
int wheel_decoder_sample(WheelDecoder *decoder, bool a, bool b);
