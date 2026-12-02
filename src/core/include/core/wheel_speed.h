#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    WHEEL_SPEED_MOST_CLICKS = 8
};

typedef struct WheelSpeed {
    uint32_t times[WHEEL_SPEED_MOST_CLICKS];
    uint32_t window_ms;
    uint8_t clicks;
    uint8_t next;
    uint8_t count;
} WheelSpeed;

void wheel_speed_init(WheelSpeed *speed, uint8_t clicks, uint32_t window_ms);
bool wheel_speed_click(WheelSpeed *speed, uint32_t time_ms);
void wheel_speed_forget(WheelSpeed *speed);
