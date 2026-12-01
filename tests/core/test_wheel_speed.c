#include "check.h"
#include "core/wheel_speed.h"

enum {
    FAST_CLICKS = 5,
    WINDOW_MS = 350
};

static WheelSpeed make_speed(void)
{
    WheelSpeed speed;
    wheel_speed_init(&speed, FAST_CLICKS, WINDOW_MS);
    return speed;
}

static void the_first_clicks_are_never_fast(void)
{
    WheelSpeed speed = make_speed();
    for (uint32_t index = 0; index < FAST_CLICKS - 1; index++) {
        CHECK(!wheel_speed_click(&speed, 1000 + index));
    }
}

static void the_fifth_click_within_the_window_is_fast(void)
{
    WheelSpeed speed = make_speed();
    for (uint32_t index = 0; index < FAST_CLICKS - 1; index++) {
        wheel_speed_click(&speed, 1000 + index * 80);
    }
    CHECK(wheel_speed_click(&speed, 1000 + 4 * 80));
}

static void five_clicks_spread_wider_than_the_window_are_not_fast(void)
{
    WheelSpeed speed = make_speed();
    for (uint32_t index = 0; index < FAST_CLICKS - 1; index++) {
        wheel_speed_click(&speed, 1000 + index * 90);
    }
    CHECK(!wheel_speed_click(&speed, 1000 + 4 * 90));
}

static void the_window_edge_counts_as_inside(void)
{
    WheelSpeed speed = make_speed();
    wheel_speed_click(&speed, 1000);
    wheel_speed_click(&speed, 1100);
    wheel_speed_click(&speed, 1200);
    wheel_speed_click(&speed, 1300);
    CHECK(wheel_speed_click(&speed, 1000 + WINDOW_MS));
}

static void a_steady_fast_spin_stays_fast(void)
{
    WheelSpeed speed = make_speed();
    uint32_t time_ms = 5000;
    for (int index = 0; index < FAST_CLICKS - 1; index++, time_ms += 40) {
        wheel_speed_click(&speed, time_ms);
    }
    for (int index = 0; index < 20; index++, time_ms += 40) {
        CHECK(wheel_speed_click(&speed, time_ms));
    }
}

static void a_pause_ends_the_fast_spin(void)
{
    WheelSpeed speed = make_speed();
    uint32_t time_ms = 1000;
    for (int index = 0; index < FAST_CLICKS; index++, time_ms += 40) {
        wheel_speed_click(&speed, time_ms);
    }
    CHECK(!wheel_speed_click(&speed, time_ms + 1000));
}

static void forgetting_starts_counting_again(void)
{
    WheelSpeed speed = make_speed();
    for (uint32_t index = 0; index < FAST_CLICKS; index++) {
        wheel_speed_click(&speed, 1000 + index);
    }
    wheel_speed_forget(&speed);
    CHECK(!wheel_speed_click(&speed, 1010));
}

static void timing_survives_clock_wraparound(void)
{
    WheelSpeed speed = make_speed();
    uint32_t time_ms = 0xFFFFFF80u;
    for (int index = 0; index < FAST_CLICKS - 1; index++, time_ms += 50) {
        wheel_speed_click(&speed, time_ms);
    }
    CHECK(wheel_speed_click(&speed, time_ms));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(the_first_clicks_are_never_fast),
        TEST_CASE(the_fifth_click_within_the_window_is_fast),
        TEST_CASE(five_clicks_spread_wider_than_the_window_are_not_fast),
        TEST_CASE(the_window_edge_counts_as_inside),
        TEST_CASE(a_steady_fast_spin_stays_fast),
        TEST_CASE(a_pause_ends_the_fast_spin),
        TEST_CASE(forgetting_starts_counting_again),
        TEST_CASE(timing_survives_clock_wraparound),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
