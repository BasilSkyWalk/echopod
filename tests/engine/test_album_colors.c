#include "check.h"
#include "engine/album_colors.h"

enum {
    PIXELS = 100
};

static void fill(Color *pixels, uint32_t from, uint32_t to, Color color)
{
    for (uint32_t index = from; index < to; index++) {
        pixels[index] = color;
    }
}

static void a_plain_cover_is_its_own_colour(void)
{
    Color pixels[PIXELS];
    Color red = COLOR_RGB(0xB9, 0x47, 0x2F);
    fill(pixels, 0, PIXELS, red);
    CHECK_EQUAL(red, album_colors_main(pixels, PIXELS));
}

static void the_most_common_colour_wins_over_a_brighter_minority(void)
{
    Color pixels[PIXELS];
    Color blue = COLOR_RGB(0x2F, 0x4A, 0x5C);
    fill(pixels, 0, 70, blue);
    fill(pixels, 70, PIXELS, COLOR_RGB(0xF0, 0xF0, 0xF0));
    CHECK_EQUAL(blue, album_colors_main(pixels, PIXELS));
}

static void shades_in_the_winning_group_are_averaged(void)
{
    Color pixels[PIXELS];
    fill(pixels, 0, 50, (Color)(20u << 11 | 10u << 5 | 4u));
    fill(pixels, 50, PIXELS, (Color)(22u << 11 | 12u << 5 | 6u));
    CHECK_EQUAL((Color)(21u << 11 | 11u << 5 | 5u), album_colors_main(pixels, PIXELS));
}

static void a_black_cover_is_kept_apart_from_no_colour(void)
{
    Color pixels[PIXELS];
    fill(pixels, 0, PIXELS, 0);
    Color main = album_colors_main(pixels, PIXELS);
    CHECK(main != ALBUM_COLORS_NONE);
    CHECK(color_luminance(main) < 16);
}

static void no_pixels_give_no_colour(void)
{
    CHECK_EQUAL(ALBUM_COLORS_NONE, album_colors_main(NULL, 0));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_plain_cover_is_its_own_colour),
        TEST_CASE(the_most_common_colour_wins_over_a_brighter_minority),
        TEST_CASE(shades_in_the_winning_group_are_averaged),
        TEST_CASE(a_black_cover_is_kept_apart_from_no_colour),
        TEST_CASE(no_pixels_give_no_colour),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
