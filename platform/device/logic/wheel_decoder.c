#include "device/wheel_decoder.h"

static const int8_t STEP_FOR[16] = {0, 1, -1, 0, -1, 0, 0, 1, 1, 0, 0, -1, 0, -1, 1, 0};

static uint8_t lines_of(bool a, bool b)
{
    return (uint8_t)((a ? 2u : 0u) | (b ? 1u : 0u));
}

void wheel_decoder_init(WheelDecoder *decoder, bool a, bool b)
{
    *decoder = (WheelDecoder){.lines = lines_of(a, b)};
}

int wheel_decoder_sample(WheelDecoder *decoder, bool a, bool b)
{
    uint8_t lines = lines_of(a, b);
    uint8_t previous = decoder->lines;
    decoder->lines = lines;
    if (lines == previous) {
        return 0;
    }
    int step = STEP_FOR[previous << 2 | lines];
    if (step == 0) {
        decoder->skips++;
        decoder->partial = 0;
        return 0;
    }
    step *= WHEEL_CLOCKWISE_SIGN;
    decoder->steps += step;
    if ((decoder->partial > 0 && step < 0) || (decoder->partial < 0 && step > 0)) {
        decoder->partial = 0;
    }
    decoder->partial = (int8_t)(decoder->partial + step);
    if (decoder->partial >= WHEEL_STEPS_PER_CLICK) {
        decoder->partial = 0;
        return 1;
    }
    if (decoder->partial <= -WHEEL_STEPS_PER_CLICK) {
        decoder->partial = 0;
        return -1;
    }
    return 0;
}
