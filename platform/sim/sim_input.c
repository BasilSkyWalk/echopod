#include "sim_input.h"

#include <stdbool.h>
#include <stddef.h>

#include "hal/input.h"

enum {
    TRANSITION_CAPACITY = 32
};

typedef struct KeyBinding {
    SDL_Keycode keycode;
    Key key;
} KeyBinding;

typedef struct TransitionQueue {
    HalKeyTransition items[TRANSITION_CAPACITY];
    int start;
    int length;
} TransitionQueue;

#ifdef ECHO_NEO
static const KeyBinding KEY_BINDINGS[] = {
    {SDLK_UP, KEY_WHEEL_UP},       {SDLK_LEFT, KEY_WHEEL_UP},        {SDLK_DOWN, KEY_WHEEL_DOWN},
    {SDLK_RIGHT, KEY_WHEEL_DOWN},  {SDLK_RETURN, KEY_PLAY},          {SDLK_SPACE, KEY_PLAY},
    {SDLK_EQUALS, KEY_VOLUME_UP},  {SDLK_PLUS, KEY_VOLUME_UP},       {SDLK_KP_PLUS, KEY_VOLUME_UP},
    {SDLK_MINUS, KEY_VOLUME_DOWN}, {SDLK_KP_MINUS, KEY_VOLUME_DOWN}, {SDLK_p, KEY_POWER},
};
#else
static const KeyBinding KEY_BINDINGS[] = {
    {SDLK_UP, KEY_VOLUME_DOWN}, {SDLK_DOWN, KEY_VOLUME_UP}, {SDLK_RETURN, KEY_PLAY},
    {SDLK_SPACE, KEY_PLAY},     {SDLK_m, KEY_MENU},         {SDLK_TAB, KEY_MENU},
    {SDLK_BACKSPACE, KEY_BACK}, {SDLK_ESCAPE, KEY_BACK},    {SDLK_p, KEY_POWER},
};
#endif

static TransitionQueue queue;

static bool find_binding(SDL_Keycode keycode, Key *key)
{
    for (size_t index = 0; index < sizeof KEY_BINDINGS / sizeof KEY_BINDINGS[0]; index++) {
        if (KEY_BINDINGS[index].keycode == keycode) {
            *key = KEY_BINDINGS[index].key;
            return true;
        }
    }
    return false;
}

static void enqueue(HalKeyTransition transition)
{
    if (queue.length == TRANSITION_CAPACITY) {
        return;
    }
    queue.items[(queue.start + queue.length) % TRANSITION_CAPACITY] = transition;
    queue.length++;
}

#ifdef ECHO_NEO
static int32_t sim_wheel_steps;
#endif

static void turn_wheel(Key key, uint32_t time_ms)
{
#ifdef ECHO_NEO
    sim_wheel_steps += key == KEY_WHEEL_DOWN ? 1 : -1;
#endif
    enqueue((HalKeyTransition){.key = key, .pressed = true, .time_ms = time_ms});
    enqueue((HalKeyTransition){.key = key, .pressed = false, .time_ms = time_ms});
}

void sim_input_handle_event(const SDL_Event *event)
{
#ifdef ECHO_NEO
    if (event->type == SDL_MOUSEWHEEL) {
        int clicks = event->wheel.y;
        if (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
            clicks = -clicks;
        }
        for (; clicks > 0; clicks--) {
            turn_wheel(KEY_WHEEL_UP, event->wheel.timestamp);
        }
        for (; clicks < 0; clicks++) {
            turn_wheel(KEY_WHEEL_DOWN, event->wheel.timestamp);
        }
        return;
    }
#endif
    bool is_key_event = event->type == SDL_KEYDOWN || event->type == SDL_KEYUP;
    Key key;
    if (!is_key_event || !find_binding(event->key.keysym.sym, &key)) {
        return;
    }
    if (key == KEY_WHEEL_UP || key == KEY_WHEEL_DOWN) {
        if (event->type == SDL_KEYDOWN) {
            turn_wheel(key, event->key.timestamp);
        }
        return;
    }
    if (event->key.repeat != 0) {
        return;
    }
    enqueue((HalKeyTransition){
        .key = key,
        .pressed = event->type == SDL_KEYDOWN,
        .time_ms = event->key.timestamp,
    });
}

#ifdef ECHO_NEO
HalInputProbe hal_input_probe(void)
{
    return (HalInputProbe){.wheel_steps = sim_wheel_steps, .wheel_skips = 0, .ladder = 1023};
}
#endif

void sim_input_inject(Key key, bool pressed, uint32_t time_ms)
{
    enqueue((HalKeyTransition){.key = key, .pressed = pressed, .time_ms = time_ms});
}

bool hal_input_next_transition(HalKeyTransition *transition)
{
    if (queue.length == 0) {
        return false;
    }
    *transition = queue.items[queue.start];
    queue.start = (queue.start + 1) % TRANSITION_CAPACITY;
    queue.length--;
    return true;
}

void hal_input_drop_presses(void)
{
    int kept = 0;
    for (int index = 0; index < queue.length; index++) {
        HalKeyTransition transition = queue.items[(queue.start + index) % TRANSITION_CAPACITY];
        if (!transition.pressed) {
            queue.items[(queue.start + kept) % TRANSITION_CAPACITY] = transition;
            kept++;
        }
    }
    queue.length = kept;
}
