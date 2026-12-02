#include "check.h"
#include "dsp/click.h"

enum {
    RATE = 44100,
    HALF = CLICK_LEVEL_ONE / 2
};

static int32_t magnitude(int32_t value)
{
    return value < 0 ? -value : value;
}

static void a_click_lasts_six_milliseconds(void)
{
    Click click;
    click_start(&click, RATE, HALF, 1);
    uint32_t count = 0;
    int32_t sample = 0;
    while (click_next(&click, &sample)) {
        count++;
    }
    CHECK_EQUAL(RATE * CLICK_MS / 1000, count);
    CHECK(!click_next(&click, &sample));
}

static void a_click_fades_away(void)
{
    Click click;
    click_start(&click, RATE, CLICK_LEVEL_ONE, 7);
    int32_t loudest_start = 0;
    int32_t loudest_end = 0;
    int32_t sample = 0;
    for (uint32_t index = 0; click_next(&click, &sample); index++) {
        if (index < 40) {
            loudest_start = magnitude(sample) > loudest_start ? magnitude(sample) : loudest_start;
        }
        if (index >= click.length - 40) {
            loudest_end = magnitude(sample) > loudest_end ? magnitude(sample) : loudest_end;
        }
    }
    CHECK(loudest_start > CLICK_FULL_SCALE / 4);
    CHECK(loudest_end < CLICK_FULL_SCALE / 100);
}

static void the_level_caps_the_loudness(void)
{
    Click click;
    click_start(&click, RATE, HALF, 3);
    int32_t sample = 0;
    while (click_next(&click, &sample)) {
        CHECK(magnitude(sample) <= CLICK_FULL_SCALE / 2);
    }
}

static void a_silent_click_adds_nothing(void)
{
    Click click;
    click_start(&click, RATE, 0, 5);
    int32_t sample = 1;
    while (click_next(&click, &sample)) {
        CHECK_EQUAL(0, sample);
    }
}

static void adding_never_wraps(void)
{
    CHECK_EQUAL(CLICK_FULL_SCALE - 1, click_add(CLICK_FULL_SCALE - 10, 1000));
    CHECK_EQUAL(-CLICK_FULL_SCALE, click_add(-CLICK_FULL_SCALE + 10, -1000));
    CHECK_EQUAL(30, click_add(10, 20));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_click_lasts_six_milliseconds),
        TEST_CASE(a_click_fades_away),
        TEST_CASE(the_level_caps_the_loudness),
        TEST_CASE(a_silent_click_adds_nothing),
        TEST_CASE(adding_never_wraps),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
