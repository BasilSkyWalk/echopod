#include "hal/clock.h"
#include "board.h"
#include "device/stall_watch.h"
#include "device/tick_clock.h"
#include "hal/system.h"
#include "irq.h"
#include "loop_bench.h"
#include "registers.h"

#define SYSTICK_ENABLE_INTERRUPT_CORE_CLOCK 0x7u

enum {
    MICROSECONDS_PER_PERIOD = 1000,
    PERIODS_PER_KEY_SCAN = 5
};

static TickClock clock;
static uint32_t periods_since_scan;
static StallWatch stall_watch;

static uint32_t period_of(uint32_t ticks_per_microsecond)
{
    return ticks_per_microsecond * MICROSECONDS_PER_PERIOD;
}

static bool reload_pending(void)
{
    return (register_read(SCB_ICSR) & SCB_ICSR_PENDSTSET) != 0;
}

static TickReading read_counter(void)
{
    bool pending = reload_pending();
    uint32_t counter = register_read(SYSTICK_CURRENT);
    if (!pending && reload_pending()) {
        pending = true;
        counter = register_read(SYSTICK_CURRENT);
    }
    return (TickReading){.counter = counter, .reload_pending = pending};
}

void board_clock_start(void)
{
    uint32_t ticks_per_microsecond = board_boot_ticks_per_microsecond();
    uint32_t period = period_of(ticks_per_microsecond);
    register_write(SYSTICK_CTRL, 0);
    register_write(SYSTICK_RELOAD, period - 1);
    register_write(SYSTICK_CURRENT, 0);
    register_write(SCB_ICSR, SCB_ICSR_PENDSTCLR);
    tick_clock_init(&clock, ticks_per_microsecond, period);
    register_write(SYSTICK_CTRL, SYSTICK_ENABLE_INTERRUPT_CORE_CLOCK);
    irq_enable();
}

void board_clock_set_rate(uint32_t ticks_per_microsecond)
{
    uint32_t primask = irq_save();
    uint32_t period = period_of(ticks_per_microsecond);
    tick_clock_set_rate(&clock, read_counter(), ticks_per_microsecond, period);
    register_write(SYSTICK_RELOAD, period - 1);
    register_write(SYSTICK_CURRENT, 0);
    register_write(SCB_ICSR, SCB_ICSR_PENDSTCLR);
    irq_restore(primask);
}

__attribute__((naked)) void device_systick_entry(void)
{
    __asm__ volatile("mrs r0, msp\n\tb board_systick_handler");
}

__attribute__((used)) void board_systick_handler(const uint32_t *frame)
{
    tick_clock_reload(&clock);
    board_bluetooth_tick();
#ifdef ECHO_BOARD_NEO
    board_input_sample_wheel();
#endif
    periods_since_scan++;
    if (periods_since_scan < PERIODS_PER_KEY_SCAN) {
        return;
    }
    periods_since_scan = 0;
    board_watchdog_kick();
    uint32_t now_ms = tick_clock_milliseconds(&clock, read_counter());
    board_input_sample(now_ms);
    board_start_record_tick(now_ms);
    if (stall_watch_check(&stall_watch, now_ms)) {
        board_stall_report(frame);
    }
    if (stall_watch.tripped) {
        board_panic_poll_power(now_ms);
    }
}

void board_stall_beat(void)
{
    stall_watch_beat(&stall_watch, hal_clock_milliseconds());
}

void hal_system_keep_alive(void)
{
    board_stall_beat();
    board_display_service();
}

void board_stall_pause(bool paused)
{
    uint32_t primask = irq_save();
    stall_watch_pause(&stall_watch, paused, tick_clock_milliseconds(&clock, read_counter()));
    irq_restore(primask);
}

uint32_t hal_clock_milliseconds(void)
{
    uint32_t primask = irq_save();
    uint32_t milliseconds = tick_clock_milliseconds(&clock, read_counter());
    irq_restore(primask);
    return milliseconds;
}

uint32_t hal_clock_microseconds(void)
{
    uint32_t primask = irq_save();
    uint32_t microseconds = tick_clock_microseconds(&clock, read_counter());
    irq_restore(primask);
    return microseconds;
}

uint32_t loop_bench_now(void)
{
    return hal_clock_microseconds();
}

uint32_t loop_bench_since(uint32_t start)
{
    return (hal_clock_microseconds() - start) * hal_system_clock_mhz();
}

void board_delay_ms(uint32_t milliseconds)
{
    uint32_t start = hal_clock_milliseconds();
    while (hal_clock_milliseconds() - start < milliseconds) {
    }
}

void board_delay_us(uint32_t microseconds)
{
    uint32_t start = hal_clock_microseconds();
    while (hal_clock_microseconds() - start < microseconds) {
    }
}
