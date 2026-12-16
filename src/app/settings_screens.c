#include "settings_screens.h"

#include "core/i18n.h"
#include "core/resident.h"
#include "core/string_builder.h"
#include "default_theme.h"
#include "hal/audio.h"
#include "hal/clock.h"
#include "hal/storage.h"
#include "hal/system.h"
#include "library/library.h"
#include "theme_store.h"

enum {
    BRIGHTNESS_LEVEL_COUNT = SETTINGS_BRIGHTNESS_MAX - SETTINGS_BRIGHTNESS_MIN + 1,
    MILLISECONDS_PER_MINUTE = 60000
};

ECHO_RESIDENT static const StringId SHUFFLE_OPTIONS[SHUFFLE_MODE_COUNT] = {
    STR_OFF, STR_SETTINGS_SONGS, STR_MENU_ALBUMS};
ECHO_RESIDENT static const StringId REPEAT_OPTIONS[REPEAT_MODE_COUNT] = {STR_OFF, STR_SETTINGS_ONE,
                                                                         STR_SETTINGS_ALL};
ECHO_RESIDENT static const StringId SLEEP_OPTIONS[SLEEP_TIMER_OPTION_COUNT] = {
    STR_OFF,
    STR_SETTINGS_MINUTES_15,
    STR_SETTINGS_MINUTES_30,
    STR_SETTINGS_MINUTES_45,
    STR_SETTINGS_MINUTES_60,
    STR_SETTINGS_MINUTES_90,
    STR_SETTINGS_MINUTES_120};
ECHO_RESIDENT static const StringId SLEEP_MESSAGES[SLEEP_TIMER_OPTION_COUNT] = {
    STR_SETTINGS_SLEEP_OFF,   STR_SETTINGS_SLEEP_IN_15, STR_SETTINGS_SLEEP_IN_30,
    STR_SETTINGS_SLEEP_IN_45, STR_SETTINGS_SLEEP_IN_60, STR_SETTINGS_SLEEP_IN_90,
    STR_SETTINGS_SLEEP_IN_120};
ECHO_RESIDENT static const StringId AUTO_OFF_OPTIONS[AUTO_OFF_OPTION_COUNT] = {
    STR_OFF, STR_SETTINGS_MINUTES_1, STR_SETTINGS_MINUTES_5, STR_SETTINGS_MINUTES_10};
ECHO_RESIDENT static const StringId TIMEOUT_OPTIONS[SCREEN_TIMEOUT_OPTION_COUNT] = {
    STR_SETTINGS_SECONDS_10, STR_SETTINGS_SECONDS_20, STR_SETTINGS_SECONDS_30,
    STR_SETTINGS_MINUTES_1,  STR_SETTINGS_MINUTES_2,  STR_SETTINGS_MINUTES_5,
    STR_SETTINGS_NEVER};
ECHO_RESIDENT static const char *const BRIGHTNESS_OPTIONS[BRIGHTNESS_LEVEL_COUNT] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
ECHO_RESIDENT static const StringId ORIENTATION_OPTIONS[ORIENTATION_COUNT] = {
    STR_SETTINGS_LANDSCAPE, STR_SETTINGS_PORTRAIT, STR_SETTINGS_PORTRAIT_FLIPPED};
ECHO_RESIDENT static const StringId GAIN_OPTIONS[GAIN_LEVEL_COUNT] = {STR_SETTINGS_LOW,
                                                                      STR_SETTINGS_HIGH};
ECHO_RESIDENT static const char *const FILTER_OPTIONS[DAC_FILTER_COUNT] = {"1", "2", "3", "4", "5"};
ECHO_RESIDENT static const char *const BALANCE_OPTIONS[SETTINGS_BALANCE_STEPS] = {
    "L12", "L11", "L10", "L9", "L8", "L7", "L6", "L5", "L4", "L3",  "L2",  "L1", "0",
    "R1",  "R2",  "R3",  "R4", "R5", "R6", "R7", "R8", "R9", "R10", "R11", "R12"};
ECHO_RESIDENT static const StringId OUTPUT_OPTIONS[OUTPUT_JACK_COUNT] = {
    STR_SETTINGS_AUTO, STR_SETTINGS_JACK_35, STR_SETTINGS_JACK_44};
ECHO_RESIDENT static const StringId OUTPUT_MESSAGES[OUTPUT_JACK_COUNT] = {
    STR_SETTINGS_OUTPUT_FOLLOWS, STR_SETTINGS_OUTPUT_USING_35, STR_SETTINGS_OUTPUT_USING_44};
ECHO_RESIDENT static const StringId START_OPTIONS[START_SCREEN_COUNT] = {
    STR_SETTINGS_MAIN_MENU, STR_MENU_NOW_PLAYING, STR_MENU_ALBUMS,     STR_MENU_ARTISTS,
    STR_MENU_FAVORITES,     STR_MENU_PLAYLISTS,   STR_MENU_COVER_FLOW, STR_MENU_ALBUM_ARTISTS,
    STR_MENU_GENRES,        STR_MENU_FOLDERS,     STR_MENU_ALL_SONGS};
ECHO_RESIDENT static const StringId LANGUAGE_OPTIONS[LANGUAGE_COUNT] = {
    STR_LANGUAGE_EN, STR_LANGUAGE_ZH, STR_LANGUAGE_JA, STR_LANGUAGE_KO, STR_LANGUAGE_DE,
    STR_LANGUAGE_FR, STR_LANGUAGE_ES, STR_LANGUAGE_IT, STR_LANGUAGE_PT, STR_LANGUAGE_NL,
    STR_LANGUAGE_SV, STR_LANGUAGE_DA, STR_LANGUAGE_NO, STR_LANGUAGE_FI, STR_LANGUAGE_RU,
    STR_LANGUAGE_UK, STR_LANGUAGE_PL, STR_LANGUAGE_ID, STR_LANGUAGE_VI};
ECHO_RESIDENT static const StringId SHOWN_OPTIONS[2] = {STR_ON, STR_OFF};
ECHO_RESIDENT static const StringId SWITCH_OPTIONS[2] = {STR_OFF, STR_ON};
ECHO_RESIDENT static const StringId REPLAY_GAIN_OPTIONS[REPLAY_GAIN_COUNT] = {
    STR_OFF, STR_SETTINGS_TRACK, STR_SETTINGS_ALBUM};
ECHO_RESIDENT static const StringId VOLUME_KEYS_OPTIONS[VOLUME_KEYS_COUNT] = {
    STR_OFF, STR_ON, STR_SETTINGS_VOLUME_ONLY, STR_SETTINGS_LISTS_ONLY};
ECHO_RESIDENT static const StringId ROCKER_OPTIONS[ROCKER_MODE_COUNT] = {
    STR_SETTINGS_ROCKER_VOLUME_SKIP, STR_SETTINGS_ROCKER_SKIP_VOLUME,
    STR_SETTINGS_ROCKER_VOLUME_SEEK};
ECHO_RESIDENT static const StringId MENU_KEY_OPTIONS[2] = {STR_MENU_UP_NEXT,
                                                           STR_SETTINGS_NEXT_TRACK};
ECHO_RESIDENT static const StringId ACCENT_OPTIONS[ACCENT_COUNT] = {
    STR_SETTINGS_COLOR_BLUE,  STR_SETTINGS_COLOR_RED,     STR_SETTINGS_COLOR_ORANGE,
    STR_SETTINGS_COLOR_GREEN, STR_SETTINGS_COLOR_TEAL,    STR_SETTINGS_COLOR_PURPLE,
    STR_SETTINGS_COLOR_PINK,  STR_SETTINGS_COLOR_GRAPHITE};
ECHO_RESIDENT static const StringId HIGHLIGHT_OPTIONS[2] = {STR_SETTINGS_GRADIENT,
                                                            STR_SETTINGS_FLAT};
ECHO_RESIDENT static const StringId COVER_ORDER_OPTIONS[2] = {STR_SETTINGS_BY_ALBUM_ARTIST,
                                                              STR_SETTINGS_BY_ALBUM_TITLE};
ECHO_RESIDENT static const StringId ARTIST_VIEW_OPTIONS[2] = {STR_SETTINGS_LIST,
                                                              STR_MENU_COVER_FLOW};
ECHO_RESIDENT static const StringId BLUETOOTH_LEVEL_OPTIONS[2] = {STR_SETTINGS_STANDARD,
                                                                  STR_SETTINGS_LOUDER};
ECHO_RESIDENT static const StringId COVER_COUNT_OPTIONS[2] = {STR_SETTINGS_FIVE_COVERS,
                                                              STR_SETTINGS_THREE_COVERS};
ECHO_RESIDENT static const StringId ANIMATION_OPTIONS[ANIMATION_SPEED_COUNT] = {
    STR_SETTINGS_NORMAL, STR_SETTINGS_SLOWER, STR_SETTINGS_FASTER};
ECHO_RESIDENT static const StringId THEME_OPTIONS[THEME_COUNT] = {
    STR_SETTINGS_DARK,     STR_SETTINGS_LIGHT,     STR_SETTINGS_FJORD,
    STR_SETTINGS_DUSK,     STR_SETTINGS_NEON,      STR_SETTINGS_PHOSPHOR,
    STR_SETTINGS_PAPER,    STR_SETTINGS_OLIVE,     STR_SETTINGS_HIGH_CONTRAST,
    STR_SETTINGS_CASSETTE, STR_SETTINGS_VU_METERS, STR_SETTINGS_TURNTABLE,
    STR_SETTINGS_LCD_DECK};
ECHO_RESIDENT static const StringId STATUS_BAR_OPTIONS[2] = {STR_SETTINGS_STANDARD,
                                                             STR_SETTINGS_LARGE};
ECHO_RESIDENT static const StringId POWER_ON_OPTIONS[2] = {STR_SETTINGS_PRESS, STR_SETTINGS_HOLD};
ECHO_RESIDENT static const StringId USB_MODE_OPTIONS[USB_MODE_COUNT] = {STR_SETTINGS_STORAGE,
                                                                        STR_SETTINGS_DAC,
                                                                        STR_SETTINGS_MTP};
ECHO_RESIDENT static const StringId USB_MODE_MESSAGES[USB_MODE_COUNT] = {STR_SETTINGS_USB_DRIVES,
                                                                         STR_SETTINGS_USB_SOUND,
                                                                         STR_SETTINGS_USB_MTP};

static const Settings *settings_of(const void *context)
{
    const SettingsContext *settings = context;
    return &settings->store->settings;
}

static Settings *editable_settings(void *context)
{
    SettingsContext *settings = context;
    return &settings->store->settings;
}

static void save(SettingsContext *context)
{
    settings_store_capture(context->store, player_status(context->player));
    if (!settings_store_save(context->store)) {
        StringId text =
            hal_storage_card_ready() ? STR_SETTINGS_SAVE_FAILED : STR_SETTINGS_SAVE_NEEDS_CARD;
        toast_show(context->toast, i18n_text(text), hal_clock_milliseconds());
    }
}

static void apply_and_save(SettingsContext *context)
{
    settings_store_apply_hardware(&context->store->settings);
    save(context);
}

static int current_shuffle(const void *context)
{
    const SettingsContext *settings = context;
    return (int)player_status(settings->player).shuffle;
}

static void choose_shuffle(void *context, int index)
{
    SettingsContext *settings = context;
    player_set_shuffle(settings->player, (ShuffleMode)index, hal_clock_microseconds());
    save(settings);
}

static int current_repeat(const void *context)
{
    const SettingsContext *settings = context;
    return (int)player_status(settings->player).repeat;
}

static void choose_repeat(void *context, int index)
{
    SettingsContext *settings = context;
    player_set_repeat(settings->player, (RepeatMode)index);
    save(settings);
}

static int current_sleep(const void *context)
{
    const SettingsContext *settings = context;
    return settings->power->sleep_timer_active ? settings->sleep_option : 0;
}

static void choose_sleep(void *context, int index)
{
    SettingsContext *settings = context;
    uint32_t now_ms = hal_clock_milliseconds();
    uint32_t minutes = settings_sleep_option_minutes(index);
    settings->sleep_option = index;
    if (minutes == 0) {
        power_policy_cancel_sleep_timer(settings->power);
    } else {
        power_policy_start_sleep_timer(settings->power, minutes * MILLISECONDS_PER_MINUTE, now_ms);
    }
    toast_show(settings->toast, i18n_text(SLEEP_MESSAGES[index]), now_ms);
}

static int current_timeout(const void *context)
{
    return settings_of(context)->screen_timeout;
}

static void choose_timeout(void *context, int index)
{
    SettingsContext *settings = context;
    editable_settings(context)->screen_timeout = (uint8_t)index;
    power_policy_set_timeout(settings->power, settings_screen_timeout_ms(settings_of(context)));
    save(settings);
}

static int current_auto_off(const void *context)
{
    return settings_of(context)->auto_off;
}

static void choose_auto_off(void *context, int index)
{
    SettingsContext *settings = context;
    editable_settings(context)->auto_off = (uint8_t)index;
    power_policy_set_auto_off(settings->power, settings_auto_off_ms(settings_of(context)),
                              hal_clock_milliseconds());
    save(settings);
}

static int current_brightness(const void *context)
{
    return settings_of(context)->brightness - SETTINGS_BRIGHTNESS_MIN;
}

static void choose_brightness(void *context, int index)
{
    editable_settings(context)->brightness = (uint8_t)(index + SETTINGS_BRIGHTNESS_MIN);
    apply_and_save(context);
}

static int current_orientation(const void *context)
{
    return (int)settings_of(context)->orientation;
}

static void choose_orientation(void *context, int index)
{
    editable_settings(context)->orientation = (Orientation)index;
    save(context);
}

static int current_gain(const void *context)
{
    return (int)settings_of(context)->gain;
}

static void choose_gain(void *context, int index)
{
    editable_settings(context)->gain = (GainLevel)index;
    apply_and_save(context);
}

static int current_bluetooth_level(const void *context)
{
    return settings_of(context)->options[OPTION_BLUETOOTH_LEVEL];
}

static void choose_bluetooth_level(void *context, int index)
{
    editable_settings(context)->options[OPTION_BLUETOOTH_LEVEL] = (uint8_t)index;
    apply_and_save(context);
}

static int current_filter(const void *context)
{
    return settings_of(context)->filter;
}

static void choose_filter(void *context, int index)
{
    editable_settings(context)->filter = (uint8_t)index;
    apply_and_save(context);
}

static int current_balance(const void *context)
{
    return settings_of(context)->balance;
}

static void choose_balance(void *context, int index)
{
    editable_settings(context)->balance = (uint8_t)index;
    apply_and_save(context);
}

static int current_output(const void *context)
{
    return (int)settings_of(context)->output;
}

static void choose_output(void *context, int index)
{
    SettingsContext *settings = context;
    editable_settings(context)->output = (OutputJack)index;
    apply_and_save(context);
    toast_show(settings->toast, i18n_text(OUTPUT_MESSAGES[index]), hal_clock_milliseconds());
}

static const char *describe_output(int current)
{
    HalAudioJack jack = hal_audio_jack();
    if (current != OUTPUT_AUTO || jack == HAL_AUDIO_JACK_NONE) {
        return i18n_text(OUTPUT_OPTIONS[current]);
    }
    return i18n_text(jack == HAL_AUDIO_JACK_BALANCED ? STR_SETTINGS_AUTO_44 : STR_SETTINGS_AUTO_35);
}

static int current_start(const void *context)
{
    return (int)settings_of(context)->start_screen;
}

static void choose_start(void *context, int index)
{
    editable_settings(context)->start_screen = (StartScreen)index;
    save(context);
}

static int current_usb_mode(const void *context)
{
    return (int)settings_of(context)->usb_mode;
}

static void choose_usb_mode(void *context, int index)
{
    SettingsContext *settings = context;
    editable_settings(context)->usb_mode = (UsbMode)index;
    apply_and_save(context);
    toast_show(settings->toast, i18n_text(USB_MODE_MESSAGES[index]), hal_clock_milliseconds());
}

static int current_language(const void *context)
{
    return (int)settings_of(context)->language;
}

static void choose_language(void *context, int index)
{
    SettingsContext *settings = context;
    editable_settings(context)->language = (Language)index;
    save(context);
    toast_show(settings->toast, i18n_text(STR_LANGUAGE_RESTART), hal_clock_milliseconds());
}

static uint8_t *option_of(const SettingsEntry *entry)
{
    return &entry->owner->context.store->settings.options[entry->choice->slot - 1];
}

static int current_slot(const void *context)
{
    return *option_of(context);
}

static void choose_slot(void *context, int index)
{
    SettingsEntry *entry = context;
    SettingsContext *settings = &entry->owner->context;
    *option_of(entry) = (uint8_t)index;
    if (entry->choice->slot - 1 == OPTION_USB_PROMPT ||
        entry->choice->slot - 1 == OPTION_REPLAY_GAIN) {
        apply_and_save(settings);
    } else {
        save(settings);
    }
}

#define OPTION_CHOICE(title, options, option)                                                      \
    {title, options, NULL, (int)(sizeof options / sizeof options[0]), NULL, NULL, NULL, option + 1}

ECHO_RESIDENT static const SettingChoice CHOICES[SETTINGS_CHOICE_COUNT] = {
    {STR_SETTINGS_SHUFFLE, SHUFFLE_OPTIONS, NULL, SHUFFLE_MODE_COUNT, current_shuffle,
     choose_shuffle, NULL, 0},
    {STR_SETTINGS_REPEAT, REPEAT_OPTIONS, NULL, REPEAT_MODE_COUNT, current_repeat, choose_repeat,
     NULL, 0},
    {STR_SETTINGS_SLEEP_TIMER, SLEEP_OPTIONS, NULL, SLEEP_TIMER_OPTION_COUNT, current_sleep,
     choose_sleep, NULL, 0},
    {STR_SETTINGS_AUTO_OFF, AUTO_OFF_OPTIONS, NULL, AUTO_OFF_OPTION_COUNT, current_auto_off,
     choose_auto_off, NULL, 0},
    {STR_SETTINGS_SCREEN_TIMEOUT, TIMEOUT_OPTIONS, NULL, SCREEN_TIMEOUT_OPTION_COUNT,
     current_timeout, choose_timeout, NULL, 0},
    {STR_SETTINGS_BRIGHTNESS, NULL, BRIGHTNESS_OPTIONS, BRIGHTNESS_LEVEL_COUNT, current_brightness,
     choose_brightness, NULL, 0},
    {STR_SETTINGS_ORIENTATION, ORIENTATION_OPTIONS, NULL, ORIENTATION_COUNT, current_orientation,
     choose_orientation, NULL, 0},
    {STR_SETTINGS_GAIN, GAIN_OPTIONS, NULL, GAIN_LEVEL_COUNT, current_gain, choose_gain, NULL, 0},
    {STR_SETTINGS_FILTER, NULL, FILTER_OPTIONS, DAC_FILTER_COUNT, current_filter, choose_filter,
     NULL, 0},
    {STR_SETTINGS_BALANCE, NULL, BALANCE_OPTIONS, SETTINGS_BALANCE_STEPS, current_balance,
     choose_balance, NULL, 0},
    {STR_SETTINGS_OUTPUT, OUTPUT_OPTIONS, NULL, OUTPUT_JACK_COUNT, current_output, choose_output,
     describe_output, 0},
    {STR_SETTINGS_START_SCREEN, START_OPTIONS, NULL, START_SCREEN_COUNT, current_start,
     choose_start, NULL, 0},
    {STR_SETTINGS_USB_MODE, USB_MODE_OPTIONS, NULL, USB_MODE_COUNT, current_usb_mode,
     choose_usb_mode, NULL, 0},
    {STR_LANGUAGE_TITLE, LANGUAGE_OPTIONS, NULL, LANGUAGE_COUNT, current_language, choose_language,
     NULL, 0},
    OPTION_CHOICE(STR_SETTINGS_ACCENT, ACCENT_OPTIONS, OPTION_ACCENT),
    OPTION_CHOICE(STR_SETTINGS_HIGHLIGHT, HIGHLIGHT_OPTIONS, OPTION_HIGHLIGHT),
    OPTION_CHOICE(STR_SETTINGS_BATTERY_PERCENT, SHOWN_OPTIONS, OPTION_BATTERY),
    OPTION_CHOICE(STR_SETTINGS_SWAP_VOLUME, VOLUME_KEYS_OPTIONS, OPTION_VOLUME_KEYS),
    OPTION_CHOICE(STR_SETTINGS_ROCKER, ROCKER_OPTIONS, OPTION_ROCKER),
    OPTION_CHOICE(STR_SETTINGS_MENU_KEY, MENU_KEY_OPTIONS, OPTION_MENU_KEY),
    OPTION_CHOICE(STR_SETTINGS_COVER_ORDER, COVER_ORDER_OPTIONS, OPTION_COVER_ORDER),
    OPTION_CHOICE(STR_SETTINGS_ARTIST_VIEW, ARTIST_VIEW_OPTIONS, OPTION_ARTIST_VIEW),
    OPTION_CHOICE(STR_SETTINGS_LISTEN_HISTORY, SHOWN_OPTIONS, OPTION_LISTEN_HISTORY),
    {STR_SETTINGS_BLUETOOTH_LEVEL, BLUETOOTH_LEVEL_OPTIONS, NULL, 2, current_bluetooth_level,
     choose_bluetooth_level, NULL, 0},
    OPTION_CHOICE(STR_SETTINGS_USB_PROMPT, SHOWN_OPTIONS, OPTION_USB_PROMPT),
    OPTION_CHOICE(STR_MENU_COVER_FLOW, COVER_COUNT_OPTIONS, OPTION_COVER_FLOW_COVERS),
    OPTION_CHOICE(STR_SETTINGS_ANIMATIONS, ANIMATION_OPTIONS, OPTION_ANIMATION_SPEED),
    OPTION_CHOICE(STR_SETTINGS_THEME, THEME_OPTIONS, OPTION_THEME),
    OPTION_CHOICE(STR_SETTINGS_LYRICS, SHOWN_OPTIONS, OPTION_LYRICS),
    OPTION_CHOICE(STR_SETTINGS_FOLDER_VIEW, ARTIST_VIEW_OPTIONS, OPTION_FOLDER_VIEW),
    OPTION_CHOICE(STR_SETTINGS_CLOCK, SWITCH_OPTIONS, OPTION_CLOCK),
    OPTION_CHOICE(STR_SETTINGS_STATUS_BAR, STATUS_BAR_OPTIONS, OPTION_STATUS_BAR),
    OPTION_CHOICE(STR_SETTINGS_POWER_ON, POWER_ON_OPTIONS, OPTION_POWER_ON),
    OPTION_CHOICE(STR_SETTINGS_REPLAY_GAIN, REPLAY_GAIN_OPTIONS, OPTION_REPLAY_GAIN),
    OPTION_CHOICE(STR_SETTINGS_PLAY_MODE_ICONS, SWITCH_OPTIONS, OPTION_PLAY_MODE_ICONS),
};

static int current_theme(const void *context)
{
    int file = theme_store_current();
    return file != THEME_STORE_NONE ? THEME_COUNT + file : current_slot(context);
}

static void choose_theme(void *context, int index)
{
    if (index < THEME_COUNT) {
        choose_slot(context, index);
        theme_store_choose_builtin(index);
        return;
    }
    (void)theme_store_choose(index - THEME_COUNT);
}

static const char *accent_name(int accent)
{
    const ThemePackage *package = theme_store_package();
    int name = package != NULL ? package->accents[accent].name : THEME_ACCENT_CUSTOM;
    return name < ACCENT_COUNT ? i18n_text(ACCENT_OPTIONS[name]) : theme_store_accent_name(accent);
}

static int current_accent(const void *context)
{
    return default_theme_accent(theme_store_package(), current_slot(context));
}

static ScreenAction open_accent_choice(SettingsEntry *entry)
{
    SettingsScreens *screens = entry->owner;
    const ThemePackage *package = theme_store_package();
    const char **options = theme_store_options();
    int count = package != NULL && options != NULL ? package->accent_count : 0;
    for (int accent = 0; accent < count; accent++) {
        options[accent] = accent_name(accent);
    }
    ChoiceConfig config = {
        .title = i18n_text(entry->choice->title),
        .options = options,
        .option_count = count,
        .current = current_accent,
        .choose = choose_slot,
        .context = entry,
        .theme = screens->theme,
    };
    return screen_action_push(choice_screen_init(&screens->choice, config));
}

static ScreenAction open_theme_choice(SettingsEntry *entry)
{
    SettingsScreens *screens = entry->owner;
    const char **options = theme_store_options();
    int files = options != NULL ? theme_store_scan() : 0;
    for (int theme = 0; options != NULL && theme < THEME_COUNT + files; theme++) {
        options[theme] = theme < THEME_COUNT ? i18n_text(THEME_OPTIONS[theme])
                                             : theme_store_name(theme - THEME_COUNT);
    }
    ChoiceConfig config = {
        .title = i18n_text(entry->choice->title),
        .options = options,
        .option_ids = options != NULL ? NULL : entry->choice->options,
        .option_count = THEME_COUNT + files,
        .current = current_theme,
        .choose = choose_theme,
        .context = entry,
        .theme = screens->theme,
    };
    return screen_action_push(choice_screen_init(&screens->choice, config));
}

static ScreenAction open_choice(void *context)
{
    SettingsEntry *entry = context;
    SettingsScreens *screens = entry->owner;
    const SettingChoice *choice = entry->choice;
    if (choice->slot - 1 == OPTION_THEME) {
        return open_theme_choice(entry);
    }
    if (choice->slot - 1 == OPTION_ACCENT) {
        return open_accent_choice(entry);
    }
    bool slot = choice->slot != 0;
    ChoiceConfig config = {
        .title = i18n_text(choice->title),
        .options = choice->plain_options,
        .option_ids = choice->options,
        .option_count = choice->option_count,
        .current = slot ? current_slot : choice->current,
        .choose = slot ? choose_slot : choice->choose,
        .context = slot ? (void *)entry : &screens->context,
        .theme = screens->theme,
    };
    return screen_action_push(choice_screen_init(&screens->choice, config));
}

static const char *choice_value(const void *context)
{
    const SettingsEntry *entry = context;
    int current = entry->choice->slot != 0 ? current_slot(entry)
                                           : entry->choice->current(&entry->owner->context);
    if (entry->choice->slot - 1 == OPTION_THEME && theme_store_card()) {
        return theme_store_package()->name;
    }
    if (entry->choice->slot - 1 == OPTION_ACCENT) {
        return default_theme_takes_accent(theme_store_package())
                   ? accent_name(current_accent(entry))
                   : "";
    }
    if (current < 0 || current >= entry->choice->option_count) {
        return "";
    }
    if (entry->choice->describe != NULL) {
        return entry->choice->describe(current);
    }
    if (entry->choice->options != NULL) {
        return i18n_text(entry->choice->options[current]);
    }
    return entry->choice->plain_options[current];
}

static ScreenAction request_rescan(void *context)
{
    SettingsContext *settings = context;
    if (settings->rescan_requested != NULL) {
        *settings->rescan_requested = true;
    }
    return screen_action_none();
}

static char about_capacity[16];
static char about_songs[16];
static char about_albums[16];
static char about_artists[16];

static void about_number(char *output, size_t capacity, uint32_t value)
{
    StringBuilder builder = string_builder_make(output, capacity);
    string_builder_append_unsigned(&builder, value);
}

static const char *about_capacity_value(const void *context)
{
    (void)context;
    uint64_t bytes = hal_storage_capacity_bytes();
    if (bytes == 0) {
        return i18n_text(STR_ABOUT_UNKNOWN);
    }
    uint32_t tenths = (uint32_t)((bytes + UINT64_C(50000000)) / UINT64_C(100000000));
    StringBuilder builder = string_builder_make(about_capacity, sizeof about_capacity);
    string_builder_append_unsigned(&builder, tenths / 10u);
    string_builder_append_char(&builder, '.');
    string_builder_append_unsigned(&builder, tenths % 10u);
    string_builder_append(&builder, " GB");
    return about_capacity;
}

static const char *about_count(const void *context, LibrarySection section, char *output,
                              size_t capacity)
{
    const SettingsScreens *screens = context;
    const Library *library = screens->context.player->library;
    if (library == NULL) {
        return i18n_text(STR_ABOUT_UNKNOWN);
    }
    about_number(output, capacity, library_count(library, section));
    return output;
}

static const char *about_songs_value(const void *context)
{
    return about_count(context, LIBRARY_TRACKS, about_songs, sizeof about_songs);
}

static const char *about_albums_value(const void *context)
{
    return about_count(context, LIBRARY_ALBUMS, about_albums, sizeof about_albums);
}

static const char *about_artists_value(const void *context)
{
    return about_count(context, LIBRARY_ARTISTS, about_artists, sizeof about_artists);
}

static const char *about_firmware_value(const void *context)
{
    (void)context;
    return hal_system_version();
}

static ScreenAction open_about(void *context)
{
    SettingsScreens *screens = context;
    return screen_action_push(&screens->about.screen);
}

ECHO_RESIDENT static const StringId HOME_MENU_LABELS[HOME_MENU_ROWS - 1] = {
    STR_MENU_SHUFFLE_ALL, STR_RESCAN_MUSIC_TITLE, STR_MENU_AUDIOBOOKS, STR_MENU_PODCASTS,
    STR_MENU_SETTINGS, STR_DIAG_TITLE, STR_MENU_NOW_PLAYING};
ECHO_RESIDENT static const StringId MUSIC_MENU_LABELS[MUSIC_MENU_ROWS] = {
    STR_MENU_COVER_FLOW, STR_MENU_ARTISTS, STR_MENU_ALBUM_ARTISTS, STR_MENU_ALBUMS,
    STR_MENU_GENRES, STR_MENU_FOLDERS, STR_MENU_ALL_SONGS, STR_MENU_PLAYLISTS, STR_MENU_FAVORITES};

static const char *home_menu_value(const void *context)
{
    const SettingsHomeMenuEntry *entry = context;
    const uint8_t *options = entry->owner->context.store->settings.options;
    uint16_t hidden = entry->music_menu
                          ? (uint16_t)(options[OPTION_MUSIC_MENU] |
                                       ((uint16_t)options[OPTION_MUSIC_MENU_EXTRA] << 8))
                          : options[OPTION_HOME_MENU];
    return i18n_text((hidden & (1u << entry->index)) != 0 ? STR_OFF : STR_ON);
}

static ScreenAction toggle_home_menu_item(void *context)
{
    SettingsHomeMenuEntry *entry = context;
    SettingsContext *settings = &entry->owner->context;
    if (entry->music_menu) {
        if (entry->index < 8) {
            settings->store->settings.options[OPTION_MUSIC_MENU] ^=
                (uint8_t)(1u << entry->index);
        } else {
            settings->store->settings.options[OPTION_MUSIC_MENU_EXTRA] ^= 1u;
        }
    } else {
        settings->store->settings.options[OPTION_HOME_MENU] ^= (uint8_t)(1u << entry->index);
    }
    save(settings);
    return screen_action_none();
}

static ScreenAction open_home_menu(void *context)
{
    SettingsScreens *screens = context;
    MenuConfig config = {.title = i18n_text(STR_SETTINGS_MAIN_MENU),
                         .items = screens->home_menu_items,
                         .item_count = HOME_MENU_ROWS,
                         .theme = screens->theme};
    return screen_action_push(menu_screen_init(&screens->home_menu, config));
}

static ScreenAction open_music_menu(void *context)
{
    SettingsScreens *screens = context;
    MenuConfig config = {.title = i18n_text(STR_SETTINGS_MUSIC_MENU),
                         .items = screens->music_menu_items,
                         .item_count = MUSIC_MENU_ROWS,
                         .theme = screens->theme};
    return screen_action_push(menu_screen_init(&screens->music_menu, config));
}

enum {
    CHOICE_SHUFFLE,
    CHOICE_REPEAT,
    CHOICE_SLEEP,
    CHOICE_AUTO_OFF,
    CHOICE_TIMEOUT,
    CHOICE_BRIGHTNESS,
    CHOICE_ORIENTATION,
    CHOICE_GAIN,
    CHOICE_FILTER,
    CHOICE_BALANCE,
    CHOICE_OUTPUT,
    CHOICE_START,
    CHOICE_USB_MODE,
    CHOICE_LANGUAGE,
    CHOICE_ACCENT,
    CHOICE_HIGHLIGHT,
    CHOICE_BATTERY,
    CHOICE_SWAP,
    CHOICE_ROCKER,
    CHOICE_MENU_KEY,
    CHOICE_COVER_ORDER,
    CHOICE_ARTIST_VIEW,
    CHOICE_HISTORY,
    CHOICE_BLUETOOTH_LEVEL,
    CHOICE_USB_PROMPT,
    CHOICE_COVERS,
    CHOICE_ANIMATIONS,
    CHOICE_THEME,
    CHOICE_LYRICS,
    CHOICE_FOLDER_VIEW,
    CHOICE_CLOCK,
    CHOICE_STATUS_BAR,
    CHOICE_POWER_ON,
    CHOICE_REPLAY_GAIN,
    CHOICE_PLAY_MODE_ICONS,
    ROW_BLUETOOTH = SETTINGS_CHOICE_COUNT,
    ROW_EQUALIZER,
    ROW_DATE_TIME,
    ROW_FOLDERS,
    ROW_RESCAN,
    ROW_ABOUT,
    ROW_HOME_MENU,
    ROW_MUSIC_MENU,
    ROW_GROUP
};

typedef struct SettingsLink {
    StringId label;
    ScreenAction (*select)(void *context);
    const char *(*value)(const void *context);
} SettingsLink;

typedef struct SettingsGroupRows {
    StringId title;
    uint8_t first;
    uint8_t count;
} SettingsGroupRows;

ECHO_RESIDENT static const SettingsLink LINKS[ROW_GROUP - ROW_BLUETOOTH] = {
    {STR_BT_TITLE, bluetooth_screen_open, bluetooth_screen_summary},
    {STR_SETTINGS_EQUALIZER, equalizer_screen_open, equalizer_screen_summary},
    {STR_SETTINGS_DATE_TIME, date_time_screen_open, date_time_screen_summary},
    {STR_SETTINGS_MUSIC_FOLDERS, folders_screen_open, folders_screen_summary},
    {STR_SETTINGS_RESCAN, request_rescan, NULL},
    {STR_SETTINGS_ABOUT, open_about, NULL},
};

ECHO_RESIDENT static const uint8_t ROWS[] = {
    CHOICE_SHUFFLE,     CHOICE_REPEAT,      ROW_BLUETOOTH,
    ROW_EQUALIZER,      CHOICE_SLEEP,       ROW_GROUP,
    ROW_GROUP + 1,      ROW_GROUP + 2,      ROW_GROUP + 3,
    ROW_GROUP + 4,      CHOICE_GAIN,        CHOICE_OUTPUT,
    CHOICE_FILTER,      CHOICE_BALANCE,     CHOICE_BLUETOOTH_LEVEL,
    CHOICE_REPLAY_GAIN, CHOICE_THEME,       CHOICE_ACCENT,
    CHOICE_HIGHLIGHT,   CHOICE_BRIGHTNESS,  CHOICE_TIMEOUT,
    CHOICE_ORIENTATION, CHOICE_ANIMATIONS,  CHOICE_BATTERY,
    CHOICE_STATUS_BAR,  CHOICE_CLOCK,       CHOICE_PLAY_MODE_ICONS,
    ROW_FOLDERS,        ROW_RESCAN,         ROW_MUSIC_MENU, ROW_HOME_MENU, CHOICE_START,
    CHOICE_COVERS,      CHOICE_COVER_ORDER, CHOICE_ARTIST_VIEW,
    CHOICE_FOLDER_VIEW, CHOICE_LYRICS,      CHOICE_HISTORY,
    CHOICE_ROCKER,      CHOICE_SWAP,        CHOICE_MENU_KEY,
    CHOICE_POWER_ON,    CHOICE_LANGUAGE,    ROW_DATE_TIME,
    CHOICE_AUTO_OFF,    CHOICE_USB_MODE,    CHOICE_USB_PROMPT, ROW_ABOUT};

enum {
    SOUND_ROWS = 6,
    DISPLAY_FIRST = SETTINGS_TOP_COUNT + SOUND_ROWS,
    DISPLAY_ROWS = 11,
    LIBRARY_FIRST = DISPLAY_FIRST + DISPLAY_ROWS,
    LIBRARY_ROWS = 11,
    BUTTONS_FIRST = LIBRARY_FIRST + LIBRARY_ROWS,
    BUTTONS_ROWS = 4,
    SYSTEM_FIRST = BUTTONS_FIRST + BUTTONS_ROWS,
    SYSTEM_ROWS = 6
};

ECHO_RESIDENT static const SettingsGroupRows GROUPS[SETTINGS_GROUP_COUNT] = {
    {STR_SETTINGS_SOUND, SETTINGS_TOP_COUNT, SOUND_ROWS},
    {STR_SETTINGS_DISPLAY, DISPLAY_FIRST, DISPLAY_ROWS},
    {STR_SETTINGS_LIBRARY, LIBRARY_FIRST, LIBRARY_ROWS},
    {STR_SETTINGS_BUTTONS, BUTTONS_FIRST, BUTTONS_ROWS},
    {STR_SETTINGS_SYSTEM, SYSTEM_FIRST, SYSTEM_ROWS}};

_Static_assert(sizeof ROWS == SYSTEM_FIRST + SYSTEM_ROWS, "the System group ends the rows");
_Static_assert((int)DISPLAY_ROWS == (int)SETTINGS_GROUP_ROWS_MAX,
               "the Display group is the longest and sizes the row buffer");
_Static_assert((int)SOUND_ROWS < (int)SETTINGS_GROUP_ROWS_MAX &&
                   (int)LIBRARY_ROWS <= (int)SETTINGS_GROUP_ROWS_MAX,
               "the other groups fit the row buffer");

static ScreenAction open_group(void *context);

static bool choice_shown(const void *context)
{
    const SettingsEntry *entry = context;
    const ThemePackage *package = theme_store_package();
    if (entry->choice == &CHOICES[CHOICE_ACCENT]) {
        return default_theme_takes_accent(package);
    }
    return entry->choice != &CHOICES[CHOICE_HIGHLIGHT] || default_theme_takes_highlight(package);
}

static MenuItem row_item(SettingsScreens *screens, int row)
{
    if (row == ROW_HOME_MENU) {
        return (MenuItem){.label = i18n_text(STR_SETTINGS_MAIN_MENU),
                          .select = open_home_menu,
                          .context = screens,
                          .opens = true};
    }
    if (row == ROW_MUSIC_MENU) {
        return (MenuItem){.label = i18n_text(STR_SETTINGS_MUSIC_MENU),
                          .select = open_music_menu,
                          .context = screens,
                          .opens = true};
    }
    if (row < SETTINGS_CHOICE_COUNT) {
        return (MenuItem){.label = i18n_text(CHOICES[row].title),
                          .select = open_choice,
                          .context = &screens->entries[row],
                          .value = choice_value,
                          .opens = true,
                          .shown = choice_shown,
                          .shown_context = &screens->entries[row]};
    }
    if (row >= ROW_GROUP) {
        return (MenuItem){.label = i18n_text(GROUPS[row - ROW_GROUP].title),
                          .select = open_group,
                          .context = &screens->links[row - ROW_GROUP],
                          .opens = true};
    }
    SettingsContext *settings = &screens->context;
    void *contexts[] = {settings->bluetooth, settings->equalizer, settings->date_time,
                        settings->folders, settings, screens};
    const SettingsLink *link = &LINKS[row - ROW_BLUETOOTH];
    return (MenuItem){.label = i18n_text(link->label),
                      .select = link->select,
                      .context = contexts[row - ROW_BLUETOOTH],
                      .value = link->value,
                      .opens = link->label != STR_SETTINGS_RESCAN};
}

static void fill_rows(SettingsScreens *screens, MenuItem *items, int first, int count)
{
    for (int index = 0; index < count; index++) {
        items[index] = row_item(screens, ROWS[first + index]);
    }
}

static ScreenAction open_group(void *context)
{
    SettingsGroupLink *link = context;
    SettingsScreens *screens = link->owner;
    const SettingsGroupRows *group = &GROUPS[link->group];
    screens->selected[screens->shown] = (uint8_t)screens->group.list.selected;
    fill_rows(screens, screens->rows, group->first, group->count);
    MenuConfig menu = {.title = i18n_text(group->title),
                       .items = screens->rows,
                       .item_count = group->count,
                       .theme = screens->theme};
    menu_screen_init(&screens->group, menu);
    list_view_select(&screens->group.list, screens->selected[link->group], 0);
    screens->shown = link->group;
    return screen_action_push(&screens->group.screen);
}

Screen *settings_screens_init(SettingsScreens *screens, SettingsContext context, const Theme *theme)
{
    screens->context = context;
    screens->theme = theme;
    screens->shown = 0;
    screens->group.list.selected = 0;
    for (int index = 0; index < SETTINGS_CHOICE_COUNT; index++) {
        screens->entries[index] = (SettingsEntry){.choice = &CHOICES[index], .owner = screens};
    }
    for (int index = 0; index < HOME_MENU_ROWS; index++) {
        screens->home_menu_entries[index] =
            (SettingsHomeMenuEntry){screens, (uint8_t)index, false};
        screens->home_menu_items[index] = (MenuItem){
            .label = index == HOME_MENU_ROWS - 1 ? "Games" : i18n_text(HOME_MENU_LABELS[index]),
            .select = toggle_home_menu_item,
            .context = &screens->home_menu_entries[index],
            .value = home_menu_value};
    }
    for (int index = 0; index < MUSIC_MENU_ROWS; index++) {
        screens->music_menu_entries[index] =
            (SettingsHomeMenuEntry){screens, (uint8_t)index, true};
        screens->music_menu_items[index] = (MenuItem){
            .label = i18n_text(MUSIC_MENU_LABELS[index]),
            .select = toggle_home_menu_item,
            .context = &screens->music_menu_entries[index],
            .value = home_menu_value};
    }
    for (int group = 0; group < SETTINGS_GROUP_COUNT; group++) {
        screens->links[group] = (SettingsGroupLink){.owner = screens, .group = (uint8_t)group};
        screens->selected[group] = 0;
    }
    screens->about_items[0] = (MenuItem){.label = i18n_text(STR_ABOUT_CAPACITY),
                                         .value = about_capacity_value};
    screens->about_items[1] = (MenuItem){.label = i18n_text(STR_ABOUT_SONGS),
                                         .value = about_songs_value,
                                         .context = screens};
    screens->about_items[2] = (MenuItem){.label = i18n_text(STR_ABOUT_ALBUMS),
                                         .value = about_albums_value,
                                         .context = screens};
    screens->about_items[3] = (MenuItem){.label = i18n_text(STR_ABOUT_ARTISTS),
                                         .value = about_artists_value,
                                         .context = screens};
    screens->about_items[4] = (MenuItem){.label = i18n_text(STR_ABOUT_FIRMWARE),
                                         .value = about_firmware_value};
    MenuConfig about = {.title = i18n_text(STR_SETTINGS_ABOUT),
                        .items = screens->about_items,
                        .item_count = ABOUT_ITEM_COUNT,
                        .theme = theme};
    menu_screen_init(&screens->about, about);
    fill_rows(screens, screens->items, 0, SETTINGS_TOP_COUNT);
    MenuConfig menu = {.title = i18n_text(STR_MENU_SETTINGS),
                       .items = screens->items,
                       .item_count = SETTINGS_TOP_COUNT,
                       .theme = theme};
    return menu_screen_init(&screens->menu, menu);
}
