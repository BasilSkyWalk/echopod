#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "device/battery_gauge.h"
#include "device/wheel_decoder.h"
#include "dsp/equalizer.h"
#include "hal/system.h"

void board_clock_start(void);
void board_clock_record_boot(void);
uint32_t board_boot_ticks_per_microsecond(void);
void board_clock_set_rate(uint32_t ticks_per_microsecond);
uint32_t board_pclk_hz(void);
void board_delay_ms(uint32_t milliseconds);
bool board_jack_poll(void);
void board_delay_us(uint32_t microseconds);
void board_display_start(void);
void board_display_after_clock_change(void);
void board_display_service(void);
void board_backlight_off(void);
void board_backlight_full(void);
bool board_display_lit(void);
bool board_display_awake(void);
void board_display_wake_now(void);
uint8_t board_sleep_percent(void);
uint8_t board_dark_sleep_percent(void);
bool board_saving(uint32_t saving);
void board_display_clear(void);
void board_input_start(void);
void board_glyphs_start(void);
bool board_resident_load(void);
bool board_glyphs_entry(uint32_t entry, uint32_t *offset, uint32_t *size);
void board_input_sample(uint32_t now_ms);
#ifdef ECHO_BOARD_NEO
void board_input_sample_wheel(void);
WheelDecoder board_input_wheel(void);
#endif
bool board_input_pending(void);
BatteryGauge board_battery_gauge(void);
void board_battery_restart(void);
void board_systick_handler(const uint32_t *frame);
void device_systick_entry(void);
void board_stall_beat(void);
void board_stall_pause(bool paused);
void board_stall_report(const uint32_t *frame);
void board_panic_show(const char *title, const uint32_t *frame, uint32_t status);
void board_watchdog_start(void);
void board_watchdog_kick(void);
void board_watchdog_after_clock_change(void);
uint16_t board_battery_boot_reading(void);
const char *board_audio_current_path(void);
const char *board_audio_last_path(void);
typedef enum Core1Program {
    CORE1_PROGRAM_FLAC,
    CORE1_PROGRAM_MP3,
    CORE1_PROGRAM_AAC,
    CORE1_PROGRAM_OPUS,
    CORE1_PROGRAM_VORBIS
} Core1Program;

bool board_core1_needs_restart(Core1Program program, uint32_t rate);
bool board_core1_start_stream(Core1Program program, uint32_t rate);
void board_core1_set_equalizer(const EqualizerCurve *curve);
void board_core1_stop(void);
bool board_core1_streaming(void);
uint8_t board_core1_load_percent(void);
void board_core1_follow_savings(void);
void board_audio_before_clock_change(void);
void board_audio_after_clock_change(void);
void board_audio_shut_down(void);
uint8_t board_audio_volume_level(void);
uint32_t board_audio_underruns(void);
uint8_t board_audio_stream_attenuation(void);
bool board_audio_stream_open(uint32_t rate, void (*service)(void));
uint32_t *board_audio_stream_ring(uint32_t *frames);
bool board_audio_stream_play(void);
void board_audio_stream_pause(void);
uint32_t board_audio_stream_consumed(void);
void board_audio_stream_close(void);
void board_wait_for_key(void);
void board_main(void);
bool board_usb_listening(void);
void board_power_hold(void);
void board_power_cut(void);
bool board_power_key_down(void);
void board_panic_poll_power(uint32_t now_ms);
void board_bluetooth_off(void);
void board_bluetooth_tick(void);
bool board_bluetooth_routed(void);
bool board_bluetooth_settling(void);
bool board_bluetooth_pin(bool mute_pin, bool level);
void board_start_record_boot(void);
void board_start_record_tick(uint32_t uptime_ms);
void board_start_record_power_off(void);
void board_start_record_step(HalStartStep step);
void board_start_record_step_done(void);
void board_start_record_battery(uint32_t millivolts);
void board_start_record_update(HalUpdateRecord update);
void board_stack_paint(void);
uint32_t board_stack_used(void);

typedef struct BoardRunSnapshot {
    uint32_t uptime_ms;
    uint32_t step;
    bool step_finished;
    uint32_t millivolts;
} BoardRunSnapshot;

BoardRunSnapshot board_start_record_snapshot(void);
void device_fault_handler(const uint32_t *frame);
void device_fault_entry(void);
