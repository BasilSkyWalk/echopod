#include "test_pattern_screen.h"

#include <stddef.h>

#include "core/deadline.h"
#include "core/i18n.h"
#include "hal/display.h"
#ifdef ECHO_NEO
#include "core/string_builder.h"
#include "fonts/fonts.h"
#include "hal/input.h"
#include "ui/label.h"
#endif

enum {
    BAR_COUNT = 8,
    BAR_HEIGHT = 110,
    BAR_WIDTH = HAL_DISPLAY_WIDTH / BAR_COUNT,
    MOVER_SIZE = 20,
    MOVER_TOP = 116,
    MOVER_TRAVEL = HAL_DISPLAY_WIDTH - MOVER_SIZE,
    MOVER_SPEED_PX_PER_S = 150,
    MILLISECONDS_PER_SECOND = 1000,
    INDICATOR_LEFT = 8,
    INDICATOR_TOP = 144,
    INDICATOR_WIDTH = 44,
    INDICATOR_HEIGHT = 20,
    INDICATOR_GAP = 8
};

typedef struct Rgb {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} Rgb;

static const Rgb BAR_COLORS[BAR_COUNT] = {
    {255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
    {255, 0, 255},   {255, 0, 0},   {0, 0, 255},   {0, 0, 0},
};

static Color color_of(Rgb rgb)
{
    return color_from_rgb(rgb.red, rgb.green, rgb.blue);
}

Color test_pattern_first_bar_color(void)
{
    return color_of(BAR_COLORS[0]);
}

Color test_pattern_idle_color(void)
{
    return color_from_rgb(80, 80, 80);
}

Color test_pattern_gesture_color(KeyGesture gesture)
{
    switch (gesture) {
    case KEY_GESTURE_PRESS:
        return color_from_rgb(0, 200, 0);
    case KEY_GESTURE_LONG_PRESS:
        return color_from_rgb(255, 140, 0);
    case KEY_GESTURE_REPEAT:
        return color_from_rgb(0, 120, 255);
    }
    return test_pattern_idle_color();
}

Rect test_pattern_key_indicator(Key key)
{
    int left = INDICATOR_LEFT + (int)key * (INDICATOR_WIDTH + INDICATOR_GAP);
    return (Rect){left, INDICATOR_TOP, INDICATOR_WIDTH, INDICATOR_HEIGHT};
}

static int bounce_offset(uint32_t elapsed_ms)
{
    uint64_t distance = (uint64_t)elapsed_ms * MOVER_SPEED_PX_PER_S / MILLISECONDS_PER_SECOND;
    uint32_t period = 2 * MOVER_TRAVEL;
    uint32_t phase = (uint32_t)(distance % period);
    return (int)(phase <= MOVER_TRAVEL ? phase : period - phase);
}

static void draw_color_bars(Canvas *canvas)
{
    for (int bar = 0; bar < BAR_COUNT; bar++) {
        Rect area = {bar * BAR_WIDTH, 0, BAR_WIDTH, BAR_HEIGHT};
        canvas_fill_rect(canvas, area, color_of(BAR_COLORS[bar]));
    }
}

static void draw_mover(const TestPatternScreen *screen, Canvas *canvas)
{
    int left = bounce_offset(screen->now_ms - screen->started_at_ms);
    Rect area = {left, MOVER_TOP, MOVER_SIZE, MOVER_SIZE};
    canvas_fill_rect(canvas, area, color_from_rgb(255, 255, 255));
}

static Color indicator_color(const KeyFlash *flash)
{
    return flash->active ? test_pattern_gesture_color(flash->gesture) : test_pattern_idle_color();
}

static void draw_indicators(const TestPatternScreen *screen, Canvas *canvas)
{
    for (int index = 0; index < KEY_COUNT; index++) {
        Key key = (Key)index;
        canvas_fill_rect(canvas, test_pattern_key_indicator(key),
                         indicator_color(&screen->flashes[key]));
    }
}

#ifdef ECHO_NEO
static void append_signed(StringBuilder *builder, int32_t value)
{
    if (value < 0) {
        string_builder_append_char(builder, '-');
        value = -value;
    }
    string_builder_append_unsigned(builder, (uint32_t)value);
}

static void draw_probe(Canvas *canvas)
{
    HalInputProbe probe = hal_input_probe();
    char text[64];
    StringBuilder builder = string_builder_make(text, sizeof text);
    string_builder_append(&builder, "Wheel ");
    append_signed(&builder, probe.wheel_steps);
    string_builder_append(&builder, "  skips ");
    string_builder_append_unsigned(&builder, probe.wheel_skips);
    string_builder_append(&builder, "  ADC ");
    string_builder_append_unsigned(&builder, probe.ladder);
    Rect area = {INDICATOR_LEFT, INDICATOR_TOP + 2 * INDICATOR_HEIGHT, HAL_DISPLAY_LONG_SIDE, 24};
    canvas_fill_rect(canvas, area, color_from_rgb(0, 0, 0));
    label_draw(canvas,
               (TextStyle){.font = &FONT_INTER_REGULAR_16, .color = color_from_rgb(255, 255, 255)},
               (Label){.area = area, .text = text});
}
#endif

static void draw(void *context, Canvas *canvas)
{
    const TestPatternScreen *screen = context;
    draw_color_bars(canvas);
    draw_mover(screen, canvas);
    draw_indicators(screen, canvas);
#ifdef ECHO_NEO
    draw_probe(canvas);
#endif
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    TestPatternScreen *screen = context;
    screen->flashes[event.key] = (KeyFlash){
        .gesture = event.gesture,
        .until_ms = now_ms + TEST_PATTERN_FLASH_MS,
        .active = true,
    };
#ifdef ECHO_NEO
    bool leaving = event.key == KEY_BACK;
#else
    bool leaving = event.key == KEY_BACK && event.gesture == KEY_GESTURE_LONG_PRESS;
#endif
    return leaving ? screen_action_pop() : screen_action_none();
}

static void update(void *context, uint32_t now_ms)
{
    TestPatternScreen *screen = context;
    screen->now_ms = now_ms;
    for (int index = 0; index < KEY_COUNT; index++) {
        KeyFlash *flash = &screen->flashes[index];
        if (flash->active && deadline_reached(now_ms, flash->until_ms)) {
            flash->active = false;
        }
    }
}

static void enter(void *context, uint32_t now_ms)
{
    TestPatternScreen *pattern = context;
    pattern->started_at_ms = now_ms;
    pattern->now_ms = now_ms;
    for (int index = 0; index < KEY_COUNT; index++) {
        pattern->flashes[index].active = false;
    }
}

Screen *test_pattern_screen_init(TestPatternScreen *pattern)
{
    *pattern = (TestPatternScreen){0};
    pattern->screen = (Screen){
        .title = i18n_text(STR_DIAG_KEY_TEST),
        .context = pattern,
        .full_screen = true,
        .stays_on_wake = true,
        .enter = enter,
        .handle_key = handle_key,
        .update = update,
        .draw = draw,
    };
    return &pattern->screen;
}
