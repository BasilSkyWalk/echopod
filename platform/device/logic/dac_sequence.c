#include "device/dac_sequence.h"

#include <stddef.h>

enum {
    MICROSECONDS_PER_MILLISECOND = 1000,
#ifdef ECHO_BOARD_NEO
    CHIP_COUNT = 1,
#else
    CHIP_COUNT = 2,
#endif
    STATUS_MAP = 0x0F0000,
    STATUS_NOT_READY = 0x03,
    POWER_CONTROL_MAP = 0x020000,
    SERIAL_PORT_BIT = 0x40,
    HEADPHONE_BIT = 0x10,
    RELEASE_WAIT_US = 100,
    RATE_MAP = 0x01000B,
    RATE_SETTLE_MS = 10,
    MONO_GROUPS = 4,
    MONO_ITEMS = 6
};

typedef struct Write {
    uint32_t map;
    uint8_t value;
} Write;

#define PCM_VOLUME_B 0x090001u
#define PCM_VOLUME_A 0x090002u
#define HEADPHONE_GAIN 0x080000u

enum {
    TOP_VOLUME_VALUE = 0x7A,
    BALANCED_TOP_VOLUME_VALUE = 0x7D,
    BLUETOOTH_TOP_VOLUME_VALUE = 0x87,
    SINGLE_ENDED_FLOOR_VOLUME_VALUE = 0xB3,
    BALANCED_FLOOR_VOLUME_VALUE = 0xC8,
    LOW_END_STEPS = 3,
    FILTER_COUNT = 5,
    FILTER_MAP = 0x090000,
    BALANCE_UNITS_PER_STEP = 2,
    RAMP_STEP = 6,
    RAMP_FLOOR = 0xC0,
    VOLUME_STEP_NUMERATOR = 12,
    VOLUME_STEP_DENOMINATOR = 5,
    GAIN_HIGH_VALUE = 0x31,
    GAIN_LOW_VALUE = 0x10
};

#ifdef ECHO_BOARD_NEO
static const uint8_t CHIPS[CHIP_COUNT] = {DAC_RIGHT_ADDRESS};
#else
static const uint8_t CHIPS[CHIP_COUNT] = {DAC_LEFT_ADDRESS, DAC_RIGHT_ADDRESS};
#endif
static const uint8_t FILTER_VALUES[FILTER_COUNT] = {0x02, 0x42, 0x82, 0xC2, 0x22};
static const uint8_t CHANNEL_VALUES[2] = {0x07, 0x0F};

static const Write AFTER_STATUS[] = {
    {0x0F0010, 0xE7}, {0x020000, 0xF6}, {0x01000C, 0x04}, {0x040010, 0x01}, {0x040011, 0x00},
    {0x040012, 0x08}, {0x040013, 0x00}, {0x040014, 0x1F}, {0x040015, 0x00}, {0x040016, 0x3F},
    {0x040017, 0x00}, {0x040018, 0x0C}, {0x040019, 0x0A}, {0x050000, 0x00}, {0x050001, 0x00},
};

static const Write BEFORE_MONO[] = {
    {0x090000, 0x02}, {PCM_VOLUME_B, DAC_VOLUME_MUTED}, {PCM_VOLUME_A, DAC_VOLUME_MUTED},
#ifdef ECHO_BOARD_NEO
    {0x090003, 0xAC},
#else
    {0x090003, 0xEC},
#endif
    {0x090004, 0x00},
};

static const uint8_t MONO_OFFSETS[MONO_ITEMS] = {0x09, 0x0A, 0x0B, 0x0C, 0x0F, 0x10};
static const uint8_t MONO_VALUES[MONO_GROUPS][MONO_ITEMS] = {
    {0x2F, 0xB4, 0x25, 0x80, 0x55, 0xFA},
    {0x2F, 0xB4, 0x25, 0x80, 0x4E, 0xFD},
    {0x2F, 0xB4, 0x25, 0x80, 0x7C, 0xFD},
    {0x2F, 0xB4, 0x25, 0x80, 0x52, 0xFE},
};

static const Write AFTER_MONO[] = {
    {0x080000, 0x10}, {0x0D0000, 0x04}, {0x0D0001, 0x00}, {0x0F0010, 0x87}, {0x0F0011, 0x07},
    {0x010006, 0x04}, {0x01000D, 0x02}, {0x010010, 0x99}, {0x180000, 0x45}, {0x010010, 0x00},
};

static void wait_ms(const DacBus *bus, uint32_t milliseconds)
{
    bus->delay_us(bus->context, milliseconds * MICROSECONDS_PER_MILLISECOND);
}

static void set_pin(const DacBus *bus, DacPin pin, bool level)
{
    bus->set_pin(bus->context, pin, level);
}

static bool write_both(const DacBus *bus, uint32_t map, uint8_t value)
{
    for (int chip = 0; chip < CHIP_COUNT; chip++) {
        if (!bus->write(bus->context, CHIPS[chip], map, value)) {
            return false;
        }
    }
    return true;
}

static bool write_all(const DacBus *bus, const Write *writes, size_t count)
{
    for (size_t index = 0; index < count; index++) {
        if (!write_both(bus, writes[index].map, writes[index].value)) {
            return false;
        }
    }
    return true;
}

static bool write_channel_values(const DacBus *bus)
{
    for (int chip = 0; chip < CHIP_COUNT; chip++) {
        uint8_t value = CHANNEL_VALUES[chip];
#ifdef ECHO_BOARD_NEO
        uint8_t second = CHANNEL_VALUES[1];
#else
        uint8_t second = value;
#endif
        if (!bus->write(bus->context, CHIPS[chip], 0x05000A, value) ||
            !bus->write(bus->context, CHIPS[chip], 0x05000B, second)) {
            return false;
        }
    }
    return true;
}

static bool write_mono_table(const DacBus *bus)
{
#ifdef ECHO_BOARD_NEO
    (void)bus;
    return true;
#endif
    for (uint32_t group = 0; group < MONO_GROUPS; group++) {
        for (int item = 0; item < MONO_ITEMS; item++) {
            uint32_t map = 0x180000u + group * 0x10u + MONO_OFFSETS[item];
            if (!write_both(bus, map, MONO_VALUES[group][item])) {
                return false;
            }
        }
    }
    return true;
}

static bool release_power_bit(const DacBus *bus, uint8_t bit)
{
    for (int chip = 0; chip < CHIP_COUNT; chip++) {
        uint8_t value = 0;
        bus->delay_us(bus->context, RELEASE_WAIT_US);
        if (!bus->read(bus->context, CHIPS[chip], POWER_CONTROL_MAP, &value) ||
            !bus->write(bus->context, CHIPS[chip], POWER_CONTROL_MAP, (uint8_t)(value & ~bit))) {
            return false;
        }
    }
    return true;
}

static DacResult read_status(const DacBus *bus)
{
    int not_ready = 0;
    for (int chip = 0; chip < CHIP_COUNT; chip++) {
        uint8_t status = 0;
        if (!bus->read(bus->context, CHIPS[chip], STATUS_MAP, &status)) {
            return DAC_NO_REPLY;
        }
        not_ready += (status & STATUS_NOT_READY) == STATUS_NOT_READY ? 1 : 0;
    }
    return not_ready == CHIP_COUNT ? DAC_NOT_READY : DAC_READY;
}

void dac_power_pins(const DacBus *bus)
{
    set_pin(bus, DAC_PIN_MUTE, true);
    set_pin(bus, DAC_PIN_ENABLE_A, true);
#ifdef ECHO_BOARD_NEO
    set_pin(bus, DAC_PIN_AMP, true);
    set_pin(bus, DAC_PIN_RESET, true);
    set_pin(bus, DAC_PIN_AMP, false);
    set_pin(bus, DAC_PIN_ENABLE_B, true);
    wait_ms(bus, 11);
    set_pin(bus, DAC_PIN_RESET, false);
    set_pin(bus, DAC_PIN_AMP, true);
    wait_ms(bus, 20);
    return;
#endif
    set_pin(bus, DAC_PIN_ENABLE_B, true);
    wait_ms(bus, 2);
    set_pin(bus, DAC_PIN_RESET, false);
    wait_ms(bus, 1);
    set_pin(bus, DAC_PIN_RESET, true);
    wait_ms(bus, 8);
    set_pin(bus, DAC_PIN_RESET, false);
    wait_ms(bus, 2);
}

bool dac_probe(const DacBus *bus)
{
#ifdef ECHO_BOARD_NEO
    uint8_t id = 0;
    return bus->read(bus->context, CHIPS[0], 0x010000, &id);
#endif
    return write_both(bus, 0x000000, 0x00);
}

static bool start_up(const DacBus *bus)
{
    if (!write_both(bus, 0x0B0000, 0x1F)) {
        return false;
    }
    wait_ms(bus, 80);
    set_pin(bus, DAC_PIN_AMP, true);
    return write_both(bus, 0x020052, 0x02);
}

static bool set_up_blocks(const DacBus *bus)
{
    if (!write_all(bus, AFTER_STATUS, sizeof AFTER_STATUS / sizeof AFTER_STATUS[0]) ||
        !write_channel_values(bus) ||
        !write_all(bus, BEFORE_MONO, sizeof BEFORE_MONO / sizeof BEFORE_MONO[0]) ||
        !write_mono_table(bus) || !write_both(bus, 0x0B0000, 0x1F)) {
        return false;
    }
    wait_ms(bus, 80);
    return write_all(bus, AFTER_MONO, sizeof AFTER_MONO / sizeof AFTER_MONO[0]);
}

static bool write_rate(const DacBus *bus, uint8_t rate_byte)
{
    if (!write_both(bus, RATE_MAP, rate_byte)) {
        return false;
    }
    wait_ms(bus, RATE_SETTLE_MS);
    return true;
}

bool dac_set_rate(const DacBus *bus, uint8_t rate_byte)
{
    return write_channel_values(bus) && write_rate(bus, rate_byte);
}

static bool release_outputs(const DacBus *bus, uint8_t rate_byte)
{
    if (!release_power_bit(bus, SERIAL_PORT_BIT) || !write_both(bus, 0x010010, 0x99) ||
        !write_both(bus, 0x080032, 0x20) || !release_power_bit(bus, HEADPHONE_BIT)) {
        return false;
    }
    wait_ms(bus, 10);
    return write_both(bus, 0x080032, 0x00) && write_both(bus, 0x010010, 0x00) &&
           write_rate(bus, rate_byte);
}

DacResult dac_configure(const DacBus *bus, uint8_t rate_byte)
{
    if (!start_up(bus)) {
        return DAC_NO_REPLY;
    }
    DacResult status = read_status(bus);
    if (status != DAC_READY) {
        return status;
    }
    return set_up_blocks(bus) && release_outputs(bus, rate_byte) ? DAC_READY : DAC_NO_REPLY;
}

void dac_set_volume(const DacBus *bus, uint8_t volume)
{
    write_both(bus, PCM_VOLUME_B, volume);
    write_both(bus, PCM_VOLUME_A, volume);
}

uint8_t dac_balance_volume(uint8_t volume, uint8_t balance, bool left_chip)
{
    if (volume == DAC_VOLUME_MUTED) {
        return volume;
    }
    uint32_t steps = 0;
    if (left_chip && balance > DAC_BALANCE_CENTER) {
        steps = balance - DAC_BALANCE_CENTER;
    } else if (!left_chip && balance < DAC_BALANCE_CENTER) {
        steps = DAC_BALANCE_CENTER - balance;
    }
    uint32_t value = volume + steps * BALANCE_UNITS_PER_STEP;
    return value < DAC_VOLUME_MUTED ? (uint8_t)value : (uint8_t)(DAC_VOLUME_MUTED - 1);
}

void dac_set_balanced_volume(const DacBus *bus, uint8_t volume, uint8_t balance)
{
    for (int chip = 0; chip < CHIP_COUNT; chip++) {
#ifdef ECHO_BOARD_NEO
        (void)balance;
        uint8_t value = dac_balance_volume(volume, DAC_BALANCE_CENTER, true);
#else
        uint8_t value = dac_balance_volume(volume, balance, chip == 0);
#endif
        bus->write(bus->context, CHIPS[chip], PCM_VOLUME_B, value);
        bus->write(bus->context, CHIPS[chip], PCM_VOLUME_A, value);
    }
}

void dac_set_filter(const DacBus *bus, uint8_t filter)
{
    write_both(bus, FILTER_MAP, FILTER_VALUES[filter < FILTER_COUNT ? filter : 0]);
}

void dac_set_gain(const DacBus *bus, bool high)
{
    write_both(bus, HEADPHONE_GAIN, high ? GAIN_HIGH_VALUE : GAIN_LOW_VALUE);
}

static uint32_t curve_top(DacCurve curve)
{
    switch (curve) {
    case DAC_CURVE_BALANCED:
        return BALANCED_TOP_VOLUME_VALUE;
    case DAC_CURVE_BLUETOOTH:
        return BLUETOOTH_TOP_VOLUME_VALUE;
    case DAC_CURVE_SINGLE_ENDED:
    case DAC_CURVE_BLUETOOTH_LOUD:
        break;
    }
    return TOP_VOLUME_VALUE;
}

static uint32_t curve_floor(DacCurve curve)
{
    switch (curve) {
    case DAC_CURVE_BALANCED:
        return BALANCED_FLOOR_VOLUME_VALUE;
    case DAC_CURVE_SINGLE_ENDED:
        return SINGLE_ENDED_FLOOR_VOLUME_VALUE;
    case DAC_CURVE_BLUETOOTH:
    case DAC_CURVE_BLUETOOTH_LOUD:
        break;
    }
    return 0;
}

uint8_t dac_volume_with_gain(uint8_t value, int gain_half_db, DacCurve curve)
{
    if (value == DAC_VOLUME_MUTED) {
        return value;
    }
    int32_t loudest = (int32_t)(curve_top(curve) - VOLUME_STEP_NUMERATOR * DAC_VOLUME_LEVELS /
                                                       VOLUME_STEP_DENOMINATOR);
    int32_t gained = (int32_t)value - gain_half_db;
    if (gained < loudest) {
        gained = value < loudest ? value : loudest;
    }
    return gained < DAC_VOLUME_MUTED ? (uint8_t)gained : (uint8_t)(DAC_VOLUME_MUTED - 1);
}

uint8_t dac_volume_value(uint8_t level, DacCurve curve)
{
    if (level == 0) {
        return DAC_VOLUME_MUTED;
    }
    uint32_t capped = level < DAC_VOLUME_LEVELS ? level : DAC_VOLUME_LEVELS;
    uint32_t top = curve_top(curve);
    uint32_t floor = curve_floor(curve);
    if (floor != 0 && capped <= LOW_END_STEPS) {
        uint32_t target =
            top - VOLUME_STEP_NUMERATOR * (LOW_END_STEPS + 1) / VOLUME_STEP_DENOMINATOR;
        return (uint8_t)(floor - (floor - target) * (capped - 1) / LOW_END_STEPS);
    }
    return (uint8_t)(top - VOLUME_STEP_NUMERATOR * capped / VOLUME_STEP_DENOMINATOR);
}

void dac_output_on(const DacBus *bus, uint8_t volume, bool release_mute)
{
    set_pin(bus, DAC_PIN_ENABLE_A, true);
    if (release_mute) {
        set_pin(bus, DAC_PIN_MUTE, false);
    }
    set_pin(bus, DAC_PIN_AMP, true);
    write_channel_values(bus);
    dac_set_volume(bus, volume);
    wait_ms(bus, 10);
}

void dac_output_off(const DacBus *bus)
{
    set_pin(bus, DAC_PIN_MUTE, true);
    set_pin(bus, DAC_PIN_ENABLE_A, true);
    dac_set_volume(bus, DAC_VOLUME_MUTED);
    write_both(bus, 0x020000, 0x10);
    wait_ms(bus, 5);
    write_both(bus, 0x0B0000, 0x00);
    wait_ms(bus, 10);
    set_pin(bus, DAC_PIN_AMP, false);
    set_pin(bus, DAC_PIN_RESET, true);
    set_pin(bus, DAC_PIN_ENABLE_B, false);
}

void dac_set_muted(const DacBus *bus, bool muted, uint8_t volume)
{
    if (muted) {
        set_pin(bus, DAC_PIN_MUTE, true);
        dac_set_volume(bus, DAC_VOLUME_MUTED);
        return;
    }
    dac_set_volume(bus, volume);
    set_pin(bus, DAC_PIN_MUTE, false);
}

uint8_t dac_ramp_next(uint8_t current, uint8_t target)
{
    if (current < target) {
        uint32_t next = target - current > RAMP_STEP ? current + RAMP_STEP : target;
        return next >= RAMP_FLOOR ? target : (uint8_t)next;
    }
    if (current > RAMP_FLOOR) {
        return target > RAMP_FLOOR ? target : RAMP_FLOOR;
    }
    return current - target > RAMP_STEP ? (uint8_t)(current - RAMP_STEP) : target;
}
