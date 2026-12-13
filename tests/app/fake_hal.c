#include "fake_hal.h"

#include "hal/system.h"

#include "app/startup.h"
#include "hal/audio.h"
#include "hal/bluetooth.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/input.h"
#include "hal/language.h"
#include "hal/power.h"
#include "hal/storage.h"
#include "hal/time.h"
#include "library/library_scan.h"
#include "np_faces/now_playing_face.h"
#include "themes/builtin_themes.h"
#include <stdlib.h>
#include <string.h>

extern const NowPlayingFaces NOW_PLAYING_FACES;

enum {
    TRANSITION_CAPACITY = 16,
    FAKE_THEME_MEMORY_WORDS = HAL_THEME_MEMORY_BYTES / sizeof(uint32_t),
    FILE_CAPACITY = 16,
    DIR_CAPACITY = 48,
    WRITTEN_CAPACITY = 1100,
    PATH_CAPACITY = 260
};

static void copy_path(char *target, const char *source);

typedef struct FakeDirEntry {
    char path[PATH_CAPACITY];
    char name[PATH_CAPACITY];
    bool directory;
    bool hidden;
} FakeDirEntry;

typedef struct FakeAudio {
    HalAudioStatus status;
    char playing_path[PATH_CAPACITY];
    uint32_t play_start_ms;
    int play_count;
    char queued_path[PATH_CAPACITY];
    bool has_queued;
    bool next_taken;
    uint32_t queued_token;
    int seek_count;
    uint32_t last_seek_ms;
    uint8_t volume;
    HalAudioGain gain;
    uint8_t filter;
    uint8_t balance;
    HalAudioOutput output;
    EqualizerCurve equalizer;
    int equalizer_changes;
    int refused_plays;
    HalAudioJack jack;
    HalAudioRefusal refusal;
} FakeAudio;

typedef struct WrittenFile {
    char path[PATH_CAPACITY];
    uint8_t bytes[WRITTEN_CAPACITY];
} WrittenFile;

typedef struct FakeFile {
    char path[PATH_CAPACITY];
    const uint8_t *bytes;
    uint32_t size;
    uint32_t stored;
} FakeFile;

enum {
    STORE_SLOTS = 4,
    STORE_CAPACITY = 512 * 1024
};

static uint8_t stores[STORE_SLOTS][STORE_CAPACITY];
static uint8_t *large_store;
static uint32_t large_size;

typedef struct FakeHal {
    const char *version;
    uint32_t build_day;
    uint16_t panel[HAL_DISPLAY_LONG_SIDE][HAL_DISPLAY_LONG_SIDE];
    HalDisplayRotation rotation;
    long pixels_written;
    int present_count;
    bool display_on;
    uint8_t brightness;
    HalBattery battery;
    int power_off_count;
    uint32_t now_ms;
    uint32_t now_us;
    uint32_t microseconds_per_read;
    HalKeyTransition transitions[TRANSITION_CAPACITY];
    int transition_count;
    int next_transition;
    FakeFile files[FILE_CAPACITY];
    int file_count;
    FakeAudio audio;
    WrittenFile written[FILE_CAPACITY];
    int write_count;
    uint32_t clock_mhz;
    int stall_test_count;
    int watchdog_test_count;
    bool scratch_refused;
    int listing_borrows;
    int keep_alive_count;
    bool restart_pending;
    HalReserveResult reserve_result;
    const char *reserved_paths[FILE_CAPACITY];
    uint32_t reserved_sizes[FILE_CAPACITY];
    int reserve_count;
    int grow_count;
    uint32_t grow_limit;
    int scratch_borrows;
    bool empty_card;
    char watched_dir[PATH_CAPACITY];
    int watched_opens;
    int dir_opens;
    int dir_nexts;
    int presents_at_dir_open;
    bool lit_at_dir_open;
    FakeDirEntry dir_entries[DIR_CAPACITY];
    int dir_count;
    char dir_path[PATH_CAPACITY];
    int dir_index;
    int library_writes;
    int covers_writes;
    const char *store_used[STORE_SLOTS];
    int scratch_outstanding;
    int presents_at_power_on;
    bool refuse_clock_switch;
    int test_tone_count;
    int loop_bench_count;
    int core1_test_count;
    int core1_accel_count;
    bool dma_tone_running;
    uint32_t dma_tone_rate;
    int audio_service_count;
    HalBluetoothStatus bluetooth;
    bool bluetooth_powered;
    int bluetooth_scan_count;
    int bluetooth_stop_count;
    int bluetooth_service_count;
    int bluetooth_connect_count;
    HalBluetoothDevice bluetooth_connected_to;
    int bluetooth_disconnect_count;
    HalUsbMode usb_mode;
    bool usb_prompt;
    bool card_missing;
    uint8_t dac_volume;
    HalTime time;
    int time_reads;
    int time_writes;
    int open_files;
    int opens[FILE_CAPACITY];
    int open_file_limit;
    bool np_faces_missing;
    bool builtin_themes_missing;
    bool scene_memory_missing;
    bool startup_missing;
    int startup_loads;
    int startup_releases;
} FakeHal;

static FakeHal fake;
static uint32_t theme_memory[FAKE_THEME_MEMORY_WORDS];
static uint32_t asset_memory[HAL_THEME_ASSET_BYTES / sizeof(uint32_t)];
static uint32_t asset_wipes;
static uint32_t scene_wipes;

void fake_hal_reset(void)
{
    fake = (FakeHal){0};
    memset(theme_memory, 0, sizeof theme_memory);
    fake.audio.jack = HAL_AUDIO_JACK_SINGLE_ENDED;
    fake.audio.status.idle = true;
    hal_system_set_power_savings(HAL_SAVINGS_DEFAULT);
}

void fake_hal_set_version(const char *version)
{
    fake.version = version;
}

void fake_hal_set_build_day(uint32_t day)
{
    fake.build_day = day;
}

void fake_hal_set_time(HalTime time)
{
    fake.time = time;
}

int fake_hal_time_read_count(void)
{
    return fake.time_reads;
}

bool hal_time_read(HalTime *time)
{
    fake.time_reads++;
    *time = fake.time;
    return fake.time.present;
}

bool hal_time_write(const HalTime *time)
{
    fake.time_writes++;
    if (!fake.time.present) {
        return false;
    }
    fake.time = *time;
    fake.time.present = true;
    fake.time.valid = true;
    fake.time.low_voltage = false;
    fake.time.stopped = false;
    return true;
}

int fake_hal_time_write_count(void)
{
    return fake.time_writes;
}

HalTime fake_hal_time(void)
{
    return fake.time;
}

const char *hal_system_version(void)
{
    return fake.version != NULL ? fake.version : "test";
}

uint32_t hal_system_build_day(void)
{
    return fake.build_day;
}

void fake_hal_refuse_clock_switch(void)
{
    fake.refuse_clock_switch = true;
}

static uint32_t savings = HAL_SAVINGS_DEFAULT;

void hal_system_set_power_savings(uint32_t wanted)
{
    savings = wanted;
}

uint32_t hal_system_power_savings(void)
{
    return savings;
}

HalPowerInfo hal_system_power_info(void)
{
    return (HalPowerInfo){.clock_mhz = hal_system_clock_mhz()};
}

uint32_t hal_system_clock_mhz(void)
{
    return fake.clock_mhz != 0 ? fake.clock_mhz : 24;
}

bool hal_system_set_clock_mhz(uint32_t mhz)
{
    if (fake.refuse_clock_switch) {
        return false;
    }
    fake.clock_mhz = mhz;
    return true;
}

void fake_hal_add_file(const char *path, const uint8_t *bytes, uint32_t size)
{
    FakeFile *file = &fake.files[fake.file_count++];
    copy_path(file->path, path);
    file->bytes = bytes;
    file->size = size;
    file->stored = size;
}

void fake_hal_set_milliseconds(uint32_t now_ms)
{
    fake.now_ms = now_ms;
}

void fake_hal_set_microseconds_per_read(uint32_t step_us)
{
    fake.microseconds_per_read = step_us;
}

void fake_hal_queue_transition(Key key, bool pressed, uint32_t time_ms)
{
    if (fake.transition_count == TRANSITION_CAPACITY) {
        return;
    }
    fake.transitions[fake.transition_count++] =
        (HalKeyTransition){.key = key, .pressed = pressed, .time_ms = time_ms};
}

uint16_t fake_hal_pixel(int x, int y)
{
    return fake.panel[y][x];
}

long fake_hal_pixels_written(void)
{
    return fake.pixels_written;
}

int fake_hal_present_count(void)
{
    return fake.present_count;
}

uint32_t hal_display_panel_id(void)
{
    return 0;
}

void hal_display_set_rotation(HalDisplayRotation rotation)
{
    fake.rotation = rotation;
}

HalDisplayRotation fake_hal_display_rotation(void)
{
    return fake.rotation;
}

void hal_display_write(int x, int y, int width, int height, const uint16_t *pixels)
{
    for (int row = 0; row < height; row++) {
        for (int column = 0; column < width; column++) {
            fake.panel[y + row][x + column] = pixels[row * width + column];
        }
    }
    fake.pixels_written += (long)width * height;
}

void hal_display_present(void)
{
    fake.present_count++;
}

void hal_display_set_power(bool on)
{
    if (on && !fake.display_on) {
        fake.presents_at_power_on = fake.present_count;
    }
    fake.display_on = on;
}

int fake_hal_presents_at_power_on(void)
{
    return fake.presents_at_power_on;
}

void hal_display_set_brightness(uint8_t level)
{
    fake.brightness = level;
}

bool fake_hal_display_on(void)
{
    return fake.display_on;
}

uint8_t fake_hal_display_brightness(void)
{
    return fake.brightness;
}

void fake_hal_set_battery(HalBattery battery)
{
    fake.battery = battery;
}

HalBattery hal_power_battery(void)
{
    return fake.battery;
}

void hal_power_off(void)
{
    fake.power_off_count++;
}

int fake_hal_power_off_count(void)
{
    return fake.power_off_count;
}

bool hal_input_next_transition(HalKeyTransition *transition)
{
    if (fake.next_transition == fake.transition_count) {
        fake.next_transition = 0;
        fake.transition_count = 0;
        return false;
    }
    *transition = fake.transitions[fake.next_transition++];
    return true;
}

#ifdef ECHO_NEO
HalInputProbe hal_input_probe(void)
{
    return (HalInputProbe){0};
}
#endif

void hal_input_drop_presses(void)
{
    int kept = 0;
    for (int index = fake.next_transition; index < fake.transition_count; index++) {
        if (!fake.transitions[index].pressed) {
            fake.transitions[kept++] = fake.transitions[index];
        }
    }
    fake.next_transition = 0;
    fake.transition_count = kept;
}

uint32_t hal_clock_milliseconds(void)
{
    return fake.now_ms;
}

uint32_t fake_hal_microseconds(void)
{
    return fake.now_us;
}

uint32_t hal_clock_microseconds(void)
{
    fake.now_us += fake.microseconds_per_read;
    return fake.now_us;
}

bool hal_file_open(HalFile *file, const char *path)
{
    *file = (HalFile){.handle = -1, .size = 0};
    if (fake.open_file_limit > 0 && fake.open_files >= fake.open_file_limit) {
        return false;
    }
    for (int index = 0; index < fake.file_count; index++) {
        if (strcmp(fake.files[index].path, path) == 0) {
            *file = (HalFile){.handle = index, .size = fake.files[index].size};
            fake.open_files++;
            fake.opens[index]++;
            return true;
        }
    }
    return false;
}

void fake_hal_set_open_file_limit(int limit)
{
    fake.open_file_limit = limit;
}

int fake_hal_open_files(void)
{
    return fake.open_files;
}

bool hal_file_read(HalFile file, uint32_t offset, void *buffer, uint32_t length)
{
    if (file.handle < 0 || file.handle >= fake.file_count) {
        return false;
    }
    const FakeFile *source = &fake.files[file.handle];
    if (offset > source->size || length > source->size - offset) {
        return false;
    }
    uint32_t stored = source->bytes == NULL ? 0 : source->stored;
    for (uint32_t index = 0; index < length; index++) {
        uint32_t position = offset + index;
        ((uint8_t *)buffer)[index] = position < stored ? source->bytes[position] : 0;
    }
    return true;
}

void hal_file_close(HalFile *file)
{
    if (file->handle >= 0 && file->handle < FILE_CAPACITY && fake.opens[file->handle] > 0) {
        fake.opens[file->handle]--;
        fake.open_files--;
    }
    file->handle = -1;
}

static void copy_path(char *target, const char *source)
{
    strncpy(target, source, PATH_CAPACITY - 1);
    target[PATH_CAPACITY - 1] = '\0';
}

const char *fake_hal_audio_playing_path(void)
{
    return fake.audio.playing_path;
}

uint32_t fake_hal_audio_play_start(void)
{
    return fake.audio.play_start_ms;
}

int fake_hal_audio_play_count(void)
{
    return fake.audio.play_count;
}

const char *fake_hal_audio_queued_path(void)
{
    return fake.audio.has_queued ? fake.audio.queued_path : NULL;
}

void fake_hal_audio_take_next(void)
{
    fake.audio.next_taken = fake.audio.has_queued;
}

void fake_hal_audio_finish_track(void)
{
    fake.audio.next_taken = false;
    if (!fake.audio.has_queued) {
        fake.audio.status.state = HAL_AUDIO_STOPPED;
        return;
    }
    fake.audio.status.token = fake.audio.queued_token;
    fake.audio.status.position_ms = 0;
    copy_path(fake.audio.playing_path, fake.audio.queued_path);
    fake.audio.has_queued = false;
}

void fake_hal_audio_refuse_plays(int count)
{
    fake.audio.refused_plays = count;
}

void fake_hal_audio_fail_track(void)
{
    fake.audio.status.state = HAL_AUDIO_STOPPED;
    fake.audio.status.failed = true;
}

void fake_hal_audio_set_position(uint32_t position_ms)
{
    fake.audio.status.position_ms = position_ms;
}

void fake_hal_audio_set_format(HalAudioFormat format)
{
    fake.audio.status.format = format;
}

void fake_hal_audio_set_idle(bool idle)
{
    fake.audio.status.idle = idle;
}

void fake_hal_audio_set_token(uint32_t token)
{
    fake.audio.status.token = token;
}

int fake_hal_audio_seek_count(void)
{
    return fake.audio.seek_count;
}

uint32_t fake_hal_audio_last_seek(void)
{
    return fake.audio.last_seek_ms;
}

uint8_t fake_hal_audio_volume(void)
{
    return fake.audio.volume;
}

int fake_hal_audio_state(void)
{
    return (int)fake.audio.status.state;
}

int fake_hal_write_count(void)
{
    return fake.write_count;
}

bool hal_audio_play(const char *path, uint32_t start_ms, uint32_t token)
{
    fake.audio.play_count++;
    fake.audio.next_taken = false;
    if (fake.audio.refused_plays > 0) {
        fake.audio.refused_plays--;
        fake.audio.status = (HalAudioStatus){
            .state = HAL_AUDIO_STOPPED, .token = token, .failed = true, .idle = false};
        return false;
    }
    copy_path(fake.audio.playing_path, path);
    fake.audio.play_start_ms = start_ms;
    fake.audio.status = (HalAudioStatus){.state = HAL_AUDIO_PLAYING,
                                         .token = token,
                                         .position_ms = start_ms,
                                         .failed = false,
                                         .idle = false};
    return true;
}

bool hal_audio_queue_next(const char *path, uint32_t token)
{
    if (fake.audio.next_taken) {
        return false;
    }
    fake.audio.has_queued = path != NULL;
    if (path != NULL) {
        copy_path(fake.audio.queued_path, path);
        fake.audio.queued_token = token;
    }
    return true;
}

void hal_audio_pause(void)
{
    fake.audio.status.state = HAL_AUDIO_PAUSED;
}

void hal_audio_resume(void)
{
    fake.audio.status.state = HAL_AUDIO_PLAYING;
}

void hal_audio_seek(uint32_t position_ms)
{
    fake.audio.seek_count++;
    fake.audio.last_seek_ms = position_ms;
    fake.audio.status.position_ms = position_ms;
}

void hal_audio_set_volume(uint8_t level)
{
    fake.audio.volume = level;
}

void hal_audio_set_gain(HalAudioGain gain)
{
    fake.audio.gain = gain;
}

void hal_audio_set_filter(uint8_t filter)
{
    fake.audio.filter = filter;
}

void hal_audio_set_balance(uint8_t balance)
{
    fake.audio.balance = balance;
}

int fake_hal_audio_filter(void)
{
    return fake.audio.filter;
}

int fake_hal_audio_balance(void)
{
    return fake.audio.balance;
}

void hal_audio_set_output(HalAudioOutput output)
{
    fake.audio.output = output;
}

void hal_audio_set_equalizer(const EqualizerCurve *curve)
{
    fake.audio.equalizer = *curve;
    fake.audio.equalizer_changes++;
}

EqualizerCurve fake_hal_equalizer(void)
{
    return fake.audio.equalizer;
}

int fake_hal_equalizer_changes(void)
{
    return fake.audio.equalizer_changes;
}

int fake_hal_audio_gain(void)
{
    return (int)fake.audio.gain;
}

int fake_hal_audio_output(void)
{
    return (int)fake.audio.output;
}

static HalReplayGain replay_mode;
static int replay_track;
static int replay_album;
static bool replay_album_known;

void hal_audio_set_replay_gain_mode(HalReplayGain mode)
{
    replay_mode = mode;
}

void hal_audio_set_replay_gain(int8_t track_half_db, int8_t album_half_db, bool album_known)
{
    replay_track = track_half_db;
    replay_album = album_half_db;
    replay_album_known = album_known;
}

FakeReplayGain fake_hal_audio_replay_gain(void)
{
    return (FakeReplayGain){replay_mode, replay_track, replay_album, replay_album_known};
}

static HalAudioBluetoothLevel bluetooth_level;

void hal_audio_set_bluetooth_level(HalAudioBluetoothLevel level)
{
    bluetooth_level = level;
}

int fake_hal_audio_bluetooth_level(void)
{
    return (int)bluetooth_level;
}

static bool slow_clock_allowed;

void hal_audio_allow_slow_clock(bool allowed)
{
    slow_clock_allowed = allowed;
}

bool fake_hal_slow_clock_allowed(void)
{
    return slow_clock_allowed;
}

int fake_hal_test_tone_count(void)
{
    return fake.test_tone_count;
}

HalToneResult hal_audio_test_tone(void)
{
    fake.test_tone_count++;
    return HAL_TONE_PLAYED;
}

int fake_hal_audio_service_count(void)
{
    return fake.audio_service_count;
}

void hal_audio_service(void)
{
    fake.audio_service_count++;
}

HalAudioStats hal_audio_stats(void)
{
    return (HalAudioStats){0};
}

HalToneDetail hal_audio_tone_detail(void)
{
    return (HalToneDetail){.stage = 0, .pending = 0};
}

HalBootClocks hal_system_boot_clocks(void)
{
    return (HalBootClocks){0};
}

void hal_system_set_usb_mode(HalUsbMode mode)
{
    fake.usb_mode = mode;
}

int fake_hal_usb_mode(void)
{
    return (int)fake.usb_mode;
}

void hal_system_set_usb_prompt(bool ask)
{
    fake.usb_prompt = ask;
}

bool hal_storage_card_ready(void)
{
    return !fake.card_missing;
}

uint64_t hal_storage_capacity_bytes(void)
{
    return fake.card_missing ? 0 : UINT64_C(64000000000);
}

void fake_hal_set_card_missing(bool missing)
{
    fake.card_missing = missing;
}

bool fake_hal_usb_prompt(void)
{
    return fake.usb_prompt;
}

void hal_system_set_dac_volume(uint8_t level)
{
    fake.dac_volume = level;
}

int fake_hal_dac_volume(void)
{
    return fake.dac_volume;
}

HalUsbLast hal_system_usb_last(void)
{
    return (HalUsbLast){.end = HAL_USB_END_NONE};
}

HalUsbCore hal_system_usb_core(void)
{
    return (HalUsbCore){.captured = false};
}

uint32_t fake_hal_dma_tone_rate(void)
{
    return fake.dma_tone_rate;
}

HalToneResult hal_audio_dma_tone_start(uint32_t sample_rate)
{
    fake.dma_tone_rate = sample_rate;
    fake.dma_tone_running = true;
    return HAL_TONE_PLAYED;
}

void hal_audio_dma_tone_stop(void)
{
    fake.dma_tone_running = false;
}

HalDmaToneStatus hal_audio_dma_tone_status(void)
{
    return (HalDmaToneStatus){.running = fake.dma_tone_running, .position = 0};
}

HalAudioRefusal hal_audio_refusal(void)
{
    return fake.audio.refusal;
}

void fake_hal_audio_set_refusal(HalAudioRefusal refusal)
{
    fake.audio.refusal = refusal;
}

HalAudioJack hal_audio_jack(void)
{
    return fake.audio.jack;
}

void fake_hal_audio_set_jack(HalAudioJack jack)
{
    fake.audio.jack = jack;
}

HalJackPins hal_audio_jack_pins(void)
{
    return (HalJackPins){.single_ended = {.high = false}, .balanced = {.high = true}};
}

HalAudioStatus hal_audio_status(void)
{
    return fake.audio.status;
}

static WrittenFile *written_slot(const char *path)
{
    for (int index = 0; index < FILE_CAPACITY; index++) {
        if (strcmp(fake.written[index].path, path) == 0 || fake.written[index].path[0] == '\0') {
            return &fake.written[index];
        }
    }
    return NULL;
}

static void register_written(const char *path, uint32_t length)
{
    WrittenFile *slot = written_slot(path);
    for (int index = 0; index < fake.file_count; index++) {
        if (strcmp(fake.files[index].path, path) == 0) {
            fake.files[index].size = length;
            fake.files[index].bytes =
                fake.files[index].bytes == NULL ? slot->bytes : fake.files[index].bytes;
            fake.files[index].stored =
                fake.files[index].bytes == slot->bytes ? length : fake.files[index].stored;
            return;
        }
    }
    fake_hal_add_file(slot->path, slot->bytes, length);
}

bool hal_file_write(const char *path, const void *bytes, uint32_t length)
{
    WrittenFile *slot = written_slot(path);
    if (fake.card_missing || slot == NULL || length > WRITTEN_CAPACITY) {
        return false;
    }
    copy_path(slot->path, path);
    memcpy(slot->bytes, bytes, length);
    register_written(path, length);
    fake.write_count++;
    return true;
}

const uint8_t *fake_hal_file_bytes(const char *path, uint32_t *size)
{
    for (int index = 0; index < fake.file_count; index++) {
        if (strcmp(fake.files[index].path, path) == 0) {
            *size = fake.files[index].size;
            return fake.files[index].bytes;
        }
    }
    *size = 0;
    return NULL;
}

int fake_hal_loop_bench_count(void)
{
    return fake.loop_bench_count;
}

void hal_system_stall_test(void)
{
    fake.stall_test_count++;
}

int fake_hal_stall_test_count(void)
{
    return fake.stall_test_count;
}

void hal_system_watchdog_test(void)
{
    fake.watchdog_test_count++;
}

int fake_hal_watchdog_test_count(void)
{
    return fake.watchdog_test_count;
}

void hal_system_keep_alive(void)
{
    fake.keep_alive_count++;
}

int fake_hal_keep_alive_count(void)
{
    return fake.keep_alive_count;
}

HalLoopCycles hal_system_loop_cycles(void)
{
    fake.loop_bench_count++;
    return (HalLoopCycles){.register_centi = 300, .memory_centi = 700};
}

int fake_hal_core1_test_count(void)
{
    return fake.core1_test_count;
}

HalCore1Test hal_system_core1_test(void)
{
    fake.core1_test_count++;
    return (HalCore1Test){.status = HAL_CORE1_RAN, .mhz = 100};
}

int fake_hal_core1_accel_count(void)
{
    return fake.core1_accel_count;
}

HalCore1Accel hal_system_core1_accel_test(void)
{
    fake.core1_accel_count++;
    return (HalCore1Accel){.status = HAL_CORE1_UNAVAILABLE};
}

HalPowerHold hal_power_boot_hold(void)
{
    return (HalPowerHold){.function = 0, .output = true, .high = true};
}

static bool usb_start;
static bool start_hold_required;

void hal_power_confirm_start(bool hold_required)
{
    start_hold_required = hold_required;
}

bool fake_hal_start_hold_required(void)
{
    return start_hold_required;
}

void fake_hal_set_usb_start(bool started)
{
    usb_start = started;
}

bool hal_power_take_usb_start(void)
{
    bool started = usb_start;
    usb_start = false;
    return started;
}

HalStartInfo hal_system_start_info(void)
{
    return (HalStartInfo){.warm = false, .starts = 1};
}

HalStackUsage hal_system_stack_usage(void)
{
    return (HalStackUsage){.used = 0, .capacity = 0};
}

HalBluetoothStatus *fake_hal_bluetooth(void)
{
    return &fake.bluetooth;
}

bool fake_hal_bluetooth_powered(void)
{
    return fake.bluetooth_powered;
}

int fake_hal_bluetooth_scan_count(void)
{
    return fake.bluetooth_scan_count;
}

int fake_hal_bluetooth_service_count(void)
{
    return fake.bluetooth_service_count;
}

void hal_bluetooth_set_power(bool on)
{
    HalBluetoothStatus kept = fake.bluetooth;
    fake.bluetooth_powered = on;
    fake.bluetooth = (HalBluetoothStatus){.state = on ? HAL_BLUETOOTH_STARTING : HAL_BLUETOOTH_OFF,
                                          .device_count = kept.device_count,
                                          .link = kept.link};
    memcpy(fake.bluetooth.devices, kept.devices, sizeof kept.devices);
}

void hal_bluetooth_stop_scan(void)
{
    fake.bluetooth_stop_count++;
    if (fake.bluetooth.state == HAL_BLUETOOTH_SCANNING) {
        fake.bluetooth.state = HAL_BLUETOOTH_READY;
    }
}

int fake_hal_bluetooth_stop_count(void)
{
    return fake.bluetooth_stop_count;
}

void hal_bluetooth_scan(void)
{
    fake.bluetooth_scan_count++;
    if (fake.bluetooth.state == HAL_BLUETOOTH_READY) {
        fake.bluetooth.state = HAL_BLUETOOTH_SCANNING;
    }
}

int fake_hal_bluetooth_connect_count(void)
{
    return fake.bluetooth_connect_count;
}

const HalBluetoothDevice *fake_hal_bluetooth_connect_target(void)
{
    return &fake.bluetooth_connected_to;
}

int fake_hal_bluetooth_disconnect_count(void)
{
    return fake.bluetooth_disconnect_count;
}

void hal_bluetooth_connect(const HalBluetoothDevice *device)
{
    fake.bluetooth_connect_count++;
    fake.bluetooth_connected_to = *device;
}

void hal_bluetooth_disconnect(void)
{
    fake.bluetooth_disconnect_count++;
}

void hal_bluetooth_set_stream(bool on)
{
    fake.bluetooth.streaming = on;
}

void hal_bluetooth_service(void)
{
    fake.bluetooth_service_count++;
}

const HalBluetoothStatus *hal_bluetooth_status(void)
{
    return &fake.bluetooth;
}

bool hal_dir_open(HalDir *dir, const char *path)
{
    fake.dir_opens++;
    fake.watched_opens += strcmp(fake.watched_dir, path) == 0;
    fake.presents_at_dir_open = fake.present_count;
    fake.lit_at_dir_open = fake.display_on;
    copy_path(fake.dir_path, path);
    fake.dir_index = 0;
    if (fake.empty_card) {
        dir->handle = 0;
        return true;
    }
    for (int index = 0; index < fake.dir_count; index++) {
        if (strcmp(fake.dir_entries[index].path, path) == 0) {
            dir->handle = 0;
            return true;
        }
    }
    dir->handle = -1;
    return false;
}

void fake_hal_add_directory_entry(const char *path, const char *name, bool directory, bool hidden)
{
    if (fake.dir_count == DIR_CAPACITY) {
        return;
    }
    FakeDirEntry *entry = &fake.dir_entries[fake.dir_count++];
    copy_path(entry->path, path);
    copy_path(entry->name, name);
    entry->directory = directory;
    entry->hidden = hidden;
}

void fake_hal_watch_dir(const char *path)
{
    copy_path(fake.watched_dir, path);
    fake.watched_opens = 0;
}

int fake_hal_watched_dir_opens(void)
{
    return fake.watched_opens;
}

void fake_hal_set_empty_card(bool empty)
{
    fake.empty_card = empty;
}

int fake_hal_dir_open_count(void)
{
    return fake.dir_opens;
}

int fake_hal_dir_next_count(void)
{
    return fake.dir_nexts;
}

int fake_hal_presents_at_last_dir_open(void)
{
    return fake.presents_at_dir_open;
}

bool fake_hal_lit_at_last_dir_open(void)
{
    return fake.lit_at_dir_open;
}

int fake_hal_covers_writes(void)
{
    return fake.covers_writes;
}

int fake_hal_library_writes(void)
{
    return fake.library_writes;
}

bool hal_dir_next(HalDir *dir, HalDirEntry *entry)
{
    if (dir->handle < 0 || fake.empty_card) {
        return false;
    }
    while (fake.dir_index < fake.dir_count) {
        FakeDirEntry *source = &fake.dir_entries[fake.dir_index++];
        if (strcmp(source->path, fake.dir_path) != 0) {
            continue;
        }
        *entry = (HalDirEntry){0};
        copy_path(entry->name, source->name);
        entry->directory = source->directory;
        entry->hidden = source->hidden;
        fake.dir_nexts++;
        return true;
    }
    return false;
}

void hal_dir_close(HalDir *dir)
{
    dir->handle = -1;
}

void *hal_system_borrow_scratch(uint32_t *size)
{
    static uint8_t scratch[384 * 1024];
    fake.scratch_borrows++;
    if (fake.scratch_refused) {
        *size = 0;
        return NULL;
    }
    fake.scratch_outstanding++;
    *size = sizeof scratch;
    return scratch;
}

void hal_system_return_scratch(void)
{
    if (!fake.scratch_refused) {
        fake.scratch_outstanding--;
    }
}

void *hal_system_theme_memory(uint32_t *size)
{
    *size = sizeof theme_memory;
    return theme_memory;
}

void fake_hal_set_builtin_themes(bool present)
{
    fake.builtin_themes_missing = !present;
}

uint32_t hal_system_builtin_theme_size(uint32_t theme)
{
    bool held = !fake.builtin_themes_missing && theme < BUILTIN_THEME_COUNT;
    return held ? BUILTIN_THEMES[theme].size : 0;
}

bool hal_system_builtin_theme_read(uint32_t theme, uint32_t offset, void *target, uint32_t length)
{
    uint32_t size = hal_system_builtin_theme_size(theme);
    if (offset > size || length > size - offset) {
        return false;
    }
    memcpy(target, BUILTIN_THEMES[theme].bytes + offset, length);
    return true;
}

void *hal_system_theme_assets(uint32_t *size)
{
    *size = sizeof asset_memory;
    return asset_memory;
}

uint32_t hal_system_theme_asset_wipes(void)
{
    return asset_wipes;
}

void *hal_system_scene_memory(uint32_t *size)
{
    static uint32_t memory[HAL_SCENE_MEMORY_BYTES / sizeof(uint32_t)];
    *size = fake.scene_memory_missing ? 0 : sizeof memory;
    return fake.scene_memory_missing ? NULL : memory;
}

uint32_t hal_system_scene_wipes(void)
{
    return scene_wipes;
}

void fake_hal_wipe_scene_memory(void)
{
    uint32_t size = 0;
    uint8_t *memory = hal_system_scene_memory(&size);
    memset(memory, 0, size);
    scene_wipes++;
}

void fake_hal_set_scene_memory(bool present)
{
    fake.scene_memory_missing = !present;
}

void fake_hal_wipe_theme_assets(void)
{
    memset(asset_memory, 0, sizeof asset_memory);
    asset_wipes++;
}

void *hal_system_borrow_listing(uint32_t *size)
{
    static uint8_t listing[96 * 1024];
    fake.listing_borrows++;
    *size = sizeof listing;
    return listing;
}

int fake_hal_listing_borrow_count(void)
{
    return fake.listing_borrows;
}

void fake_hal_refuse_scratch(bool refused)
{
    fake.scratch_refused = refused;
}

int fake_hal_scratch_borrow_count(void)
{
    return fake.scratch_borrows;
}

int fake_hal_scratch_outstanding(void)
{
    return fake.scratch_outstanding;
}

static FakeFile *fake_file(const char *path)
{
    for (int index = 0; index < fake.file_count; index++) {
        if (strcmp(fake.files[index].path, path) == 0) {
            return &fake.files[index];
        }
    }
    return NULL;
}

static uint8_t *large_store_for(FakeFile *file)
{
    if (file->bytes != NULL && file->bytes == large_store) {
        return large_store;
    }
    if (file->size > large_size) {
        free(large_store);
        large_store = malloc(file->size);
        large_size = file->size;
    }
    if (large_store == NULL) {
        large_size = 0;
        return NULL;
    }
    memset(large_store, 0, file->size);
    file->bytes = large_store;
    file->stored = file->size;
    return large_store;
}

static uint8_t *store_for(FakeFile *file)
{
    for (int slot = 0; slot < STORE_SLOTS; slot++) {
        if (file->bytes == stores[slot]) {
            return stores[slot];
        }
    }
    if (file->size > STORE_CAPACITY && strcmp(file->path, "/.echo/build.tmp") == 0) {
        return large_store_for(file);
    }
    for (int slot = 0; slot < STORE_SLOTS; slot++) {
        if (fake.store_used[slot] == NULL) {
            fake.store_used[slot] = file->path;
            uint32_t kept = file->bytes == NULL ? 0 : file->stored;
            kept = kept < STORE_CAPACITY ? kept : STORE_CAPACITY;
            memset(stores[slot], 0, STORE_CAPACITY);
            if (kept > 0) {
                memcpy(stores[slot], file->bytes, kept);
            }
            file->bytes = stores[slot];
            file->stored = STORE_CAPACITY < file->size ? STORE_CAPACITY : file->size;
            return stores[slot];
        }
    }
    return NULL;
}

bool hal_file_write_at(const char *path, uint32_t offset, const void *bytes, uint32_t length)
{
    FakeFile *file = fake_file(path);
    if (file == NULL || offset > file->size || length > file->size - offset) {
        return false;
    }
    uint8_t *store = store_for(file);
    if (store != NULL && offset + length <= file->stored) {
        memcpy(store + offset, bytes, length);
    }
    fake.library_writes += strcmp(path, "/.echo/library.db") == 0;
    fake.covers_writes += strcmp(path, "/.echo/covers.bin") == 0;
    return true;
}

HalHighRamTest hal_system_high_ram_test(void)
{
    return (HalHighRamTest){.status = HAL_HIGH_RAM_UNAVAILABLE};
}

void fake_hal_set_reserve_result(HalReserveResult result)
{
    fake.reserve_result = result;
}

HalReserveResult hal_file_reserve(const char *path, uint32_t size)
{
    if (fake.reserve_count < FILE_CAPACITY) {
        fake.reserved_paths[fake.reserve_count] = path;
        fake.reserved_sizes[fake.reserve_count] = size;
    }
    fake.reserve_count++;
    if (fake.card_missing) {
        return HAL_RESERVE_FAILED;
    }
    if (fake_file(path) != NULL) {
        return HAL_RESERVE_EXISTS;
    }
    if (fake.reserve_result == HAL_RESERVE_CREATED) {
        fake_hal_add_file(path, NULL, size);
    }
    return fake.reserve_result;
}

HalReserveResult hal_file_grow(const char *path, uint32_t size)
{
    FakeFile *file = fake_file(path);
    fake.grow_count++;
    if (file == NULL) {
        return HAL_RESERVE_FAILED;
    }
    if (file->size >= size) {
        return HAL_RESERVE_EXISTS;
    }
    if (fake.grow_limit != 0 && size > fake.grow_limit) {
        return HAL_RESERVE_NO_SPACE;
    }
    file->size = size;
    for (int slot = 0; slot < STORE_SLOTS; slot++) {
        if (file->bytes == stores[slot]) {
            file->stored = size < STORE_CAPACITY ? size : STORE_CAPACITY;
        }
    }
    return HAL_RESERVE_CREATED;
}

void fake_hal_set_grow_limit(uint32_t limit)
{
    fake.grow_limit = limit;
}

int fake_hal_grow_count(void)
{
    return fake.grow_count;
}

int fake_hal_reserve_count(void)
{
    return fake.reserve_count;
}

uint32_t fake_hal_reserved_size(const char *path)
{
    for (int index = 0; index < fake.reserve_count && index < FILE_CAPACITY; index++) {
        if (strcmp(fake.reserved_paths[index], path) == 0) {
            return fake.reserved_sizes[index];
        }
    }
    return 0;
}

void fake_hal_set_restart_pending(bool pending)
{
    fake.restart_pending = pending;
}

bool hal_system_restart_pending(void)
{
    return fake.restart_pending;
}

static const uint8_t *language_pack;
static uint32_t language_pack_size;
static uint32_t language_requested;

void fake_hal_set_language_pack(const uint8_t *pack, uint32_t size)
{
    language_pack = pack;
    language_pack_size = size;
    language_requested = 0;
}

uint32_t fake_hal_language_requested(void)
{
    return language_requested;
}

bool hal_language_pack(uint32_t language, const uint8_t **pack, uint32_t *size)
{
    language_requested = language;
    if (language_pack == NULL) {
        return false;
    }
    *pack = language_pack;
    *size = language_pack_size;
    return true;
}

const void *hal_system_load_rescan_code(void)
{
    return &LIBRARY_SCAN_ENTRY;
}

void fake_hal_set_np_faces(bool present)
{
    fake.np_faces_missing = !present;
}

const void *hal_system_load_faces(void)
{
    return fake.np_faces_missing ? NULL : &NOW_PLAYING_FACES;
}

void fake_hal_set_startup(bool present)
{
    fake.startup_missing = !present;
}

int fake_hal_startup_loads(void)
{
    return fake.startup_loads;
}

int fake_hal_startup_releases(void)
{
    return fake.startup_releases;
}

const void *hal_system_load_startup(void)
{
    fake.startup_loads++;
    return fake.startup_missing ? NULL : &APP_STARTUP;
}

void hal_system_release_startup(void)
{
    fake.startup_releases++;
}
