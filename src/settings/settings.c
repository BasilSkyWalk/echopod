#include "settings/settings.h"

#include <stddef.h>

#include "core/hash.h"

enum {
    VERSION = 11,
    FIRST_VERSION = 1,
    AUTO_OFF_VERSION = 2,
    USB_MODE_VERSION = 3,
    DAC_VOLUME_VERSION = 4,
    ORIENTATION_VERSION = 5,
    LANGUAGE_VERSION = 6,
    DAC_VERSION = 7,
    OPTIONS_VERSION = 8,
    WIDE_VERSION = 9,
    HOME_MENU_VERSION = 10,
    EXPANDED_VERSION = 11,
    FILTER_SHIFT = 5,
    BALANCE_MASK = 0x1F,
    MAGIC_SIZE = 4,
    VERSION_FIELD = 4,
    BRIGHTNESS_FIELD = 6,
    TIMEOUT_FIELD = 7,
    GAIN_FIELD = 8,
    OUTPUT_FIELD = 9,
    START_FIELD = 10,
    SHUFFLE_FIELD = 11,
    REPEAT_FIELD = 12,
    VOLUME_FIELD = 13,
    AUTO_OFF_FIELD = 14,
    USB_MODE_FIELD = 15,
    DAC_VOLUME_FIELD = 16,
    ORIENTATION_FIELD = 17,
    LANGUAGE_FIELD = 18,
    DAC_FIELD = 19,
    OLD_CHECKSUM_FIELD = 20,
    OPTIONS_FIELD = 20,
    V8_OPTION_COUNT = 8,
    V8_CHECKSUM_FIELD = OPTIONS_FIELD + V8_OPTION_COUNT,
    CHECKSUM_FIELD = SETTINGS_FILE_SIZE - 4,
    DEFAULT_BRIGHTNESS = 7,
    DEFAULT_TIMEOUT_OPTION = 2,
    DEFAULT_VOLUME = 12,
    DEFAULT_AUTO_OFF_OPTION = 2,
    MILLISECONDS_PER_MINUTE = 60000,
    MILLISECONDS_PER_SECOND = 1000,
    EVERY_BYTE_VALUE = 0,
    BITS_PER_BYTE = 8
};

static const uint8_t MAGIC[MAGIC_SIZE] = {'E', 'M', 'S', 'T'};
static const uint16_t TIMEOUT_SECONDS[SCREEN_TIMEOUT_OPTION_COUNT] = {10, 20, 30, 60, 120, 300, 0};
static const uint8_t SLEEP_MINUTES[SLEEP_TIMER_OPTION_COUNT] = {0, 15, 30, 45, 60, 90, 120};
static const uint8_t AUTO_OFF_MINUTES[AUTO_OFF_OPTION_COUNT] = {0, 1, 5, 10};
static const uint8_t ANIMATION_PERCENT[ANIMATION_SPEED_COUNT] = {100, 150, 60};
static const uint8_t OPTION_COUNTS[SETTINGS_OPTION_COUNT] = {
    [OPTION_BATTERY] = 2,
    [OPTION_VOLUME_KEYS] = VOLUME_KEYS_COUNT,
    [OPTION_ROCKER] = ROCKER_MODE_COUNT,
    [OPTION_MENU_KEY] = 2,
    [OPTION_ACCENT] = ACCENT_COUNT,
    [OPTION_HIGHLIGHT] = 2,
    [OPTION_COVER_ORDER] = 2,
    [OPTION_ARTIST_VIEW] = 2,
    [OPTION_COVER_FLOW_COVERS] = 2,
    [OPTION_ANIMATION_SPEED] = ANIMATION_SPEED_COUNT,
    [OPTION_CLOCK] = 2,
    [OPTION_BLUETOOTH_LEVEL] = 2,
    [OPTION_USB_PROMPT] = 2,
    [OPTION_LISTEN_HISTORY] = 2,
    [OPTION_TIME_ZONE] = TIME_ZONE_OPTION_COUNT,
    [OPTION_THEME] = THEME_COUNT,
    [OPTION_LYRICS] = 2,
    [OPTION_FOLDER_VIEW] = 2,
    [OPTION_HOME_MENU] = 128,
    [OPTION_STATUS_BAR] = 2,
    [OPTION_POWER_ON] = 2,
    [OPTION_NOW_PLAYING_FACE] = NP_FACE_OPTION_SLOTS,
    [OPTION_REPLAY_GAIN] = REPLAY_GAIN_COUNT,
    [OPTION_PLAY_MODE_ICONS] = 2,
    [OPTION_MUSIC_MENU] = EVERY_BYTE_VALUE,
    [OPTION_MUSIC_MENU_EXTRA] = 2};

_Static_assert(OPTIONS_FIELD + SETTINGS_OPTION_COUNT <= CHECKSUM_FIELD,
               "the options must fit the file");
_Static_assert(V8_CHECKSUM_FIELD + 4 == SETTINGS_V8_FILE_SIZE, "version 8 files are 32 bytes");

Settings settings_defaults(void)
{
    return (Settings){
        .brightness = DEFAULT_BRIGHTNESS,
        .screen_timeout = DEFAULT_TIMEOUT_OPTION,
        .gain = GAIN_LOW,
        .output = OUTPUT_AUTO,
        .start_screen = START_MAIN_MENU,
        .shuffle = SHUFFLE_OFF,
        .repeat = REPEAT_OFF,
        .volume = DEFAULT_VOLUME,
        .auto_off = DEFAULT_AUTO_OFF_OPTION,
        .usb_mode = USB_MODE_STORAGE,
        .dac_volume = SETTINGS_DEFAULT_DAC_VOLUME,
        .orientation = ORIENTATION_LANDSCAPE,
        .language = LANGUAGE_ENGLISH,
        .filter = 0,
        .balance = SETTINGS_BALANCE_CENTER,
    };
}

uint32_t settings_timeout_option_seconds(int option)
{
    return option >= 0 && option < SCREEN_TIMEOUT_OPTION_COUNT ? TIMEOUT_SECONDS[option] : 0;
}

uint32_t settings_sleep_option_minutes(int option)
{
    return option >= 0 && option < SLEEP_TIMER_OPTION_COUNT ? SLEEP_MINUTES[option] : 0;
}

uint32_t settings_screen_timeout_ms(const Settings *settings)
{
    return settings_timeout_option_seconds(settings->screen_timeout) * MILLISECONDS_PER_SECOND;
}

uint32_t settings_auto_off_option_minutes(int option)
{
    return option >= 0 && option < AUTO_OFF_OPTION_COUNT ? AUTO_OFF_MINUTES[option] : 0;
}

uint32_t settings_auto_off_ms(const Settings *settings)
{
    return settings_auto_off_option_minutes(settings->auto_off) * MILLISECONDS_PER_MINUTE;
}

uint32_t settings_animation_ms(const uint8_t *options, uint32_t normal_ms)
{
    uint8_t speed = options != NULL ? options[OPTION_ANIMATION_SPEED] : ANIMATION_NORMAL;
    uint32_t percent = speed < ANIMATION_SPEED_COUNT ? ANIMATION_PERCENT[speed] : 100;
    return normal_ms * percent / 100;
}

_Static_assert(OPTION_MUSIC_MENU_EXTRA == OPTION_MUSIC_MENU + 1,
               "the Music menu rows run on into the extra byte");

static int menu_row_option(int row, uint8_t *mask)
{
    int bit = row < SETTINGS_HOME_MENU_ROWS ? row : row - SETTINGS_HOME_MENU_ROWS;
    *mask = (uint8_t)(1u << (bit & 7));
    return row < SETTINGS_HOME_MENU_ROWS ? OPTION_HOME_MENU : OPTION_MUSIC_MENU + (bit >> 3);
}

bool settings_menu_row_hidden(const uint8_t *options, int row)
{
    uint8_t mask;
    return (options[menu_row_option(row, &mask)] & mask) != 0;
}

void settings_menu_row_toggle(uint8_t *options, int row)
{
    uint8_t mask;
    options[menu_row_option(row, &mask)] ^= mask;
}

static uint8_t highest_value(int option)
{
    return (uint8_t)(OPTION_COUNTS[option] - 1u);
}

uint16_t settings_option_count(SettingOption option)
{
    return option < SETTINGS_OPTION_COUNT ? (uint16_t)(highest_value((int)option) + 1u) : 0;
}

static int checksum_field_of(uint8_t version)
{
    return version < OPTIONS_VERSION ? OLD_CHECKSUM_FIELD
           : version < WIDE_VERSION  ? V8_CHECKSUM_FIELD
           : version < EXPANDED_VERSION ? CHECKSUM_FIELD - 2
                                        : CHECKSUM_FIELD;
}

static int option_count_of(uint8_t version)
{
    return version < OPTIONS_VERSION ? 0
           : version < WIDE_VERSION  ? V8_OPTION_COUNT
           : version < EXPANDED_VERSION ? SETTINGS_OPTION_COUNT - 2
                                        : SETTINGS_OPTION_COUNT;
}

static uint32_t checksum_of(const uint8_t *bytes)
{
    return hash_update(HASH_START, bytes, (size_t)checksum_field_of(bytes[VERSION_FIELD]));
}

static void put_u32(uint8_t *bytes, int offset, uint32_t value)
{
    for (int index = 0; index < 4; index++) {
        bytes[offset + index] = (uint8_t)(value >> (BITS_PER_BYTE * index));
    }
}

static uint32_t get_u32(const uint8_t *bytes, int offset)
{
    uint32_t value = 0;
    for (int index = 3; index >= 0; index--) {
        value = value << BITS_PER_BYTE | bytes[offset + index];
    }
    return value;
}

void settings_encode(const Settings *settings, uint8_t *bytes)
{
    for (int index = 0; index < SETTINGS_FILE_SIZE; index++) {
        bytes[index] = index < MAGIC_SIZE ? MAGIC[index] : 0;
    }
    bytes[VERSION_FIELD] = VERSION;
    bytes[BRIGHTNESS_FIELD] = settings->brightness;
    bytes[TIMEOUT_FIELD] = settings->screen_timeout;
    bytes[GAIN_FIELD] = (uint8_t)settings->gain;
    bytes[OUTPUT_FIELD] = (uint8_t)settings->output;
    bytes[START_FIELD] = (uint8_t)settings->start_screen;
    bytes[SHUFFLE_FIELD] = (uint8_t)settings->shuffle;
    bytes[REPEAT_FIELD] = (uint8_t)settings->repeat;
    bytes[VOLUME_FIELD] = settings->volume;
    bytes[AUTO_OFF_FIELD] = settings->auto_off;
    bytes[USB_MODE_FIELD] = (uint8_t)settings->usb_mode;
    bytes[DAC_VOLUME_FIELD] = settings->dac_volume;
    bytes[ORIENTATION_FIELD] = (uint8_t)settings->orientation;
    bytes[LANGUAGE_FIELD] = (uint8_t)settings->language;
    bytes[DAC_FIELD] = (uint8_t)(settings->filter << FILTER_SHIFT | settings->balance);
    for (int option = 0; option < SETTINGS_OPTION_COUNT; option++) {
        bytes[OPTIONS_FIELD + option] = settings->options[option];
    }
    put_u32(bytes, CHECKSUM_FIELD, checksum_of(bytes));
}

static bool header_valid(const uint8_t *bytes, uint32_t length)
{
    for (int index = 0; index < MAGIC_SIZE; index++) {
        if (bytes[index] != MAGIC[index]) {
            return false;
        }
    }
    uint8_t version = bytes[VERSION_FIELD];
    return version >= FIRST_VERSION && version <= VERSION && bytes[VERSION_FIELD + 1] == 0 &&
           (uint32_t)checksum_field_of(version) + 4 <= length &&
           get_u32(bytes, checksum_field_of(version)) == checksum_of(bytes);
}

static bool options_valid(const uint8_t *bytes)
{
    for (int option = 0; option < option_count_of(bytes[VERSION_FIELD]); option++) {
        if (bytes[OPTIONS_FIELD + option] > highest_value(option)) {
            return false;
        }
    }
    return true;
}

static bool values_valid(const uint8_t *bytes)
{
    return bytes[BRIGHTNESS_FIELD] >= SETTINGS_BRIGHTNESS_MIN &&
           bytes[BRIGHTNESS_FIELD] <= SETTINGS_BRIGHTNESS_MAX &&
           bytes[TIMEOUT_FIELD] < SCREEN_TIMEOUT_OPTION_COUNT &&
           bytes[GAIN_FIELD] < GAIN_LEVEL_COUNT && bytes[OUTPUT_FIELD] < OUTPUT_JACK_COUNT &&
           bytes[START_FIELD] < START_SCREEN_COUNT && bytes[SHUFFLE_FIELD] < SHUFFLE_MODE_COUNT &&
           bytes[REPEAT_FIELD] < REPEAT_MODE_COUNT && bytes[VOLUME_FIELD] <= SETTINGS_VOLUME_MAX &&
           bytes[AUTO_OFF_FIELD] < AUTO_OFF_OPTION_COUNT &&
           bytes[USB_MODE_FIELD] < USB_MODE_COUNT &&
           bytes[DAC_VOLUME_FIELD] <= SETTINGS_VOLUME_MAX &&
           bytes[ORIENTATION_FIELD] < ORIENTATION_COUNT &&
           (bytes[VERSION_FIELD] < LANGUAGE_VERSION || bytes[LANGUAGE_FIELD] < LANGUAGE_COUNT) &&
           (bytes[VERSION_FIELD] < DAC_VERSION ||
            ((bytes[DAC_FIELD] >> FILTER_SHIFT) < DAC_FILTER_COUNT &&
             (bytes[DAC_FIELD] & BALANCE_MASK) < SETTINGS_BALANCE_STEPS)) &&
           options_valid(bytes);
}

bool settings_decode(const uint8_t *bytes, uint32_t length, Settings *settings)
{
    if (length < SETTINGS_V8_FILE_SIZE || !header_valid(bytes, length) || !values_valid(bytes)) {
        return false;
    }
    *settings = (Settings){
        .brightness = bytes[BRIGHTNESS_FIELD],
        .screen_timeout = bytes[TIMEOUT_FIELD],
        .gain = (GainLevel)bytes[GAIN_FIELD],
        .output = (OutputJack)bytes[OUTPUT_FIELD],
        .start_screen = (StartScreen)bytes[START_FIELD],
        .shuffle = (ShuffleMode)bytes[SHUFFLE_FIELD],
        .repeat = (RepeatMode)bytes[REPEAT_FIELD],
        .volume = bytes[VOLUME_FIELD],
        .auto_off = bytes[VERSION_FIELD] < AUTO_OFF_VERSION ? (uint8_t)DEFAULT_AUTO_OFF_OPTION
                                                            : bytes[AUTO_OFF_FIELD],
        .usb_mode = bytes[VERSION_FIELD] < USB_MODE_VERSION ? USB_MODE_STORAGE
                                                            : (UsbMode)bytes[USB_MODE_FIELD],
        .dac_volume = bytes[VERSION_FIELD] < DAC_VOLUME_VERSION
                          ? (uint8_t)SETTINGS_DEFAULT_DAC_VOLUME
                          : bytes[DAC_VOLUME_FIELD],
        .orientation = bytes[VERSION_FIELD] < ORIENTATION_VERSION
                           ? ORIENTATION_LANDSCAPE
                           : (Orientation)bytes[ORIENTATION_FIELD],
        .language = bytes[VERSION_FIELD] < LANGUAGE_VERSION ? LANGUAGE_ENGLISH
                                                            : (Language)bytes[LANGUAGE_FIELD],
        .filter = bytes[VERSION_FIELD] < DAC_VERSION ? 0 : bytes[DAC_FIELD] >> FILTER_SHIFT,
        .balance = bytes[VERSION_FIELD] < DAC_VERSION ? SETTINGS_BALANCE_CENTER
                                                      : bytes[DAC_FIELD] & BALANCE_MASK,
    };
    for (int option = 0; option < option_count_of(bytes[VERSION_FIELD]); option++) {
        settings->options[option] = bytes[OPTIONS_FIELD + option];
    }
    if (bytes[VERSION_FIELD] < HOME_MENU_VERSION) {
        settings->options[OPTION_HOME_MENU] = 0;
    }
    return true;
}
