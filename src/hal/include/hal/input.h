#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/key.h"

typedef struct HalKeyTransition {
    Key key;
    bool pressed;
    uint32_t time_ms;
} HalKeyTransition;

bool hal_input_next_transition(HalKeyTransition *transition);
void hal_input_drop_presses(void);

#ifdef ECHO_NEO
typedef struct HalInputProbe {
    int32_t wheel_steps;
    uint32_t wheel_skips;
    uint16_t ladder;
} HalInputProbe;

HalInputProbe hal_input_probe(void);
#endif
