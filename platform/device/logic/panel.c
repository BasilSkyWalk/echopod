#include "device/panel.h"

#include <stddef.h>

enum {
    STEP_END = 0xFF,
    SLEEP_OUT_DELAY_MS = 120,
    COMMAND_COLUMNS = 0x2A,
    COMMAND_ROWS = 0x2B,
    COMMAND_WRITE = 0x2C,
    COMMAND_MEMORY_ACCESS = 0x36,
    COMMAND_SLEEP_IN = 0x10,
    COMMAND_SLEEP_OUT = 0x11,
    COMMAND_DISPLAY_OFF = 0x28,
    COMMAND_DISPLAY_ON = 0x29
};

#ifdef ECHO_BOARD_NEO
static const uint8_t MEMORY_ACCESS_FOR[PANEL_ROTATION_COUNT] = {0x60, 0x00, 0xC0};

static const uint8_t NEO_STEPS[] = {
    0x11, 0,    0x36, 1,    0x00, 0x3A, 1,    0x05, 0x21, 0,        0xB2, 5,    0x05, 0x05,
    0x00, 0x33, 0x33, 0xB7, 1,    0x64, 0xBB, 1,    0x2A, 0xC0,     1,    0x2C, 0xC2, 1,
    0x01, 0xC3, 1,    0x13, 0xC4, 1,    0x20, 0xC6, 1,    0x11,     0xD0, 2,    0xA4, 0xA1,
    0xD6, 1,    0xA1, 0xE0, 14,   0xD0, 0x06, 0x06, 0x0E, 0x0D,     0x06, 0x2F, 0x3A, 0x47,
    0x08, 0x15, 0x14, 0x2C, 0x33, 0xE1, 14,   0xD0, 0x06, 0x06,     0x0E, 0x0D, 0x06, 0x2F,
    0x3B, 0x47, 0x08, 0x15, 0x14, 0x2C, 0x33, 0x29, 0,    STEP_END,
};
#else
static const uint8_t MEMORY_ACCESS_FOR[PANEL_ROTATION_COUNT] = {0x60, 0xC0, 0x00};
#endif

static const uint8_t VARIANT_B_STEPS[] = {
    0x11, 0,    0x36, 1,    0x60, 0x3A, 1,    0x05, 0xA4, 2,    0x44, 0x44, 0xB2, 5,
    0x0C, 0x0C, 0x00, 0x33, 0x33, 0xB7, 1,    0x35, 0xBB, 1,    0x1A, 0xC0, 1,    0x2C,
    0xC2, 1,    0x01, 0xC3, 1,    0x0B, 0xC4, 1,    0x20, 0xC6, 1,    0x0F, 0xD0, 2,
    0xA4, 0xA1, 0xD6, 1,    0xA1, 0xE0, 14,   0xF0, 0x06, 0x0B, 0x07, 0x07, 0x24, 0x2E,
    0x32, 0x46, 0x37, 0x13, 0x13, 0x2D, 0x33, 0xE1, 14,   0xF0, 0x02, 0x06, 0x09, 0x08,
    0x05, 0x29, 0x44, 0x42, 0x38, 0x14, 0x14, 0x2A, 0x30, 0x2A, 4,    0x00, 0x00, 0x00,
    0xEF, 0x2B, 4,    0x00, 0x23, 0x00, 0xCC, 0x21, 0,    0x29, 0,    0x2C, 0,    STEP_END,
};

static const uint8_t VARIANT_A_STEPS[] = {
    0x11, 0,    0xDF, 4,    0x5A, 0x69, 0x02, 0x01, 0x36, 1,    0x60, 0x3A, 1,
    0x05, 0xB2, 5,    0x0B, 0x0B, 0x00, 0x33, 0x33, 0xB7, 1,    0x75, 0xBB, 1,
    0x28, 0xC0, 1,    0x2C, 0xC2, 1,    0x01, 0xC3, 1,    0x1F, 0xC5, 1,    0x2A,
    0xC6, 1,    0x13, 0xD0, 1,    0xA7, 0xD0, 2,    0xA4, 0xA1, 0xD6, 1,    0xA1,
    0xE0, 14,   0xF0, 0x05, 0x0A, 0x06, 0x06, 0x03, 0x2B, 0x32, 0x43, 0x36, 0x11,
    0x10, 0x2B, 0x32, 0xE1, 14,   0xF0, 0x08, 0x0C, 0x0B, 0x09, 0x24, 0x2B, 0x22,
    0x43, 0x38, 0x15, 0x16, 0x2F, 0x37, 0x21, 0,    0x29, 0,    0x2C, 0,    STEP_END,
};

static size_t send_step(const PanelBus *bus, const uint8_t *step)
{
    uint8_t count = step[1];
    bus->command(bus->context, step[0]);
    for (uint8_t index = 0; index < count; index++) {
        bus->data(bus->context, step[2 + index]);
    }
    if (step[0] == 0x11) {
        bus->delay_ms(bus->context, SLEEP_OUT_DELAY_MS);
    }
    return 2u + count;
}

void panel_send_init(const PanelBus *bus, PanelVariant variant)
{
    const uint8_t *step = variant == PANEL_VARIANT_A ? VARIANT_A_STEPS : VARIANT_B_STEPS;
#ifdef ECHO_BOARD_NEO
    if (variant == PANEL_VARIANT_NEO) {
        step = NEO_STEPS;
    }
#endif
    while (*step != STEP_END) {
        step += send_step(bus, step);
    }
}

static void send_range(const PanelBus *bus, uint8_t command, int first, int last)
{
    bus->command(bus->context, command);
    bus->data(bus->context, (uint8_t)(first >> 8));
    bus->data(bus->context, (uint8_t)first);
    bus->data(bus->context, (uint8_t)(last >> 8));
    bus->data(bus->context, (uint8_t)last);
}

void panel_set_rotation(const PanelBus *bus, PanelRotation rotation)
{
    if (rotation >= PANEL_ROTATION_COUNT) {
        rotation = PANEL_LANDSCAPE;
    }
    bus->command(bus->context, COMMAND_MEMORY_ACCESS);
    bus->data(bus->context, MEMORY_ACCESS_FOR[rotation]);
}

void panel_begin_write(const PanelBus *bus, PanelWindow window)
{
    bool landscape = window.rotation == PANEL_LANDSCAPE;
    int first_column = window.x + (landscape ? 0 : PANEL_FIRST_VISIBLE_ROW);
    int first_row = window.y + (landscape ? PANEL_FIRST_VISIBLE_ROW : 0);
    send_range(bus, COMMAND_COLUMNS, first_column, first_column + window.width - 1);
    send_range(bus, COMMAND_ROWS, first_row, first_row + window.height - 1);
    bus->command(bus->context, COMMAND_WRITE);
}

PanelVariant panel_variant_of_id(uint32_t id)
{
    return (id & PANEL_ID_VARIANT_MASK) == PANEL_ID_VARIANT_A ? PANEL_VARIANT_A : PANEL_VARIANT_B;
}

uint32_t panel_bus_word(uint32_t shadow, uint8_t value, bool data)
{
    uint32_t bus_bits = (0xFFu << PANEL_BUS_DATA_SHIFT) | PANEL_BUS_WR | PANEL_BUS_DC;
    uint32_t word = (shadow & ~bus_bits) | ((uint32_t)value << PANEL_BUS_DATA_SHIFT);
    return data ? word | PANEL_BUS_DC : word;
}

void panel_sleep(const PanelBus *bus)
{
    bus->command(bus->context, COMMAND_DISPLAY_OFF);
    bus->command(bus->context, COMMAND_SLEEP_IN);
}

void panel_wake(const PanelBus *bus)
{
    bus->command(bus->context, COMMAND_SLEEP_OUT);
}

void panel_show(const PanelBus *bus)
{
    bus->command(bus->context, COMMAND_DISPLAY_ON);
}
