#include "hal/power.h"
#include "board.h"
#include "dac.h"
#include "emmc.h"
#include "gpio.h"
#include "hal/clock.h"
#include "hal/system.h"
#include "registers.h"
#include "usb.h"

#define GRF_PORT2_LOW_PULL (GRF_BASE + 0x50u)
#define POWER_KEY_PULL_OFF 0x00200000u

static const GpioPin POWER_KEY = {2, 5};
static const GpioPin POWER_HOLD = {2, 6};
static const GpioPin CHARGE_STATUS = {2, 3};
static const GpioPin DEBUG_SERIAL_OUT = {0, 14};
static const GpioPin DAC_RESET = {2, 1};

enum {
    START_HOLD_MS = 1000,
    CUT_WAIT_MS = 1000,
    RELEASE_SETTLE_US = 5000
};

static bool charge_status_ready;
static HalPowerHold boot_hold;
static bool usb_start;
static uint32_t savings_changed;

uint32_t hal_system_power_savings(void)
{
    return HAL_SAVINGS_DEFAULT ^ savings_changed;
}

bool board_saving(uint32_t saving)
{
    return (hal_system_power_savings() & saving) != 0;
}

void hal_system_set_power_savings(uint32_t wanted)
{
    savings_changed = wanted ^ HAL_SAVINGS_DEFAULT;
    board_core1_follow_savings();
    dac_path_follow_route();
}

HalPowerInfo hal_system_power_info(void)
{
    return (HalPowerInfo){.clock_mhz = hal_system_clock_mhz(),
                          .sleep_percent = board_sleep_percent(),
                          .dark_sleep_percent = board_dark_sleep_percent(),
                          .core1_load = board_core1_load_percent(),
                          .panel_on = board_display_awake(),
                          .dac_on = dac_path_is_up(),
                          .amp_on = dac_path_amp_on(),
                          .core1_on = board_core1_streaming(),
                          .underruns = board_audio_underruns()};
}

void board_power_hold(void)
{
    boot_hold = (HalPowerHold){.function = (uint8_t)gpio_function(POWER_HOLD),
                               .output = gpio_is_output(POWER_HOLD),
                               .high = gpio_output_level(POWER_HOLD)};
    gpio_mux(POWER_HOLD, GPIO_FUNCTION_GPIO);
    gpio_output(POWER_HOLD, true);
#ifdef ECHO_BOARD_NEO
    gpio_mux((GpioPin){2, 8}, GPIO_FUNCTION_GPIO);
    gpio_output((GpioPin){2, 8}, true);
    gpio_mux((GpioPin){2, 0}, GPIO_FUNCTION_GPIO);
    gpio_output((GpioPin){2, 0}, true);
    gpio_mux((GpioPin){0, 14}, GPIO_FUNCTION_GPIO);
    gpio_output((GpioPin){0, 14}, true);
#endif
    gpio_mux(POWER_KEY, GPIO_FUNCTION_GPIO);
    gpio_input(POWER_KEY);
    register_write(GRF_PORT2_LOW_PULL, POWER_KEY_PULL_OFF);
    boot_hold.usb_power = usb_vbus_present();
    boot_hold.key_down = gpio_read(POWER_KEY);
    bool held_by_key = boot_hold.output && boot_hold.high;
    usb_start = boot_hold.usb_power && !boot_hold.key_down && !held_by_key;
}

HalPowerHold hal_power_boot_hold(void)
{
    return boot_hold;
}

bool hal_power_take_usb_start(void)
{
    bool started = usb_start;
    usb_start = false;
    return started;
}

void hal_power_confirm_start(bool hold_required)
{
    static bool checked;
    if (checked) {
        return;
    }
    checked = true;
    if (!hold_required || boot_hold.usb_power || usb_vbus_present() ||
        hal_system_start_info().warm) {
        return;
    }
    while (gpio_read(POWER_KEY) && hal_clock_milliseconds() < START_HOLD_MS) {
    }
    if (gpio_read(POWER_KEY)) {
        return;
    }
    board_backlight_off();
    gpio_output(POWER_HOLD, false);
    board_delay_ms(CUT_WAIT_MS);
    gpio_output(POWER_HOLD, true);
}
static BatteryDisplay display;
static bool usb_seen;
static bool usb_before;

static bool charging_now(bool usb_power)
{
    if (!charge_status_ready) {
        gpio_mux(CHARGE_STATUS, GPIO_FUNCTION_GPIO);
        gpio_input(CHARGE_STATUS);
        charge_status_ready = true;
    }
    return usb_power && !gpio_read(CHARGE_STATUS);
}

HalBattery hal_power_battery(void)
{
    bool usb_power = usb_vbus_present();
    if (usb_seen && usb_power != usb_before) {
        board_battery_restart();
    }
    usb_seen = true;
    usb_before = usb_power;
    BatteryGauge gauge = board_battery_gauge();
    bool charging = charging_now(usb_power);
    if (!battery_gauge_known(&gauge)) {
        return (HalBattery){.known = false, .usb_power = usb_power, .charging = charging};
    }
    return (HalBattery){.known = true,
                        .percent = battery_display_update(&display,
                                                          battery_gauge_percent(&gauge, charging),
                                                          usb_power, hal_clock_milliseconds()),
                        .charging = charging,
                        .usb_power = usb_power,
                        .millivolts = (uint16_t)battery_gauge_recent_millivolts(&gauge)};
}

static void drive_low(GpioPin pin)
{
    gpio_mux(pin, GPIO_FUNCTION_GPIO);
    gpio_output(pin, false);
}

static void release_power_hold(void)
{
    if (emmc_is_sd_nand()) {
        drive_low(DEBUG_SERIAL_OUT);
        drive_low(DAC_RESET);
        board_delay_us(RELEASE_SETTLE_US);
    }
    __asm__ volatile("cpsid i" ::: "memory");
    board_start_record_power_off();
    drive_low(POWER_HOLD);
    for (;;) {
        board_watchdog_kick();
    }
}

void board_power_cut(void)
{
    board_backlight_off();
    board_bluetooth_off();
    release_power_hold();
}

bool board_power_key_down(void)
{
    return gpio_read(POWER_KEY);
}

void hal_power_off(void)
{
    board_stall_pause(true);
    while (gpio_read(POWER_KEY)) {
    }
    dac_path_stop_if_up();
    board_backlight_off();
    board_bluetooth_off();
    release_power_hold();
}
