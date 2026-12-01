#include "hal/input.h"
#include "board.h"
#include "device/battery_gauge.h"
#include "device/key_ladder.h"
#include "device/key_scanner.h"
#include "device/wheel_decoder.h"
#include "gpio.h"
#include "irq.h"
#include "registers.h"

#define ADC_RESULT (SARADC_BASE + 0x00u)
#define ADC_CONTROL (SARADC_BASE + 0x08u)
#define ADC_RESULT_MASK 0x3FFu
#define ADC_CHANNEL_MASK 0x7u
#define ADC_KEY_CHANNEL 0x1u
#define ADC_BATTERY_CHANNEL 0x0u
#define ADC_POWER_ON (1u << 3)
#define ADC_START (1u << 4)
#define ADC_INTERRUPT_STATUS (1u << 6)

static const GpioPin POWER_KEY = {2, 5};
#ifdef ECHO_BOARD_NEO
static const GpioPin OK_KEY = {2, 14};
static const GpioPin WHEEL_A = {2, 12};
static const GpioPin WHEEL_B = {2, 13};
static WheelDecoder wheel;
static uint32_t last_scan_ms;
static uint16_t last_ladder;
#endif

enum {
    SCANS_PER_BATTERY_READING = 200,
    BOOT_READING_WAIT_MS = 2
};

static KeyScanner scanner;
static BatteryGauge gauge;
static bool conversion_started;
static bool battery_pending;
static uint32_t scans;
static bool power_released;

static void start_conversion(uint32_t channel)
{
    uint32_t control = register_read(ADC_CONTROL) & ~ADC_START;
    register_write(ADC_CONTROL, control);
    control &= ~(ADC_CHANNEL_MASK | ADC_INTERRUPT_STATUS);
    register_write(ADC_CONTROL, control | channel | ADC_POWER_ON | ADC_START);
}

static uint8_t pressed_keys(uint16_t reading)
{
    uint8_t mask = key_ladder_mask(reading);
#ifdef ECHO_BOARD_NEO
    if (!gpio_read(OK_KEY)) {
        mask = (uint8_t)(mask | (1u << KEY_PLAY));
    }
#endif
    bool power = gpio_read(POWER_KEY);
    power_released = power_released || !power;
    return power && power_released ? (uint8_t)(mask | (1u << KEY_POWER)) : mask;
}

static void record_battery(void)
{
    if (battery_gauge_known(&gauge)) {
        board_start_record_battery(battery_gauge_millivolts(&gauge));
    }
}

uint16_t board_battery_boot_reading(void)
{
    start_conversion(ADC_BATTERY_CHANNEL);
    board_delay_ms(BOOT_READING_WAIT_MS);
    return (uint16_t)(register_read(ADC_RESULT) & ADC_RESULT_MASK);
}

void board_input_start(void)
{
    gpio_mux(POWER_KEY, GPIO_FUNCTION_GPIO);
    gpio_input(POWER_KEY);
    key_scanner_init(&scanner);
#ifdef ECHO_BOARD_NEO
    gpio_mux(OK_KEY, GPIO_FUNCTION_GPIO);
    gpio_input(OK_KEY);
    gpio_mux(WHEEL_A, GPIO_FUNCTION_GPIO);
    gpio_input(WHEEL_A);
    gpio_mux(WHEEL_B, GPIO_FUNCTION_GPIO);
    gpio_input(WHEEL_B);
    wheel_decoder_init(&wheel, gpio_read(WHEEL_A), gpio_read(WHEEL_B));
#endif
    battery_gauge_init(&gauge);
    start_conversion(ADC_KEY_CHANNEL);
    conversion_started = true;
}

#ifdef ECHO_BOARD_NEO
void board_input_sample_wheel(void)
{
    if (!conversion_started) {
        return;
    }
    int click = wheel_decoder_sample(&wheel, gpio_read(WHEEL_A), gpio_read(WHEEL_B));
    if (click != 0) {
        (void)key_scanner_tap(&scanner, click > 0 ? KEY_WHEEL_DOWN : KEY_WHEEL_UP, last_scan_ms);
    }
}

WheelDecoder board_input_wheel(void)
{
    uint32_t primask = irq_save();
    WheelDecoder copy = wheel;
    irq_restore(primask);
    return copy;
}

HalInputProbe hal_input_probe(void)
{
    WheelDecoder copy = board_input_wheel();
    return (HalInputProbe){
        .wheel_steps = copy.steps, .wheel_skips = copy.skips, .ladder = last_ladder};
}
#endif

void board_input_sample(uint32_t now_ms)
{
#ifdef ECHO_BOARD_NEO
    last_scan_ms = now_ms;
#endif
    if (!conversion_started) {
        return;
    }
    uint16_t reading = (uint16_t)(register_read(ADC_RESULT) & ADC_RESULT_MASK);
    if (battery_pending) {
        battery_gauge_add(&gauge, reading);
        battery_pending = false;
        record_battery();
    } else {
#ifdef ECHO_BOARD_NEO
        last_ladder = reading;
#endif
        key_scanner_sample(&scanner, pressed_keys(reading), now_ms);
    }
    scans++;
    battery_pending = scans % SCANS_PER_BATTERY_READING == 0;
    start_conversion(battery_pending ? ADC_BATTERY_CHANNEL : ADC_KEY_CHANNEL);
}

void board_battery_restart(void)
{
    uint32_t primask = irq_save();
    battery_gauge_restart(&gauge);
    irq_restore(primask);
}

BatteryGauge board_battery_gauge(void)
{
    uint32_t primask = irq_save();
    BatteryGauge copy = gauge;
    irq_restore(primask);
    return copy;
}

bool hal_input_next_transition(HalKeyTransition *transition)
{
    uint32_t primask = irq_save();
    bool found = key_scanner_next(&scanner, transition);
    irq_restore(primask);
    return found;
}

bool board_input_pending(void)
{
    return scanner.count != 0;
}

void hal_input_drop_presses(void)
{
    uint32_t primask = irq_save();
    key_scanner_drop_presses(&scanner);
    irq_restore(primask);
}

void board_wait_for_key(void)
{
    HalKeyTransition transition;
    while (hal_input_next_transition(&transition)) {
    }
    for (;;) {
        board_display_service();
        if (hal_input_next_transition(&transition) && transition.pressed) {
            return;
        }
    }
}
