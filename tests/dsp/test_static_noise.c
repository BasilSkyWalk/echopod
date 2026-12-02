#include "check.h"
#include "dsp/click.h"
#include "dsp/static_noise.h"

enum {
    RATE = 44100,
    SETTLE = 4096,
    SPAN = 8192
};

static uint64_t energy(StaticNoise *noise, uint32_t count)
{
    uint64_t total = 0;
    for (uint32_t index = 0; index < count; index++) {
        int64_t sample = static_noise_next(noise) / 256;
        total += (uint64_t)(sample * sample);
    }
    return total;
}

static void silent_until_given_a_level(void)
{
    StaticNoise noise;
    static_noise_start(&noise, RATE, 3);
    CHECK_EQUAL(0, energy(&noise, SPAN));
}

static void louder_with_a_higher_level(void)
{
    StaticNoise quiet;
    StaticNoise loud;
    static_noise_start(&quiet, RATE, 5);
    static_noise_start(&loud, RATE, 5);
    static_noise_set_level(&quiet, CLICK_LEVEL_ONE / 8);
    static_noise_set_level(&loud, CLICK_LEVEL_ONE / 2);
    (void)energy(&quiet, SETTLE);
    (void)energy(&loud, SETTLE);
    uint64_t soft = energy(&quiet, SPAN);
    uint64_t strong = energy(&loud, SPAN);
    CHECK(soft > 0);
    CHECK(strong > soft * 8);
}

static void the_level_ramps_instead_of_jumping(void)
{
    StaticNoise noise;
    static_noise_start(&noise, RATE, 9);
    static_noise_set_level(&noise, CLICK_LEVEL_ONE);
    (void)static_noise_next(&noise);
    CHECK(noise.level > 0);
    CHECK(noise.level < CLICK_LEVEL_ONE / 64);
    (void)energy(&noise, SETTLE * 2);
    CHECK(noise.level == CLICK_LEVEL_ONE);
    static_noise_set_level(&noise, 0);
    (void)energy(&noise, SETTLE * 2);
    CHECK_EQUAL(0, noise.level);
}

static void stays_inside_full_scale(void)
{
    StaticNoise noise;
    static_noise_start(&noise, 192000, 11);
    static_noise_set_level(&noise, CLICK_LEVEL_ONE * 4);
    CHECK_EQUAL(CLICK_LEVEL_ONE, noise.target);
    for (int index = 0; index < SPAN; index++) {
        int32_t sample = static_noise_next(&noise);
        CHECK(sample < CLICK_FULL_SCALE && sample >= -CLICK_FULL_SCALE);
    }
}

static void low_rumble_is_filtered_out(void)
{
    StaticNoise noise;
    static_noise_start(&noise, RATE, 13);
    static_noise_set_level(&noise, CLICK_LEVEL_ONE);
    (void)energy(&noise, SETTLE);
    int64_t sum = 0;
    for (int index = 0; index < SPAN; index++) {
        sum += static_noise_next(&noise);
    }
    int64_t mean = sum / SPAN;
    CHECK(mean < CLICK_FULL_SCALE / 64 && mean > -CLICK_FULL_SCALE / 64);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(silent_until_given_a_level),         TEST_CASE(louder_with_a_higher_level),
        TEST_CASE(the_level_ramps_instead_of_jumping), TEST_CASE(stays_inside_full_scale),
        TEST_CASE(low_rumble_is_filtered_out),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
