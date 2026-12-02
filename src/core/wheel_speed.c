#include "core/wheel_speed.h"

void wheel_speed_init(WheelSpeed *speed, uint8_t clicks, uint32_t window_ms)
{
    if (clicks == 0) {
        clicks = 1;
    }
    if (clicks > WHEEL_SPEED_MOST_CLICKS) {
        clicks = WHEEL_SPEED_MOST_CLICKS;
    }
    *speed = (WheelSpeed){.window_ms = window_ms, .clicks = clicks};
}

bool wheel_speed_click(WheelSpeed *speed, uint32_t time_ms)
{
    speed->times[speed->next] = time_ms;
    speed->next = (uint8_t)((speed->next + 1) % speed->clicks);
    if (speed->count < speed->clicks) {
        speed->count++;
    }
    if (speed->count < speed->clicks) {
        return false;
    }
    uint32_t oldest = speed->times[speed->next];
    return time_ms - oldest <= speed->window_ms;
}

void wheel_speed_forget(WheelSpeed *speed)
{
    speed->next = 0;
    speed->count = 0;
}
