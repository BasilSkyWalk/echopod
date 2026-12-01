#include "check.h"
#include "device/key_scanner.h"
#include "device/wheel_decoder.h"

static const bool CLOCKWISE[4][2] = {{false, false}, {false, true}, {true, true}, {true, false}};

static int turn(WheelDecoder *decoder, int transitions)
{
    int clicks = 0;
    int position = 0;
    for (int index = 0; index < (transitions < 0 ? -transitions : transitions); index++) {
        position = (position + (transitions < 0 ? 3 : 1)) % 4;
        clicks += wheel_decoder_sample(decoder, CLOCKWISE[position][0], CLOCKWISE[position][1]);
    }
    return clicks;
}

static WheelDecoder resting_decoder(void)
{
    WheelDecoder decoder;
    wheel_decoder_init(&decoder, false, false);
    return decoder;
}

static void a_still_wheel_gives_nothing(void)
{
    WheelDecoder decoder = resting_decoder();
    CHECK_EQUAL(0, wheel_decoder_sample(&decoder, false, false));
    CHECK_EQUAL(0, decoder.steps);
}

static void turning_one_way_counts_every_transition(void)
{
    WheelDecoder decoder = resting_decoder();
    int clicks = turn(&decoder, 8);
    CHECK_EQUAL(8, decoder.steps * WHEEL_CLOCKWISE_SIGN);
    CHECK_EQUAL(8 / WHEEL_STEPS_PER_CLICK, clicks * WHEEL_CLOCKWISE_SIGN);
}

static void turning_back_counts_the_other_way(void)
{
    WheelDecoder decoder = resting_decoder();
    int clicks = turn(&decoder, -8);
    CHECK_EQUAL(-8, decoder.steps * WHEEL_CLOCKWISE_SIGN);
    CHECK_EQUAL(-8 / WHEEL_STEPS_PER_CLICK, clicks * WHEEL_CLOCKWISE_SIGN);
}

static void a_jump_over_a_state_is_counted_as_a_skip(void)
{
    WheelDecoder decoder = resting_decoder();
    CHECK_EQUAL(0, wheel_decoder_sample(&decoder, true, true));
    CHECK_EQUAL(1u, decoder.skips);
    CHECK_EQUAL(0, decoder.steps);
}

static void a_tap_queues_a_press_and_its_release(void)
{
    KeyScanner scanner;
    key_scanner_init(&scanner);
    CHECK(key_scanner_tap(&scanner, KEY_WHEEL_DOWN, 40));
    HalKeyTransition transition = {0};
    CHECK(key_scanner_next(&scanner, &transition));
    CHECK_EQUAL(KEY_WHEEL_DOWN, transition.key);
    CHECK(transition.pressed);
    CHECK(key_scanner_next(&scanner, &transition));
    CHECK_EQUAL(KEY_WHEEL_DOWN, transition.key);
    CHECK(!transition.pressed);
    CHECK_EQUAL(40u, transition.time_ms);
    CHECK(!key_scanner_next(&scanner, &transition));
}

static void taps_leave_room_for_held_key_releases(void)
{
    KeyScanner scanner;
    key_scanner_init(&scanner);
    int accepted = 0;
    while (key_scanner_tap(&scanner, KEY_WHEEL_UP, 0)) {
        accepted++;
    }
    CHECK(accepted > 0);
    CHECK(KEY_SCANNER_QUEUE_CAPACITY - scanner.count >= KEY_POWER + 1);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_still_wheel_gives_nothing),
        TEST_CASE(turning_one_way_counts_every_transition),
        TEST_CASE(turning_back_counts_the_other_way),
        TEST_CASE(a_jump_over_a_state_is_counted_as_a_skip),
        TEST_CASE(a_tap_queues_a_press_and_its_release),
        TEST_CASE(taps_leave_room_for_held_key_releases),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
