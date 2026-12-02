#include "dsp/static_noise.h"

#include "dsp/click.h"

enum {
    ONE = 65536,
    TWO_PI_ONE = 411775,
    MAKEUP = 2,
    NOISE_SHIFT = 8,
    RANDOM_MULTIPLIER = 1664525,
    RANDOM_INCREMENT = 1013904223
};

static uint32_t alpha_for(uint32_t cutoff_hz, uint32_t sample_rate)
{
    if (sample_rate == 0) {
        return ONE;
    }
    uint64_t x = (uint64_t)TWO_PI_ONE * cutoff_hz / sample_rate;
    return (uint32_t)(x * ONE / (ONE + x));
}

void static_noise_start(StaticNoise *noise, uint32_t sample_rate, uint32_t seed)
{
    *noise = (StaticNoise){.seed = seed,
                           .low_alpha = alpha_for(STATIC_NOISE_LOW_HZ, sample_rate),
                           .high_alpha = alpha_for(STATIC_NOISE_HIGH_HZ, sample_rate)};
}

void static_noise_set_level(StaticNoise *noise, uint32_t level)
{
    noise->target = level > CLICK_LEVEL_ONE ? CLICK_LEVEL_ONE : level;
}

static int32_t follow(int32_t value, int32_t toward, uint32_t alpha)
{
    return value + (int32_t)(((int64_t)(toward - value) * alpha) / ONE);
}

int32_t static_noise_next(StaticNoise *noise)
{
    int32_t step =
        ((int32_t)noise->target - (int32_t)noise->level) / (1 << STATIC_NOISE_RAMP_SHIFT);
    if (step == 0 && noise->level != noise->target) {
        step = noise->target > noise->level ? 1 : -1;
    }
    noise->level = (uint32_t)((int32_t)noise->level + step);
    noise->seed = noise->seed * RANDOM_MULTIPLIER + RANDOM_INCREMENT;
    int32_t white = (int32_t)(noise->seed >> NOISE_SHIFT) - CLICK_FULL_SCALE;
    noise->smooth = follow(noise->smooth, white, noise->high_alpha);
    noise->floor = follow(noise->floor, noise->smooth, noise->low_alpha);
    int64_t band = (int64_t)(noise->smooth - noise->floor) * MAKEUP;
    return click_add(0, (int32_t)(band * noise->level / CLICK_LEVEL_ONE));
}
