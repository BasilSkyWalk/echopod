#include "dsp/click.h"

enum {
    DECAY_ONE = 65536,
    DECAY_TIME_HUNDREDTHS = 18,
    NOISE_SHIFT = 8,
    RANDOM_MULTIPLIER = 1664525,
    RANDOM_INCREMENT = 1013904223
};

void click_start(Click *click, uint32_t sample_rate, uint32_t level, uint32_t seed)
{
    uint32_t length = sample_rate * CLICK_MS / 1000;
    uint32_t time = length * DECAY_TIME_HUNDREDTHS / 100;
    uint32_t step = time > 0 ? DECAY_ONE / time : DECAY_ONE;
    *click = (Click){.left = length,
                     .length = length,
                     .envelope = level > CLICK_LEVEL_ONE ? CLICK_LEVEL_ONE : level,
                     .decay = step < DECAY_ONE ? DECAY_ONE - step : 0,
                     .seed = seed};
}

bool click_next(Click *click, int32_t *sample)
{
    if (click->left == 0) {
        return false;
    }
    click->left--;
    click->seed = click->seed * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
    int32_t noise = (int32_t)(click->seed >> NOISE_SHIFT) - CLICK_FULL_SCALE;
    *sample = (int32_t)(((int64_t)noise * click->envelope) / CLICK_LEVEL_ONE);
    click->envelope = (uint32_t)(((uint64_t)click->envelope * click->decay) / DECAY_ONE);
    return true;
}

int32_t click_add(int32_t sample, int32_t tick)
{
    int64_t sum = (int64_t)sample + tick;
    if (sum > CLICK_FULL_SCALE - 1) {
        return CLICK_FULL_SCALE - 1;
    }
    return sum < -CLICK_FULL_SCALE ? -CLICK_FULL_SCALE : (int32_t)sum;
}
