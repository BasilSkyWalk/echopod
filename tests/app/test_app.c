#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "app/app.h"
#include "app_internal.h"
#include "check.h"
#include "core/hash.h"
#include "default_theme.h"
#include "engine/clock_store.h"
#include "engine/folders_store.h"
#include "engine/library_rescan.h"
#include "engine/listen_history.h"
#include "engine/music_check.h"
#include "engine/scrobbler_log.h"
#include "engine/settings_store.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "frame_overlay.h"
#include "gfx/text.h"
#include "hal/display.h"
#include "hal/storage.h"
#include "hal/system.h"
#include "library/cover_build.h"
#include "library/covers.h"
#include "np_faces/now_playing_face.h"
#include "screens/now_playing_screen.h"
#include "settings/rocker.h"
#include "settings/settings.h"
#include "settings_screens.h"
#include "theme_fixture.h"
#include "theme_store.h"
#include "themes/builtin_themes.h"
#include "ui/slide.h"
#include "ui/status_bar.h"
#include "ui/toast.h"

enum {
    START_MS = 1000,
    START_REFUSAL_SHOWN_MS = 5000,
    KEY_HOLD_MS = 30,
    FULL_FRAME_PIXELS = HAL_DISPLAY_WIDTH * HAL_DISPLAY_HEIGHT,
    HOME_DIAGNOSTICS_INDEX = 2,
    DIAGNOSTICS_FRAME_TIME_INDEX = 1,
    DIAGNOSTICS_FIRMWARE_INDEX = 2,
    MUSIC_ARTISTS_INDEX = 1,
    MUSIC_ALBUMS_INDEX = 3,
    MUSIC_FOLDERS_INDEX = 5,
    BJORK_POSITION = 3,
    HOME_SETTINGS_INDEX = 1,
    HOME_NOW_PLAYING_INDEX = 3,
    SETTINGS_REPEAT_INDEX = 1,
    SETTINGS_BLUETOOTH_INDEX = 2,
    SETTINGS_EQUALIZER_INDEX = 3,
    SETTINGS_SLEEP_INDEX = 4,
    SETTINGS_FIRST_GROUP_INDEX = 5,
    SOUND_GAIN_ROW = 0,
    SOUND_REPLAY_GAIN_ROW = 5,
    DISPLAY_THEME_ROW = 0,
    DISPLAY_ACCENT_ROW = 1,
    DISPLAY_HIGHLIGHT_ROW = 2,
    DISPLAY_BRIGHTNESS_ROW = 3,
    DISPLAY_TIMEOUT_ROW = 4,
    DISPLAY_ORIENTATION_ROW = 5,
    DISPLAY_STATUS_BAR_ROW = 8,
    DISPLAY_CLOCK_ROW = 9,
    LIBRARY_FOLDERS_ROW = 0,
    LIBRARY_RESCAN_ROW = 1,
    LIBRARY_START_ROW = 4,
    LIBRARY_FOLDER_VIEW_ROW = 8,
    LIBRARY_LYRICS_ROW = 9,
    BUTTONS_SWAP_ROW = 1,
    BUTTONS_POWER_ON_ROW = 3,
    SYSTEM_LANGUAGE_ROW = 0,
    SYSTEM_DATE_TIME_ROW = 1,
    SYSTEM_USB_PROMPT_ROW = 4,
    DAC_VOLUME_WINDOW_MS = 3000,
    MUSIC_COVER_FLOW_INDEX = 0,
    MUSIC_PLAYLISTS_INDEX = 7,
    COVER_CENTER_X = 160,
    COVER_CENTER_Y = 60,
    SETTLE_STEPS = 30,
    RED_COVER = 0xF800,
    BLUE_COVER = 0x001F,
    MUSIC_FAVORITES_INDEX = 8,
    DEFAULT_TIMEOUT_MS = 30000,
    SHORT_TIMEOUT_MS = 10000,
    IDLE_MS = 20000,
    DIAGNOSTICS_KEY_TEST_INDEX = 0,
    DIAGNOSTICS_CPU_CLOCK_INDEX = 3,
    DIAGNOSTICS_POWER_TAPS_INDEX = 10,
    DIAGNOSTICS_ACCEL_INDEX = 13,
    FIFTEEN_MINUTES_MS = 15 * 60 * 1000,
    GOODBYE_MS = 1000,
    SPLASH_FADE_MS = 300,
    SPLASH_MS = 500,
    HALF_BATTERY = 50
};

enum {
    TINTED_THEMES = 8
};

static ThemeColors tinted_colors[TINTED_THEMES];
static unsigned tinted_next;

static ThemePackage builtin_packages[TINTED_THEMES];

typedef struct StyledChoice {
    int theme;
    int accent;
    bool flat;
} StyledChoice;

static const ThemePackage *builtin_package(int theme, unsigned slot)
{
    ThemePackage *package = &builtin_packages[slot % TINTED_THEMES];
    *package = (ThemePackage){.colors = DEFAULT_THEME_DARK_COLORS, .boxes = THEME_STANDARD_BOXES};
    bool known = theme >= 0 && theme < BUILTIN_THEME_COUNT;
    return known && theme_package_decode(BUILTIN_THEMES[theme].bytes, BUILTIN_THEMES[theme].size,
                                         package)
               ? package
               : NULL;
}

static Theme styled_theme(bool portrait, StyledChoice choice)
{
    unsigned slot = tinted_next++;
    Theme theme = default_theme_for(portrait);
    default_theme_dress(&theme, builtin_package(choice.theme, slot),
                        (ThemeChoice){.accent = choice.accent, .flat = choice.flat},
                        &tinted_colors[slot % TINTED_THEMES]);
    return theme;
}

static Theme staged_theme(bool portrait, StyledChoice choice)
{
    unsigned slot = tinted_next++;
    Theme theme = default_theme_for(portrait);
    default_theme_stage(&theme, builtin_package(choice.theme, slot),
                        (ThemeChoice){.accent = choice.accent, .flat = choice.flat},
                        &tinted_colors[slot % TINTED_THEMES]);
    return theme;
}

static bool takes_accent(int theme)
{
    return default_theme_takes_accent(builtin_package(theme, tinted_next++));
}

static bool takes_highlight(int theme)
{
    return default_theme_takes_highlight(builtin_package(theme, tinted_next++));
}

static const char HELLS_BELLS_PATH[] = "/AC DC/Back In Black/1-01 - Hells Bells.flac";
static const char SHOOT_TO_THRILL_PATH[] = "/AC DC/Back In Black/1-02 - Shoot to Thrill.flac";
static const char SHOOTS_PATH[] = "/acloudyskye/This Won't Be The Last Time/01 - Shoots.flac";

static uint32_t now_ms;

static bool home_has_shuffle;

static void launch(void)
{
    uint32_t size = 0;
    home_has_shuffle = hal_storage_card_ready() &&
                       fake_hal_file_bytes("/.echo/library.db", &size) != NULL && size > 0;
    app_start();
}

static void start_app(void)
{
    fake_hal_reset();
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
}

static void start_app_with_library(void)
{
    uint32_t size = 0;
    uint32_t covers_size = 0;
    const uint8_t *bytes = fixture_bytes(&size);
    const uint8_t *covers = fixture_covers_bytes(&covers_size);
    fake_hal_reset();
    fake_hal_add_file("/.echo/library.db", bytes, size);
    fake_hal_add_file("/.echo/covers.bin", covers, covers_size);
    fake_hal_add_file("/.echo/build.tmp", NULL, 16 * 1024 * 1024);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
}

static void step(void)
{
    fake_hal_set_milliseconds(now_ms);
    app_step();
}

static void tap(Key key)
{
    fake_hal_queue_transition(key, true, now_ms);
    fake_hal_queue_transition(key, false, now_ms + KEY_HOLD_MS);
    now_ms += KEY_HOLD_MS + 10;
    step();
}

static void hold_for(Key key, uint32_t duration_ms)
{
    fake_hal_queue_transition(key, true, now_ms);
    now_ms += duration_ms;
    step();
    fake_hal_queue_transition(key, false, now_ms);
    now_ms += 10;
    step();
}

static void hold(Key key)
{
    hold_for(key, 1000);
}

static void hold_power(void)
{
    hold_for(KEY_POWER, 2000);
}

static void hold_back(void)
{
    hold(KEY_BACK);
}

static void wait_ms(uint32_t duration_ms)
{
    now_ms += duration_ms;
    step();
}

static void restart_app(void)
{
    now_ms += 10;
    fake_hal_set_milliseconds(now_ms);
    launch();
}

static void move_down(int times)
{
    for (int count = 0; count < times; count++) {
        tap(KEY_VOLUME_UP);
    }
}

static void move_up(int times)
{
    for (int count = 0; count < times; count++) {
        tap(KEY_VOLUME_DOWN);
    }
}

static void move_past_shuffle_all(void)
{
    if (home_has_shuffle) {
        home_has_shuffle = false;
        move_down(1);
    }
}

static bool title_is(const char *expected)
{
    return strcmp(expected, app_screen_title()) == 0;
}

static bool overlay_visible(void)
{
    Rect area = frame_overlay_area(&DEFAULT_THEME);
    return fake_hal_pixel(area.x, area.y) == frame_overlay_background();
}

static void audio_gets_a_turn_after_every_strip(void)
{
    start_app();
    int before = fake_hal_audio_service_count();
    step();
    CHECK(fake_hal_audio_service_count() - before >= HAL_DISPLAY_HEIGHT / 34 + 1);
}

static void bluetooth_gets_a_turn_after_every_strip(void)
{
    start_app();
    int before = fake_hal_bluetooth_service_count();
    step();
    CHECK(fake_hal_bluetooth_service_count() - before >= HAL_DISPLAY_HEIGHT / 34 + 1);
}

static void a_step_writes_one_full_frame_and_presents_it(void)
{
    start_app();
    step();
    CHECK_EQUAL(FULL_FRAME_PIXELS, fake_hal_pixels_written());
    CHECK_EQUAL(1, fake_hal_present_count());
}

static void the_home_menu_is_the_root(void)
{
    start_app();
    step();
    CHECK(title_is("EchoPod"));
    CHECK_EQUAL(1, app_screen_depth());
}

static void selecting_music_opens_the_music_menu(void)
{
    start_app();
    tap(KEY_PLAY);
    CHECK(title_is("Music"));
    CHECK_EQUAL(2, app_screen_depth());
}

static void back_returns_to_the_previous_screen(void)
{
    start_app();
    tap(KEY_PLAY);
    tap(KEY_BACK);
    CHECK(title_is("EchoPod"));
}

static void a_long_back_returns_home_from_deep_screens(void)
{
    start_app();
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    CHECK_EQUAL(3, app_screen_depth());
    hold_back();
    CHECK_EQUAL(1, app_screen_depth());
}

static void the_frame_overlay_is_off_until_enabled_in_diagnostics(void)
{
    start_app();
    step();
    CHECK(!overlay_visible());
    move_past_shuffle_all();
    move_down(HOME_DIAGNOSTICS_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Diagnostics"));
    move_down(DIAGNOSTICS_FRAME_TIME_INDEX);
    tap(KEY_PLAY);
    CHECK(overlay_visible());
}

static void the_frame_overlay_splits_the_frame_time(void)
{
    char text[FRAME_OVERLAY_TEXT_CAPACITY];
    FrameBreakdown breakdown = {
        .total_us = 190400, .update_us = 12000, .draw_us = 119600, .send_us = 58200};
    frame_overlay_format(breakdown, text, sizeof text);
    CHECK(strcmp("190 u12 d120 s58", text) == 0);
}

static void the_frame_overlay_splits_the_drawing(void)
{
    char text[FRAME_OVERLAY_TEXT_CAPACITY];
    uint32_t parts[DRAW_PART_COUNT] = {[DRAW_PART_COVERS] = 9400, [DRAW_PART_REFLECTIONS] = 3100,
                                       [DRAW_PART_TEXT] = 2000,   [DRAW_PART_BACKDROP] = 600,
                                       [DRAW_PART_BOXES] = 4200,  [DRAW_PART_SHAPES] = 7600,
                                       [DRAW_PART_HASH] = 1500,   [DRAW_PART_AUDIO] = 0};
    frame_overlay_format_parts(parts, 0, text, sizeof text);
    CHECK(strcmp("c9 r3 t2 b1", text) == 0);
    frame_overlay_format_parts(parts, DRAW_PART_COUNT / 2, text, sizeof text);
    CHECK(strcmp("x4 g8 h2 a0", text) == 0);
}

static void the_frame_overlay_shows_the_audio_numbers(void)
{
    char text[FRAME_OVERLAY_TEXT_CAPACITY];
    HalAudioStats stats = {.buffered_ms = 340,
                           .underruns = 2,
                           .output_underruns = 7,
                           .core1_load = 83,
                           .decode_total_us = 100000,
                           .busy_us = 640000,
                           .elapsed_us = 1000000};
    frame_overlay_format_audio(stats, text, sizeof text);
    CHECK(strcmp("b340 x2 o7 L64% c83%", text) == 0);
}

static void the_frame_overlay_shows_average_and_longest_block_times(void)
{
    char text[FRAME_OVERLAY_TEXT_CAPACITY];
    HalAudioStats stats = {.blocks = 4,
                           .decode_total_us = 92000,
                           .decode_max_us = 38400,
                           .read_total_us = 20000,
                           .read_max_us = 11600};
    frame_overlay_format_block_times(stats, text, sizeof text);
    CHECK(strcmp("d23/38 c5/12", text) == 0);
}

static void the_frame_overlay_shows_zero_before_any_block(void)
{
    char text[FRAME_OVERLAY_TEXT_CAPACITY];
    frame_overlay_format_block_times((HalAudioStats){0}, text, sizeof text);
    CHECK(strcmp("d0/0 c0/0", text) == 0);
    frame_overlay_format_audio((HalAudioStats){0}, text, sizeof text);
    CHECK(strcmp("b0 x0 o0 L0% c0%", text) == 0);
}

static void open_music_entry(int index)
{
    move_past_shuffle_all();
    tap(KEY_PLAY);
    move_down(index);
    tap(KEY_PLAY);
}

static bool columns_have_ink(int row, int first, int last)
{
    int top = DEFAULT_THEME.metrics.header_height + row * DEFAULT_THEME.metrics.row_height;
    for (int y = top; y < top + DEFAULT_THEME.metrics.row_height; y++) {
        for (int x = first; x < last; x++) {
            if (fake_hal_pixel(x, y) != DEFAULT_THEME.colors->background) {
                return true;
            }
        }
    }
    return false;
}

static bool row_shows_a_chevron(int row)
{
    int right = HAL_DISPLAY_WIDTH - DEFAULT_THEME.metrics.padding;
    int chevron = text_width(DEFAULT_THEME.fonts.title, "\xE2\x80\xBA");
    int gap = DEFAULT_THEME.metrics.detail_gap;
    return columns_have_ink(row, right - chevron, right) &&
           !columns_have_ink(row, right - chevron - gap, right - chevron);
}

static void album_rows_show_a_chevron_and_track_rows_do_not(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_ALBUMS_INDEX);
    wait_ms(SLIDE_DURATION_MS);
    CHECK(row_shows_a_chevron(1));
    tap(KEY_PLAY);
    wait_ms(SLIDE_DURATION_MS);
    CHECK(!row_shows_a_chevron(1));
}

static void albums_open_from_the_library(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_ALBUMS_INDEX);
    CHECK(title_is("Albums"));
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
    CHECK_EQUAL(4, app_screen_depth());
}

static void an_artist_leads_to_their_albums(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_ARTISTS_INDEX);
    move_down(BJORK_POSITION);
    tap(KEY_PLAY);
    CHECK(title_is("Björk"));
    tap(KEY_PLAY);
    CHECK(title_is("Homogenic"));
}

static void back_returns_to_the_previous_list(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_ALBUMS_INDEX);
    tap(KEY_PLAY);
    tap(KEY_BACK);
    CHECK(title_is("Albums"));
}

static void folders_can_be_browsed_down_to_an_album(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_FOLDERS_INDEX);
    CHECK(title_is("Folders"));
    tap(KEY_PLAY);
    CHECK(title_is("AC DC"));
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
    CHECK_EQUAL(5, app_screen_depth());
}

static void without_a_library_the_lists_explain_what_is_missing(void)
{
    start_app();
    open_music_entry(MUSIC_ARTISTS_INDEX);
    CHECK(title_is("No library"));
}

static bool playing_path_is(const char *expected)
{
    return strcmp(expected, fake_hal_audio_playing_path()) == 0;
}

static void play_first_album_track(void)
{
    open_music_entry(MUSIC_ALBUMS_INDEX);
    tap(KEY_PLAY);
    tap(KEY_PLAY);
}

static void selecting_a_track_plays_it_and_shows_now_playing(void)
{
    start_app_with_library();
    play_first_album_track();
    CHECK(title_is("Now Playing"));
    CHECK(playing_path_is(HELLS_BELLS_PATH));
}

static void now_playing_keys_control_the_player(void)
{
    start_app_with_library();
    play_first_album_track();
    uint8_t volume = fake_hal_audio_volume();
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(volume + 1, fake_hal_audio_volume());
    tap(KEY_PLAY);
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    hold(KEY_VOLUME_UP);
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    CHECK(playing_path_is(HELLS_BELLS_PATH));
    tap(KEY_PLAY);
    CHECK(playing_path_is(SHOOT_TO_THRILL_PATH));
    CHECK_EQUAL(volume + 1, fake_hal_audio_volume());
    hold(KEY_VOLUME_DOWN);
    CHECK(playing_path_is(HELLS_BELLS_PATH));
}

static void a_folder_listing_starts_with_shuffle_all(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_FOLDERS_INDEX);
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
    move_up(1);
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
    bool started_hells_bells = playing_path_is(HELLS_BELLS_PATH);
    CHECK(started_hells_bells || playing_path_is(SHOOT_TO_THRILL_PATH));
    hold(KEY_VOLUME_UP);
    if (started_hells_bells) {
        CHECK(playing_path_is(SHOOT_TO_THRILL_PATH));
    } else {
        CHECK(playing_path_is(HELLS_BELLS_PATH));
    }
}

static void lists_still_move_as_soon_as_a_volume_key_goes_down(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_BACK);
    tap(KEY_BACK);
    CHECK(title_is("Albums"));
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now_ms);
    now_ms += 10;
    step();
    tap(KEY_PLAY);
    CHECK(!title_is("Back In Black"));
}

enum {
    HOME_ART_CYCLE_MS = 5000
};

static uint16_t home_art_probe(void)
{
    return fake_hal_pixel(HAL_DISPLAY_WIDTH - 72, 88);
}

static void home_art_shows_a_library_cover_when_idle(void)
{
    start_app_with_library();
    step();
    step();
    CHECK_EQUAL(RED_COVER, home_art_probe());
}

static void home_art_moves_on_and_skips_albums_without_a_cover(void)
{
    start_app_with_library();
    step();
    wait_ms(HOME_ART_CYCLE_MS);
    step();
    CHECK_EQUAL(BLUE_COVER, home_art_probe());
}

static void home_art_keeps_the_playing_album(void)
{
    start_app_with_library();
    play_first_album_track();
    hold_back();
    wait_ms(SLIDE_DURATION_MS);
    for (int cycle = 0; cycle < 3; cycle++) {
        wait_ms(HOME_ART_CYCLE_MS);
    }
    step();
    CHECK(title_is("EchoPod"));
    CHECK_EQUAL(RED_COVER, home_art_probe());
}

static void the_home_menu_shows_now_playing_last_once_a_track_is_loaded(void)
{
    start_app_with_library();
    play_first_album_track();
    hold_back();
    CHECK(title_is("EchoPod"));
    move_past_shuffle_all();
    move_down(HOME_NOW_PLAYING_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
}

static void the_home_menu_hides_now_playing_with_nothing_loaded(void)
{
    start_app_with_library();
    move_past_shuffle_all();
    move_down(HOME_NOW_PLAYING_INDEX + 1);
    tap(KEY_PLAY);
    CHECK(title_is("Music"));
}

static void open_top_setting(int index)
{
    move_past_shuffle_all();
    move_down(HOME_SETTINGS_INDEX);
    tap(KEY_PLAY);
    move_down(index);
    tap(KEY_PLAY);
}

static void open_setting(SettingsGroup group, int row)
{
    open_top_setting(SETTINGS_FIRST_GROUP_INDEX + (int)group);
    move_down(row);
    tap(KEY_PLAY);
}

static void settings_choose_shuffle_and_repeat(void)
{
    start_app_with_library();
    open_top_setting(0);
    CHECK(title_is("Shuffle"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Settings"));
    CHECK_EQUAL(SHUFFLE_SONGS, app_player_status().shuffle);
    move_down(SETTINGS_REPEAT_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Repeat"));
    move_down(2);
    tap(KEY_PLAY);
    CHECK_EQUAL(REPEAT_ALL, app_player_status().repeat);
}

static bool saved_settings(Settings *settings)
{
    uint32_t size = 0;
    const uint8_t *bytes = fake_hal_file_bytes(SETTINGS_STORE_PATH, &size);
    return bytes != NULL && settings_decode(bytes, size, settings);
}

static void brightness_is_applied_and_saved(void)
{
    start_app_with_library();
    CHECK_EQUAL(settings_defaults().brightness, fake_hal_display_brightness());
    open_setting(SETTINGS_DISPLAY, DISPLAY_BRIGHTNESS_ROW);
    CHECK(title_is("Brightness"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK_EQUAL(settings_defaults().brightness + 1, fake_hal_display_brightness());
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(settings_defaults().brightness + 1, settings.brightness);
}

static void the_equalizer_opens_from_settings_and_is_applied(void)
{
    start_app_with_library();
    CHECK_EQUAL(0, fake_hal_equalizer().band_count);
    open_top_setting(SETTINGS_EQUALIZER_INDEX);
    CHECK(title_is("Equalizer"));
    move_down(2);
    CHECK_EQUAL(2, fake_hal_equalizer().band_count);
    tap(KEY_BACK);
    CHECK(title_is("Settings"));
}

static void gain_is_applied(void)
{
    start_app_with_library();
    open_setting(SETTINGS_SOUND, SOUND_GAIN_ROW);
    move_down(1);
    tap(KEY_PLAY);
    CHECK_EQUAL(HAL_AUDIO_GAIN_HIGH, fake_hal_audio_gain());
}

static void saved_settings_are_restored_at_start(void)
{
    start_app_with_library();
    open_setting(SETTINGS_DISPLAY, DISPLAY_BRIGHTNESS_ROW);
    move_down(2);
    tap(KEY_PLAY);
    restart_app();
    CHECK_EQUAL(settings_defaults().brightness + 2, fake_hal_display_brightness());
}

static Orientation swapping_portrait(void)
{
    return rocker_swapped_in(ORIENTATION_PORTRAIT) ? ORIENTATION_PORTRAIT
                                                   : ORIENTATION_PORTRAIT_FLIPPED;
}

static void choose_orientation(Orientation orientation)
{
    open_setting(SETTINGS_DISPLAY, DISPLAY_ORIENTATION_ROW);
    CHECK(title_is("Orientation"));
    move_down((int)orientation);
    tap(KEY_PLAY);
    CHECK(title_is("Display"));
}

static void the_orientation_setting_is_saved(void)
{
    start_app_with_library();
    choose_orientation(ORIENTATION_PORTRAIT_FLIPPED);
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(ORIENTATION_PORTRAIT_FLIPPED, settings.orientation);
}

static void a_swapping_portrait_turns_the_rocker_around_in_lists(void)
{
    start_app_with_library();
    choose_orientation(swapping_portrait());
    tap(KEY_VOLUME_UP);
    tap(KEY_PLAY);
    CHECK(title_is("Screen timeout"));
    tap(KEY_BACK);
    tap(KEY_VOLUME_DOWN);
    tap(KEY_VOLUME_DOWN);
    tap(KEY_PLAY);
    CHECK(title_is("Animations"));
}

static void the_other_portrait_and_landscape_keep_the_rocker(void)
{
    start_app_with_library();
    Orientation keeping = swapping_portrait() == ORIENTATION_PORTRAIT ? ORIENTATION_PORTRAIT_FLIPPED
                                                                      : ORIENTATION_PORTRAIT;
    choose_orientation(keeping);
    tap(KEY_VOLUME_UP);
    tap(KEY_PLAY);
    CHECK(title_is("Animations"));
}

static void dac_press(Key key, uint32_t held_ms)
{
    fake_hal_queue_transition(key, true, now_ms);
    now_ms += held_ms;
    fake_hal_set_milliseconds(now_ms);
}

static void dac_release(Key key)
{
    fake_hal_queue_transition(key, false, now_ms);
    now_ms += 10;
    fake_hal_set_milliseconds(now_ms);
}

static AppDacKey dac_tap(Key key)
{
    dac_press(key, KEY_HOLD_MS);
    dac_release(key);
    return app_dac_next_key();
}

static void dac_keys_follow_the_swap_setting(void)
{
    start_app_with_library();
    app_dac_keys_start();
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, dac_tap(KEY_VOLUME_UP));
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, dac_tap(KEY_VOLUME_DOWN));
    CHECK_EQUAL(APP_DAC_KEY_NONE, app_dac_next_key());
    app_dac_keys_stop();
    open_setting(SETTINGS_BUTTONS, BUTTONS_SWAP_ROW);
    CHECK(title_is("Swap volume buttons"));
    move_down(1);
    tap(KEY_PLAY);
    app_dac_keys_start();
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, dac_tap(KEY_VOLUME_UP));
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, dac_tap(KEY_VOLUME_DOWN));
    app_dac_keys_stop();
}

static void choose_swap(int volume_keys)
{
    open_setting(SETTINGS_BUTTONS, BUTTONS_SWAP_ROW);
    CHECK(title_is("Swap volume buttons"));
    move_down(volume_keys);
    tap(KEY_PLAY);
}

static void volume_only_swaps_the_volume_and_keeps_the_lists(void)
{
    start_app_with_library();
    choose_swap(VOLUME_KEYS_VOLUME_ONLY);
    app_dac_keys_start();
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, dac_tap(KEY_VOLUME_UP));
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, dac_tap(KEY_VOLUME_DOWN));
    app_dac_keys_stop();
    tap(KEY_VOLUME_UP);
    tap(KEY_PLAY);
    CHECK(title_is("Menu button"));
}

static void lists_only_swaps_the_lists_and_keeps_the_volume(void)
{
    start_app_with_library();
    choose_swap(VOLUME_KEYS_LISTS_ONLY);
    app_dac_keys_start();
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, dac_tap(KEY_VOLUME_UP));
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, dac_tap(KEY_VOLUME_DOWN));
    app_dac_keys_stop();
    tap(KEY_VOLUME_UP);
    tap(KEY_PLAY);
    CHECK(title_is("Volume buttons"));
}

static void volume_only_in_a_swapping_portrait_raises_the_volume_from_the_top(void)
{
    start_app_with_library();
    choose_swap(VOLUME_KEYS_VOLUME_ONLY);
    restart_app();
    choose_orientation(swapping_portrait());
    app_dac_keys_start();
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, dac_tap(KEY_VOLUME_UP));
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, dac_tap(KEY_VOLUME_DOWN));
    app_dac_keys_stop();
    tap(KEY_VOLUME_DOWN);
    tap(KEY_PLAY);
    CHECK(title_is("Animations"));
}

static void dac_keys_turn_around_in_a_swapping_portrait(void)
{
    start_app_with_library();
    choose_orientation(swapping_portrait());
    app_dac_keys_start();
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_DOWN, dac_tap(KEY_VOLUME_UP));
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, dac_tap(KEY_VOLUME_DOWN));
    app_dac_keys_stop();
}

static void dac_power_tap_toggles_the_screen_and_a_hold_does_nothing(void)
{
    start_app_with_library();
    CHECK_EQUAL(settings_screen_timeout_ms(
                    &(Settings){.screen_timeout = settings_defaults().screen_timeout}),
                app_dac_keys_start());
    CHECK_EQUAL(APP_DAC_KEY_SCREEN, dac_tap(KEY_POWER));
    dac_press(KEY_POWER, 2500);
    CHECK_EQUAL(APP_DAC_KEY_NONE, app_dac_next_key());
    dac_release(KEY_POWER);
    CHECK_EQUAL(APP_DAC_KEY_NONE, app_dac_next_key());
    app_dac_keys_stop();
}

static void dac_keys_skip_on_a_held_rocker_and_play_pause_on_play(void)
{
    start_app_with_library();
    app_dac_keys_start();
    dac_press(KEY_VOLUME_UP, 1000);
    CHECK_EQUAL(APP_DAC_KEY_NEXT, app_dac_next_key());
    dac_release(KEY_VOLUME_UP);
    CHECK_EQUAL(APP_DAC_KEY_NONE, app_dac_next_key());
    dac_press(KEY_VOLUME_DOWN, 1000);
    CHECK_EQUAL(APP_DAC_KEY_PREVIOUS, app_dac_next_key());
    dac_release(KEY_VOLUME_DOWN);
    CHECK_EQUAL(APP_DAC_KEY_PLAY_PAUSE, dac_tap(KEY_PLAY));
    CHECK_EQUAL(APP_DAC_KEY_NONE, dac_tap(KEY_MENU));
    app_dac_keys_stop();
}

static void dac_keys_keep_changing_the_volume_when_held_right_after_a_tap(void)
{
    start_app_with_library();
    app_dac_keys_start();
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, dac_tap(KEY_VOLUME_UP));
    dac_press(KEY_VOLUME_UP, 1000);
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, app_dac_next_key());
    now_ms += 120;
    fake_hal_set_milliseconds(now_ms);
    CHECK_EQUAL(APP_DAC_KEY_VOLUME_UP, app_dac_next_key());
    dac_release(KEY_VOLUME_UP);
    now_ms += DAC_VOLUME_WINDOW_MS;
    fake_hal_set_milliseconds(now_ms);
    dac_press(KEY_VOLUME_UP, 1000);
    CHECK_EQUAL(APP_DAC_KEY_NEXT, app_dac_next_key());
    dac_release(KEY_VOLUME_UP);
    app_dac_keys_stop();
}

static void dac_keys_leave_on_a_long_back_press_and_then_serve_the_screens_again(void)
{
    start_app_with_library();
    app_dac_keys_start();
    CHECK_EQUAL(APP_DAC_KEY_NONE, dac_tap(KEY_BACK));
    dac_press(KEY_BACK, 1000);
    CHECK_EQUAL(APP_DAC_KEY_LEAVE, app_dac_next_key());
    dac_release(KEY_BACK);
    app_dac_keys_stop();
    open_top_setting(0);
    CHECK(title_is("Shuffle"));
}

static const StringId USB_PROMPT_OPTIONS[] = {STR_SETTINGS_STORAGE, STR_SETTINGS_DAC, STR_OFF};

static void a_usb_choice_is_picked_with_play(void)
{
    start_app_with_library();
    app_choice_show("Computer found", USB_PROMPT_OPTIONS, 3, 1);
    CHECK_EQUAL(-1, app_choice_step());
    int presents = fake_hal_present_count();
    dac_press(KEY_VOLUME_UP, KEY_HOLD_MS);
    dac_release(KEY_VOLUME_UP);
    CHECK_EQUAL(-1, app_choice_step());
    CHECK(fake_hal_present_count() > presents);
    dac_press(KEY_PLAY, KEY_HOLD_MS);
    CHECK_EQUAL(2, app_choice_step());
    dac_release(KEY_PLAY);
    CHECK_EQUAL(2, app_choice_step());
    app_choice_close();
    open_top_setting(0);
    CHECK(title_is("Shuffle"));
}

static void a_dismissed_usb_choice_keeps_the_saved_one(void)
{
    start_app_with_library();
    app_choice_show("Computer found", USB_PROMPT_OPTIONS, 3, 1);
    dac_press(KEY_BACK, KEY_HOLD_MS);
    dac_release(KEY_BACK);
    CHECK_EQUAL(1, app_choice_step());
    app_choice_close();
}

static void the_usb_choice_lights_the_screen_and_keeps_the_audio_served(void)
{
    start_app_with_library();
    wait_ms(DEFAULT_TIMEOUT_MS + 1000);
    CHECK(!fake_hal_display_on());
    int before = fake_hal_audio_service_count();
    app_choice_show("Computer found", USB_PROMPT_OPTIONS, 3, 0);
    app_choice_step();
    CHECK(fake_hal_display_on());
    CHECK(fake_hal_audio_service_count() > before);
    app_choice_close();
}

static void the_last_setting_asks_whether_to_prompt_on_usb(void)
{
    start_app_with_library();
    CHECK(fake_hal_usb_prompt());
    open_setting(SETTINGS_SYSTEM, SYSTEM_USB_PROMPT_ROW);
    CHECK(title_is("Ask when connected"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("System"));
    CHECK(!fake_hal_usb_prompt());
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(USB_PROMPT_OFF, settings.options[OPTION_USB_PROMPT]);
    restart_app();
    CHECK(!fake_hal_usb_prompt());
}

static bool drew_the_bottom_of_a_portrait_screen(void)
{
    return fake_hal_pixel(HAL_DISPLAY_SHORT_SIDE / 2, HAL_DISPLAY_LONG_SIDE - 4) ==
           DEFAULT_THEME.colors->background;
}

static void choosing_portrait_turns_the_screen(void)
{
    start_app_with_library();
    CHECK_EQUAL(HAL_DISPLAY_LANDSCAPE, fake_hal_display_rotation());
    choose_orientation(ORIENTATION_PORTRAIT);
    step();
    CHECK_EQUAL(HAL_DISPLAY_PORTRAIT, fake_hal_display_rotation());
    CHECK(drew_the_bottom_of_a_portrait_screen());
}

static void the_flipped_portrait_turns_the_panel_the_other_way(void)
{
    start_app_with_library();
    choose_orientation(ORIENTATION_PORTRAIT_FLIPPED);
    step();
    CHECK_EQUAL(HAL_DISPLAY_PORTRAIT_FLIPPED, fake_hal_display_rotation());
}

static void the_screen_starts_in_the_saved_orientation(void)
{
    start_app_with_library();
    choose_orientation(ORIENTATION_PORTRAIT);
    restart_app();
    step();
    CHECK_EQUAL(HAL_DISPLAY_PORTRAIT, fake_hal_display_rotation());
    CHECK(drew_the_bottom_of_a_portrait_screen());
}

static bool toast_is(const char *expected);

static void the_chosen_language_is_loaded_when_the_app_starts_again(void)
{
    start_app_with_library();
    open_setting(SETTINGS_SYSTEM, SYSTEM_LANGUAGE_ROW);
    CHECK(title_is("Language"));
    move_down((int)LANGUAGE_GERMAN);
    tap(KEY_PLAY);
    CHECK(toast_is("Restart to apply"));
    restart_app();
    CHECK_EQUAL(LANGUAGE_GERMAN, fake_hal_language_requested());
}

static void english_is_requested_before_the_saved_language_is_known(void)
{
    start_app_with_library();
    restart_app();
    CHECK_EQUAL(LANGUAGE_ENGLISH, fake_hal_language_requested());
}

static void choosing_landscape_again_turns_the_screen_back(void)
{
    start_app_with_library();
    Orientation keeping = swapping_portrait() == ORIENTATION_PORTRAIT ? ORIENTATION_PORTRAIT_FLIPPED
                                                                      : ORIENTATION_PORTRAIT;
    choose_orientation(keeping);
    step();
    tap(KEY_PLAY);
    CHECK(title_is("Orientation"));
    move_up((int)keeping);
    tap(KEY_PLAY);
    step();
    CHECK_EQUAL(HAL_DISPLAY_LANDSCAPE, fake_hal_display_rotation());
    CHECK(title_is("Display"));
}

static void the_rocker_stays_turned_around_after_a_restart(void)
{
    start_app_with_library();
    choose_orientation(swapping_portrait());
    restart_app();
    tap(KEY_VOLUME_DOWN);
    tap(KEY_VOLUME_DOWN);
    tap(KEY_PLAY);
    CHECK(title_is("Settings"));
}

static uint16_t scrollbar_probe(void)
{
    return fake_hal_pixel(HAL_DISPLAY_WIDTH - DEFAULT_THEME.metrics.scrollbar_inset - 1, 40);
}

static void a_new_screen_slides_in_from_the_right(void)
{
    start_app();
    step();
    tap(KEY_PLAY);
    CHECK(title_is("Music"));
    CHECK(scrollbar_probe() != DEFAULT_THEME.colors->scrollbar_thumb);
    wait_ms(SLIDE_DURATION_MS / 2);
    CHECK(scrollbar_probe() != DEFAULT_THEME.colors->scrollbar_thumb);
    wait_ms(SLIDE_DURATION_MS / 2);
    CHECK_EQUAL(DEFAULT_THEME.colors->scrollbar_thumb, scrollbar_probe());
}

static void going_back_slides_the_screen_out_to_the_right(void)
{
    start_app();
    step();
    tap(KEY_PLAY);
    wait_ms(SLIDE_DURATION_MS);
    tap(KEY_BACK);
    CHECK(title_is("EchoPod"));
    CHECK_EQUAL(DEFAULT_THEME.colors->scrollbar_thumb, scrollbar_probe());
    wait_ms(SLIDE_DURATION_MS);
    CHECK(scrollbar_probe() != DEFAULT_THEME.colors->scrollbar_thumb);
}

static void waking_draws_a_frame_before_the_backlight_comes_on(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_POWER);
    CHECK(!fake_hal_display_on());
    int presents = fake_hal_present_count();
    tap(KEY_POWER);
    CHECK(fake_hal_display_on());
    CHECK(fake_hal_presents_at_power_on() > presents);
}

static void the_clock_never_changes_with_the_screen_while_audio_is_up(void)
{
    start_app_with_library();
    play_first_album_track();
    step();
    CHECK_EQUAL(200, hal_system_clock_mhz());
    tap(KEY_POWER);
    CHECK(!fake_hal_display_on());
    CHECK_EQUAL(200, hal_system_clock_mhz());
    tap(KEY_POWER);
    CHECK_EQUAL(200, hal_system_clock_mhz());
}

static void with_the_screen_off_the_cpu_drops_to_96_mhz_once_audio_is_down(void)
{
    start_app_with_library();
    tap(KEY_POWER);
    CHECK_EQUAL(96, hal_system_clock_mhz());
    tap(KEY_POWER);
    CHECK_EQUAL(200, hal_system_clock_mhz());
    play_first_album_track();
    tap(KEY_POWER);
    CHECK_EQUAL(200, hal_system_clock_mhz());
    fake_hal_audio_set_idle(true);
    step();
    CHECK_EQUAL(96, hal_system_clock_mhz());
    fake_hal_audio_set_idle(false);
    tap(KEY_POWER);
    CHECK_EQUAL(96, hal_system_clock_mhz());
}

static void the_audio_may_slow_the_clock_only_while_the_screen_is_off(void)
{
    start_app_with_library();
    CHECK(!fake_hal_slow_clock_allowed());
    play_first_album_track();
    tap(KEY_POWER);
    CHECK(fake_hal_slow_clock_allowed());
    tap(KEY_POWER);
    CHECK(!fake_hal_slow_clock_allowed());
}

static void the_player_turns_itself_off_after_five_idle_minutes_on_battery(void)
{
    start_app_with_library();
    wait_ms(5 * 60000 - 1000);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    wait_ms(1000);
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(1, fake_hal_power_off_count());
}

static void playing_or_usb_power_keeps_the_player_on(void)
{
    start_app_with_library();
    play_first_album_track();
    for (int minute = 0; minute < 12; minute++) {
        wait_ms(60000);
    }
    CHECK_EQUAL(0, fake_hal_power_off_count());
    tap(KEY_PLAY);
    fake_hal_set_battery(
        (HalBattery){.known = true, .percent = 80, .millivolts = 3900, .usb_power = true});
    for (int minute = 0; minute < 12; minute++) {
        wait_ms(60000);
    }
    CHECK_EQUAL(0, fake_hal_power_off_count());
}

static void the_screen_turns_off_after_the_timeout(void)
{
    start_app();
    step();
    CHECK(fake_hal_display_on());
    wait_ms(DEFAULT_TIMEOUT_MS);
    CHECK(!fake_hal_display_on());
    int presents = fake_hal_present_count();
    step();
    CHECK_EQUAL(presents, fake_hal_present_count());
}

static void after_a_timeout_volume_changes_without_waking(void)
{
    start_app_with_library();
    play_first_album_track();
    uint8_t volume = app_player_status().volume;
    wait_ms(DEFAULT_TIMEOUT_MS);
    CHECK(!fake_hal_display_on());
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    CHECK(!fake_hal_display_on());
}

static void the_timeout_setting_is_used(void)
{
    start_app();
    open_setting(SETTINGS_DISPLAY, DISPLAY_TIMEOUT_ROW);
    CHECK(title_is("Screen timeout"));
    move_up(2);
    tap(KEY_PLAY);
    wait_ms(SHORT_TIMEOUT_MS);
    CHECK(!fake_hal_display_on());
}

static void with_the_screen_off_media_keys_keep_working(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_BACK);
    CHECK(!title_is("Now Playing"));
    tap(KEY_POWER);
    CHECK(!fake_hal_display_on());
    uint8_t volume = app_player_status().volume;
    tap(KEY_VOLUME_UP);
    CHECK_EQUAL(volume + 1, app_player_status().volume);
    tap(KEY_PLAY);
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
    tap(KEY_PLAY);
    CHECK_EQUAL(PLAYER_PLAYING, app_player_status().state);
    hold(KEY_VOLUME_UP);
    CHECK(playing_path_is(SHOOT_TO_THRILL_PATH));
    const char *title = app_screen_title();
    tap(KEY_MENU);
    tap(KEY_BACK);
    CHECK(title_is(title));
    CHECK(!fake_hal_display_on());
    tap(KEY_POWER);
    CHECK(fake_hal_display_on());
}

static void holding_power_saves_and_turns_the_player_off(void)
{
    start_app_with_library();
    play_first_album_track();
    int writes = fake_hal_write_count();
    hold_power();
    CHECK(fake_hal_write_count() > writes);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    CHECK(fake_hal_display_on());
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(1, fake_hal_power_off_count());
    CHECK(!fake_hal_display_on());
    tap(KEY_PLAY);
    CHECK_EQUAL(1, fake_hal_power_off_count());
}

static void a_one_second_power_hold_only_turns_the_screen_off(void)
{
    start_app_with_library();
    play_first_album_track();
    hold_for(KEY_POWER, 1000);
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    CHECK(!fake_hal_display_on());
}

static void a_slightly_long_press_wakes_the_screen_without_switching_off(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_POWER);
    CHECK(!fake_hal_display_on());
    hold_for(KEY_POWER, 1000);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    CHECK(fake_hal_display_on());
}

static void a_volume_hold_under_a_second_changes_the_volume(void)
{
    start_app_with_library();
    play_first_album_track();
    uint8_t volume = fake_hal_audio_volume();
    hold_for(KEY_VOLUME_UP, 800);
    CHECK_EQUAL(volume + 1, fake_hal_audio_volume());
    CHECK(playing_path_is(HELLS_BELLS_PATH));
}

static void keys_are_ignored_while_saying_goodbye(void)
{
    start_app_with_library();
    hold_power();
    const char *title = app_screen_title();
    tap(KEY_PLAY);
    CHECK(title_is(title));
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(1, fake_hal_power_off_count());
}

static void the_splash_ignores_keys_until_it_ends(void)
{
    start_app();
    app_show_splash();
    step();
    tap(KEY_PLAY);
    CHECK(title_is("EchoPod"));
    wait_ms(SPLASH_MS);
    tap(KEY_PLAY);
    CHECK(title_is("Music"));
}

static void the_splash_draws_over_the_home_screen(void)
{
    start_app();
    app_show_splash();
    wait_ms(SPLASH_FADE_MS);
    Rect content = theme_content_area(&DEFAULT_THEME);
    CHECK_EQUAL(DEFAULT_THEME.colors->background, fake_hal_pixel(content.x + 2, content.y + 4));
}

static bool toast_is(const char *expected)
{
    return app_toast_text() != NULL && strcmp(expected, app_toast_text()) == 0;
}

static void start_without_a_card(void)
{
    fake_hal_reset();
    fake_hal_set_card_missing(true);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
}

static void without_a_card_the_lists_ask_for_one(void)
{
    start_without_a_card();
    open_music_entry(MUSIC_ARTISTS_INDEX);
    CHECK(title_is("No microSD card"));
}

static void without_a_card_a_setting_change_asks_for_one(void)
{
    start_without_a_card();
    open_setting(SETTINGS_LIBRARY, LIBRARY_LYRICS_ROW);
    move_down(1);
    tap(KEY_PLAY);
    CHECK(toast_is("Insert a microSD card to save settings"));
}

static void a_refused_track_says_why_it_was_skipped(void)
{
    start_app_with_library();
    fake_hal_audio_set_refusal(
        (HalAudioRefusal){.problem = HAL_AUDIO_PROBLEM_RATE, .sample_rate = 192000});
    fake_hal_audio_refuse_plays(1);
    play_first_album_track();
    CHECK(playing_path_is(SHOOT_TO_THRILL_PATH));
    CHECK(toast_is("192 kHz isn't supported yet"));
}

static void music_folders_leaves_an_unticked_folder_out_of_the_rescan(void)
{
    start_app_with_library();
    fake_hal_add_directory_entry("/", "Rock", true, false);
    fake_hal_add_directory_entry("/", "Jazz", true, false);
    fake_hal_add_file(MUSIC_CHECK_PATH, NULL, 4096);
    fake_hal_watch_dir("/Rock/");
    app_request_rescan();
    step();
    CHECK(toast_is("Library: 0 tracks"));
    CHECK_EQUAL(1, fake_hal_watched_dir_opens());
    home_has_shuffle = false;
    open_setting(SETTINGS_LIBRARY, LIBRARY_FOLDERS_ROW);
    CHECK(title_is("Music folders"));
    move_down(1);
    tap(KEY_PLAY);
    fake_hal_watch_dir("/Rock/");
    tap(KEY_BACK);
    step();
    CHECK(toast_is("Library: 0 tracks"));
    CHECK_EQUAL(0, fake_hal_watched_dir_opens());
    fake_hal_watch_dir("/Rock");
    CHECK(music_check_unchanged());
    CHECK_EQUAL(0, fake_hal_watched_dir_opens());
    uint32_t size = 0;
    const uint8_t *bytes = fake_hal_file_bytes(FOLDERS_STORE_PATH, &size);
    MusicFolders saved = {.count = 0};
    CHECK(bytes != NULL && music_folders_decode(bytes, size, &saved));
    CHECK_EQUAL(1u, saved.count);
    uint32_t rock = 0;
    CHECK(music_folders_key("/", "Rock", &rock));
    CHECK_EQUAL(rock, saved.keys[0]);
}

static void toggling_music_folders_again_and_again_keeps_rescanning(void)
{
    start_app_with_library();
    fake_hal_set_open_file_limit(8);
    fake_hal_add_directory_entry("/", "Rock", true, false);
    fake_hal_add_directory_entry("/", "Jazz", true, false);
    fake_hal_add_file(MUSIC_CHECK_PATH, NULL, 4096);
    int held = fake_hal_open_files();
    for (int cycle = 0; cycle < 6; cycle++) {
        open_setting(SETTINGS_LIBRARY, LIBRARY_FOLDERS_ROW);
        CHECK(title_is("Music folders"));
        move_down(1);
        tap(KEY_PLAY);
        tap(KEY_BACK);
        step();
        CHECK(toast_is("Library: 0 tracks"));
        CHECK_EQUAL(held, fake_hal_open_files());
    }
}

static void a_library_file_that_cannot_be_opened_is_not_called_a_full_card(void)
{
    start_app_with_library();
    fake_hal_set_empty_card(true);
    fake_hal_set_open_file_limit(fake_hal_open_files());
    app_request_rescan();
    step();
    CHECK(toast_is("Couldn't read the card"));
}

static void a_missing_library_file_on_a_full_card_says_there_is_no_room(void)
{
    start_app();
    fake_hal_set_empty_card(true);
    fake_hal_set_reserve_result(HAL_RESERVE_NO_SPACE);
    app_request_rescan();
    step();
    CHECK(toast_is("No room for the library on the card"));
}

static void rescanning_without_a_card_says_so(void)
{
    start_app_with_library();
    open_setting(SETTINGS_LIBRARY, LIBRARY_RESCAN_ROW);
    step();
    CHECK_EQUAL(0, fake_hal_scratch_borrow_count());
    CHECK(toast_is("No music found on the card"));
}

static void a_rescan_of_an_empty_card_writes_an_empty_library(void)
{
    start_app_with_library();
    fake_hal_set_empty_card(true);
    app_request_rescan();
    CHECK_EQUAL(0, fake_hal_scratch_borrow_count());
    step();
    CHECK_EQUAL(1, fake_hal_scratch_borrow_count());
    CHECK_EQUAL(0, fake_hal_scratch_outstanding());
    CHECK(fake_hal_library_writes() > 0);
    CHECK(toast_is("Library: 0 tracks"));
}

static void start_on_a_fresh_card(HalReserveResult result)
{
    fake_hal_reset();
    fake_hal_set_empty_card(true);
    fake_hal_set_reserve_result(result);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
}

static void a_fresh_card_gets_the_player_files_and_a_first_scan(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    CHECK_EQUAL(4096, fake_hal_reserved_size("/.echo/settings.bin"));
    CHECK_EQUAL(4096, fake_hal_reserved_size("/.echo/resume.bin"));
    CHECK_EQUAL(4096, fake_hal_reserved_size("/.echo/favorites.bin"));
    CHECK_EQUAL(4 * 1024 * 1024, fake_hal_reserved_size("/.echo/library.db"));
    uint32_t covers_size = fake_hal_reserved_size("/.echo/covers.bin");
    CHECK_EQUAL(80 * 1024 * 1024, covers_size);
    CHECK((covers_size - COVERS_HEADER_SIZE) / (COVERS_ENTRY_SIZE + COVER_BUILD_RECORD_BYTES) >=
          2500);
    CHECK_EQUAL(4096, fake_hal_reserved_size("/.echo/scan.bin"));
    CHECK_EQUAL(4096, fake_hal_reserved_size("/.echo/upnext.bin"));
    CHECK_EQUAL(4096, fake_hal_reserved_size("/.echo/bluetooth.bin"));
    CHECK_EQUAL(4096, fake_hal_reserved_size("/.echo/equalizer.bin"));
    CHECK_EQUAL(1024 * 1024, fake_hal_reserved_size("/.echo/history.bin"));
    CHECK_EQUAL(4096, fake_hal_reserved_size("/.echo/update.bin"));
    step();
    CHECK_EQUAL(1, fake_hal_scratch_borrow_count());
    CHECK(toast_is("Library: 0 tracks"));
}

static void a_card_that_has_the_files_is_not_rescanned(void)
{
    start_on_a_fresh_card(HAL_RESERVE_EXISTS);
    CHECK_EQUAL(16, fake_hal_reserve_count());
    step();
    CHECK_EQUAL(0, fake_hal_scratch_borrow_count());
}

static void unchanged_music_is_not_rescanned_after_usb(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    CHECK_EQUAL(1, fake_hal_scratch_borrow_count());
    app_request_rescan_if_music_changed();
    step();
    CHECK_EQUAL(1, fake_hal_scratch_borrow_count());
}

static void a_new_firmware_checks_the_music_once_without_rescanning(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    CHECK_EQUAL(1, fake_hal_scratch_borrow_count());
    fake_hal_set_version("newer");
    int walks_before = fake_hal_dir_open_count();
    restart_app();
    int held = fake_hal_open_files();
    step();
    CHECK(fake_hal_dir_open_count() > walks_before);
    CHECK_EQUAL(1, fake_hal_scratch_borrow_count());
    CHECK_EQUAL(held, fake_hal_open_files());
    restart_app();
    int walks_after_restart = fake_hal_dir_open_count();
    step();
    CHECK_EQUAL(walks_after_restart, fake_hal_dir_open_count());
}

static void a_new_firmware_shows_the_splash_then_checks_the_music_on_a_lit_screen(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    fake_hal_set_version("newer");
    int walks_before = fake_hal_dir_open_count();
    restart_app();
    app_show_splash();
    step();
    CHECK_EQUAL(walks_before, fake_hal_dir_open_count());
    CHECK(fake_hal_display_on());
    int presents = fake_hal_present_count();
    wait_ms(SPLASH_MS);
    CHECK(fake_hal_dir_open_count() > walks_before);
    CHECK(fake_hal_presents_at_last_dir_open() > presents);
    CHECK(fake_hal_lit_at_last_dir_open());
}

static void the_music_check_after_usb_says_so_before_walking_the_card(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    int presents = fake_hal_present_count();
    app_request_rescan_if_music_changed();
    step();
    CHECK(fake_hal_presents_at_last_dir_open() > presents);
}

static void a_new_firmware_rescans_music_that_changed(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    static const uint8_t BLANK[16] = {0};
    CHECK(hal_file_write_at("/.echo/scan.bin", 0, BLANK, sizeof BLANK));
    fake_hal_set_version("newer");
    restart_app();
    step();
    CHECK_EQUAL(2, fake_hal_scratch_borrow_count());
}

static void a_new_firmware_rebuilds_a_library_it_cannot_read(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    static const uint8_t OLD_VERSION[2] = {2, 0};
    CHECK(hal_file_write_at("/.echo/library.db", 4, OLD_VERSION, sizeof OLD_VERSION));
    fake_hal_set_version("newer");
    restart_app();
    step();
    CHECK_EQUAL(2, fake_hal_scratch_borrow_count());
}

static void a_different_stored_fingerprint_is_rescanned_after_usb(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    static const uint8_t BLANK[16] = {0};
    CHECK(hal_file_write_at("/.echo/scan.bin", 0, BLANK, sizeof BLANK));
    app_request_rescan_if_music_changed();
    step();
    CHECK_EQUAL(2, fake_hal_scratch_borrow_count());
}

static void a_card_that_cannot_be_walked_is_rescanned_after_usb(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    fake_hal_set_empty_card(false);
    app_request_rescan_if_music_changed();
    step();
    CHECK(toast_is("No music found on the card"));
}

static void a_full_card_says_it_is_full(void)
{
    start_on_a_fresh_card(HAL_RESERVE_NO_SPACE);
    step();
    CHECK_EQUAL(0, fake_hal_scratch_borrow_count());
    CHECK(toast_is("The card is full"));
}

static void a_rescan_after_an_installed_update_asks_for_a_restart(void)
{
    start_app_with_library();
    fake_hal_set_empty_card(true);
    fake_hal_set_restart_pending(true);
    app_request_rescan();
    step();
    CHECK_EQUAL(0, fake_hal_scratch_borrow_count());
    CHECK_EQUAL(0, fake_hal_library_writes());
    CHECK(toast_is("Restart the player to finish the update"));
}

static void the_music_check_after_an_installed_update_skips_the_walk(void)
{
    start_app_with_library();
    fake_hal_set_empty_card(true);
    fake_hal_set_restart_pending(true);
    int before = fake_hal_dir_open_count();
    app_request_rescan_if_music_changed();
    step();
    CHECK_EQUAL(before, fake_hal_dir_open_count());
    CHECK(toast_is("Restart the player to finish the update"));
}

static void a_rescan_without_scratch_memory_says_so(void)
{
    start_app_with_library();
    fake_hal_set_empty_card(true);
    fake_hal_refuse_scratch(true);
    app_request_rescan();
    step();
    fake_hal_refuse_scratch(false);
    CHECK(toast_is("Couldn't free memory for the scan"));
}

static bool rescan_message_is(ScanResult result, const char *expected)
{
    char text[48];
    RescanOutcome outcome = {.result = result};
    return strcmp(expected, library_rescan_message(outcome, text, sizeof text)) == 0;
}

static void each_way_a_scan_runs_out_has_its_own_message(void)
{
    CHECK(rescan_message_is(SCAN_OUT_OF_MEMORY, "Library too big for the player's memory"));
    CHECK(rescan_message_is(SCAN_TOO_MANY, "Too many tracks for the player"));
    CHECK(rescan_message_is(SCAN_NO_ROOM, "No room for the library on the card"));
    CHECK(rescan_message_is(SCAN_CARD_UNREADABLE, "Couldn't read the card"));
}

static void a_rescan_borrows_the_idle_audio_buffer_for_its_listing(void)
{
    start_app_with_library();
    fake_hal_set_empty_card(true);
    app_request_rescan();
    step();
    CHECK_EQUAL(1, fake_hal_listing_borrow_count());
}

static void a_rescan_rebuilds_the_covers_file(void)
{
    start_app_with_library();
    fake_hal_set_empty_card(true);
    app_request_rescan();
    step();
    CHECK(fake_hal_covers_writes() > 0);
    CHECK(toast_is("Library: 0 tracks"));
}

static void a_rescan_keeps_the_stall_watch_fed(void)
{
    start_app_with_library();
    fake_hal_set_empty_card(true);
    app_request_rescan();
    int before = fake_hal_keep_alive_count();
    step();
    CHECK(fake_hal_keep_alive_count() > before);
}

static void the_sleep_timer_turns_the_player_off(void)
{
    start_app_with_library();
    fake_hal_set_battery(
        (HalBattery){.known = true, .percent = 80, .millivolts = 3900, .usb_power = true});
    open_top_setting(SETTINGS_SLEEP_INDEX);
    CHECK(title_is("Sleep timer"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK(app_toast_text() != NULL);
    wait_ms(FIFTEEN_MINUTES_MS - 1000);
    CHECK(!app_charging());
    wait_ms(1000);
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    CHECK(app_charging());
}

static const HalBattery ON_USB = {
    .known = true, .percent = 64, .millivolts = 3900, .usb_power = true, .charging = true};

static void switching_off_on_usb_power_shows_the_charge_screen(void)
{
    start_app_with_library();
    play_first_album_track();
    fake_hal_set_battery(ON_USB);
    hold_power();
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    CHECK(app_charging());
    CHECK(fake_hal_display_on());
    CHECK_EQUAL(PLAYER_PAUSED, app_player_status().state);
}

static void the_charge_screen_goes_dark_and_a_key_lights_it(void)
{
    start_app_with_library();
    fake_hal_set_battery(ON_USB);
    hold_power();
    wait_ms(GOODBYE_MS);
    wait_ms(5000);
    CHECK(!fake_hal_display_on());
    tap(KEY_PLAY);
    CHECK(fake_hal_display_on());
    CHECK(app_charging());
}

static void holding_power_on_the_charge_screen_turns_the_player_on(void)
{
    start_app_with_library();
    fake_hal_set_battery(ON_USB);
    hold_power();
    wait_ms(GOODBYE_MS);
    hold_power();
    CHECK(!app_charging());
    CHECK(fake_hal_display_on());
    CHECK_EQUAL(0, fake_hal_power_off_count());
}

static void unplugging_on_the_charge_screen_turns_the_player_off(void)
{
    start_app_with_library();
    fake_hal_set_battery(ON_USB);
    hold_power();
    wait_ms(GOODBYE_MS);
    fake_hal_set_battery((HalBattery){.known = true, .percent = 64, .millivolts = 3900});
    wait_ms(500);
    CHECK_EQUAL(1, fake_hal_power_off_count());
}

static void a_cable_start_opens_the_charge_screen(void)
{
    fake_hal_reset();
    fake_hal_set_battery(ON_USB);
    fake_hal_set_usb_start(true);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    CHECK(app_charging());
    wait_ms(100);
    CHECK(fake_hal_display_on());
    CHECK(!fake_hal_bluetooth_powered());
}

static void an_empty_battery_saves_and_turns_the_player_off(void)
{
    start_app_with_library();
    play_first_album_track();
    int writes = fake_hal_write_count();
    fake_hal_set_battery((HalBattery){.known = true, .percent = 0, .millivolts = 3400});
    wait_ms(300);
    wait_ms(1900);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    wait_ms(300);
    CHECK(fake_hal_write_count() > writes);
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(1, fake_hal_power_off_count());
}

static void an_empty_battery_on_usb_power_keeps_playing(void)
{
    start_app_with_library();
    play_first_album_track();
    fake_hal_set_battery(
        (HalBattery){.known = true, .percent = 0, .millivolts = 3400, .usb_power = true});
    wait_ms(5000);
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(0, fake_hal_power_off_count());
}

static void open_albums_and_hold_the_first(void)
{
    open_music_entry(MUSIC_ALBUMS_INDEX);
    hold(KEY_PLAY);
}

static void open_first_album(void)
{
    open_music_entry(MUSIC_ALBUMS_INDEX);
    tap(KEY_PLAY);
}

static void holding_play_on_a_song_offers_up_next(void)
{
    start_app_with_library();
    open_first_album();
    hold(KEY_PLAY);
    CHECK(title_is("Hells Bells"));
    tap(KEY_BACK);
    CHECK(title_is("Back In Black"));
}

static void play_next_from_a_list_queues_the_song(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_BACK);
    move_down(1);
    hold(KEY_PLAY);
    tap(KEY_PLAY);
    CHECK(toast_is("Playing next"));
    CHECK(title_is("Back In Black"));
    CHECK(playing_path_is(HELLS_BELLS_PATH));
}

static void add_to_up_next_from_a_list_queues_the_song(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_BACK);
    move_down(1);
    hold(KEY_PLAY);
    move_down(1);
    tap(KEY_PLAY);
    CHECK(toast_is("Added to Up Next"));
    CHECK(title_is("Back In Black"));
}

static void play_next_with_nothing_playing_starts_the_song(void)
{
    start_app_with_library();
    open_first_album();
    hold(KEY_PLAY);
    tap(KEY_PLAY);
    CHECK(playing_path_is(HELLS_BELLS_PATH));
    CHECK(toast_is("Playing"));
}

static void menu_on_now_playing_opens_up_next(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_MENU);
    CHECK(title_is("Up Next"));
    tap(KEY_MENU);
    CHECK(title_is("Now Playing"));
    tap(KEY_MENU);
    tap(KEY_BACK);
    CHECK(title_is("Now Playing"));
}

static void choosing_a_song_in_up_next_plays_it(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_MENU);
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
    CHECK(playing_path_is(SHOOT_TO_THRILL_PATH));
}

static void holding_play_on_an_album_adds_it_to_favorites(void)
{
    start_app_with_library();
    open_albums_and_hold_the_first();
    CHECK(title_is("Albums"));
    CHECK(toast_is("Added to Favorites"));
    tap(KEY_BACK);
    move_down(MUSIC_FAVORITES_INDEX - MUSIC_ALBUMS_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Favorites"));
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
}

static void holding_play_in_favorites_removes_the_album(void)
{
    start_app_with_library();
    open_albums_and_hold_the_first();
    tap(KEY_BACK);
    move_down(MUSIC_FAVORITES_INDEX - MUSIC_ALBUMS_INDEX);
    tap(KEY_PLAY);
    hold(KEY_PLAY);
    CHECK(toast_is("Removed from Favorites"));
    tap(KEY_PLAY);
    CHECK(title_is("Favorites"));
}

static void favorites_survive_a_restart(void)
{
    start_app_with_library();
    open_albums_and_hold_the_first();
    restart_app();
    open_music_entry(MUSIC_FAVORITES_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
}

static void a_toast_disappears_after_a_while(void)
{
    start_app_with_library();
    open_albums_and_hold_the_first();
    wait_ms(TOAST_DURATION_MS);
    CHECK(app_toast_text() == NULL);
}

static void open_folders_and_hold_the_first(void)
{
    open_music_entry(MUSIC_FOLDERS_INDEX);
    hold(KEY_PLAY);
}

static void holding_play_on_a_folder_adds_it_to_playlists(void)
{
    start_app_with_library();
    open_folders_and_hold_the_first();
    CHECK(title_is("Folders"));
    CHECK(toast_is("Added to Playlists"));
    tap(KEY_BACK);
    move_down(MUSIC_PLAYLISTS_INDEX - MUSIC_FOLDERS_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Playlists"));
    tap(KEY_PLAY);
    CHECK(title_is("AC DC"));
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
    CHECK(playing_path_is(HELLS_BELLS_PATH));
    CHECK_EQUAL(3, app_player_status().place.total);
    tap(KEY_BACK);
    tap(KEY_BACK);
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Road Trip"));
}

static void holding_play_on_a_folder_in_playlists_removes_it(void)
{
    start_app_with_library();
    open_folders_and_hold_the_first();
    tap(KEY_BACK);
    move_down(MUSIC_PLAYLISTS_INDEX - MUSIC_FOLDERS_INDEX);
    tap(KEY_PLAY);
    hold(KEY_PLAY);
    CHECK(toast_is("Removed from Playlists"));
    tap(KEY_PLAY);
    CHECK(title_is("Road Trip"));
}

static void folders_in_playlists_survive_a_restart(void)
{
    start_app_with_library();
    open_folders_and_hold_the_first();
    restart_app();
    open_music_entry(MUSIC_PLAYLISTS_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("AC DC"));
}

static void playlists_open_from_the_music_menu(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_PLAYLISTS_INDEX);
    CHECK(title_is("Playlists"));
    tap(KEY_PLAY);
    CHECK(title_is("Road Trip"));
    tap(KEY_PLAY);
    CHECK(playing_path_is(SHOOTS_PATH));
}

static void start_with(StartScreen start)
{
    start_app_with_library();
    open_setting(SETTINGS_LIBRARY, LIBRARY_START_ROW);
    CHECK(title_is("Start screen"));
    move_down((int)start);
    tap(KEY_PLAY);
    restart_app();
}

static void the_start_screen_setting_opens_albums(void)
{
    start_with(START_ALBUMS);
    CHECK(title_is("Albums"));
    tap(KEY_BACK);
    CHECK(title_is("Music"));
    tap(KEY_BACK);
    CHECK(title_is("EchoPod"));
}

static void the_start_screen_setting_opens_now_playing(void)
{
    start_with(START_NOW_PLAYING);
    CHECK(title_is("Now Playing"));
    CHECK_EQUAL(2, app_screen_depth());
}

static void settle(void)
{
    for (int count = 0; count < SETTLE_STEPS; count++) {
        wait_ms(16);
    }
}

static void cover_flow_opens_from_the_music_menu(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_COVER_FLOW_INDEX);
    CHECK(title_is("Cover Flow"));
    tap(KEY_BACK);
    CHECK(title_is("Music"));
}

static void cover_flow_needs_a_library(void)
{
    start_app();
    open_music_entry(MUSIC_COVER_FLOW_INDEX);
    CHECK(title_is("No library"));
}

static void cover_flow_runs_by_album_artist_and_opens_the_centre_album(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_COVER_FLOW_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("High Voltage"));
    tap(KEY_BACK);
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
}

static void cover_flow_shows_the_centre_cover(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_COVER_FLOW_INDEX);
    settle();
    CHECK_EQUAL(BLUE_COVER, fake_hal_pixel(COVER_CENTER_X, COVER_CENTER_Y));
    move_down(1);
    settle();
    CHECK_EQUAL(RED_COVER, fake_hal_pixel(COVER_CENTER_X, COVER_CENTER_Y));
}

static void cover_flow_starts_at_the_playing_album(void)
{
    start_app_with_library();
    play_first_album_track();
    hold_back();
    open_music_entry(MUSIC_COVER_FLOW_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
}

static void cover_flow_starts_with_a_random_album(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_COVER_FLOW_INDEX);
    move_up(1);
    settle();
    CHECK(title_is("Cover Flow"));
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
    PlayerStatus status = app_player_status();
    CHECK_EQUAL(PLAYER_PLAYING, status.state);
    CHECK_EQUAL(1, status.place.number);
}

static void holding_play_in_cover_flow_toggles_a_favorite(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_COVER_FLOW_INDEX);
    hold(KEY_PLAY);
    CHECK(toast_is("Added to Favorites"));
    CHECK(title_is("Cover Flow"));
}

static void start_with_folder_flows(void)
{
    start_app_with_library();
    open_setting(SETTINGS_LIBRARY, LIBRARY_FOLDER_VIEW_ROW);
    CHECK(title_is("Folders & playlists"));
    move_down(1);
    tap(KEY_PLAY);
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(1, settings.options[OPTION_FOLDER_VIEW]);
    restart_app();
}

static void folders_open_as_cover_flow_of_their_subfolders(void)
{
    start_with_folder_flows();
    open_music_entry(MUSIC_FOLDERS_INDEX);
    CHECK(title_is("Cover Flow"));
    settle();
    CHECK_EQUAL(RED_COVER, fake_hal_pixel(COVER_CENTER_X, COVER_CENTER_Y));
    tap(KEY_PLAY);
    CHECK(title_is("Cover Flow"));
    move_down(1);
    settle();
    CHECK_EQUAL(BLUE_COVER, fake_hal_pixel(COVER_CENTER_X, COVER_CENTER_Y));
    tap(KEY_PLAY);
    CHECK(title_is("High Voltage"));
    tap(KEY_BACK);
    CHECK(title_is("Cover Flow"));
    tap(KEY_BACK);
    CHECK(title_is("Cover Flow"));
    move_down(2);
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    CHECK(title_is("Homogenic"));
    tap(KEY_BACK);
    tap(KEY_BACK);
    tap(KEY_BACK);
    CHECK(title_is("Music"));
}

static void folders_stay_lists_by_default(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_FOLDERS_INDEX);
    CHECK(title_is("Folders"));
}

static void holding_play_in_folder_cover_flow_adds_the_folder_to_playlists(void)
{
    start_with_folder_flows();
    open_music_entry(MUSIC_FOLDERS_INDEX);
    hold(KEY_PLAY);
    CHECK(title_is("Cover Flow"));
    CHECK(toast_is("Added to Playlists"));
    tap(KEY_BACK);
    move_down(MUSIC_PLAYLISTS_INDEX - MUSIC_FOLDERS_INDEX);
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    CHECK(title_is("AC DC"));
    tap(KEY_PLAY);
    CHECK(playing_path_is(HELLS_BELLS_PATH));
}

static void playlists_open_as_cover_flow_of_their_albums(void)
{
    start_with_folder_flows();
    open_music_entry(MUSIC_PLAYLISTS_INDEX);
    CHECK(title_is("Playlists"));
    tap(KEY_PLAY);
    CHECK(title_is("Cover Flow"));
    tap(KEY_PLAY);
    CHECK(title_is("This Won't Be The Last Time"));
    tap(KEY_BACK);
    move_down(1);
    settle();
    CHECK_EQUAL(RED_COVER, fake_hal_pixel(COVER_CENTER_X, COVER_CENTER_Y));
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
    tap(KEY_BACK);
    move_down(5);
    settle();
    tap(KEY_PLAY);
    CHECK(title_is("Homogenic"));
    tap(KEY_BACK);
    tap(KEY_BACK);
    CHECK(title_is("Playlists"));
}

static void a_playlist_flow_joins_neighbouring_tracks_of_one_album(void)
{
    start_with_folder_flows();
    open_music_entry(MUSIC_PLAYLISTS_INDEX);
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Cover Flow"));
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
    tap(KEY_BACK);
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Homogenic"));
    tap(KEY_BACK);
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
    tap(KEY_BACK);
    move_down(3);
    settle();
    move_up(1);
    tap(KEY_PLAY);
    CHECK(title_is("Homogenic"));
}

static void a_playlist_flow_starts_at_the_playing_album(void)
{
    start_with_folder_flows();
    play_first_album_track();
    hold_back();
    tap(KEY_PLAY);
    move_down(MUSIC_PLAYLISTS_INDEX - MUSIC_ALBUMS_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Playlists"));
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    CHECK(title_is("Back In Black"));
}

static bool area_has_color(Rect area, Color color)
{
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            if (fake_hal_pixel(x, y) == color) {
                return true;
            }
        }
    }
    return false;
}

static void the_header_shows_the_play_state_and_battery(void)
{
    start_app_with_library();
    fake_hal_set_battery((HalBattery){.known = true, .percent = HALF_BATTERY, .charging = false});
    Color icon = DEFAULT_THEME.colors->header_text;
    step();
    CHECK(!area_has_color(status_bar_playback_area(&DEFAULT_THEME), icon));
    CHECK(area_has_color(status_bar_battery_area(&DEFAULT_THEME), icon));
    play_first_album_track();
    CHECK(area_has_color(status_bar_playback_area(&DEFAULT_THEME), icon));
}

static void stopping_the_app_saves_the_session(void)
{
    start_app_with_library();
    play_first_album_track();
    int writes = fake_hal_write_count();
    app_stop();
    Settings settings;
    CHECK_EQUAL(writes + 2, fake_hal_write_count());
    CHECK(saved_settings(&settings));
}

static void each_step_records_its_duration(void)
{
    start_app();
    fake_hal_set_microseconds_per_read(4000);
    uint32_t before_us = fake_hal_microseconds();
    step();
    uint32_t first_read_us = before_us + 4000;
    CHECK_EQUAL(fake_hal_microseconds() - first_read_us, frame_stats_latest_us(app_frame_stats()));
    CHECK(frame_stats_latest_us(app_frame_stats()) > 0);
}

static void a_notice_is_drawn_at_once_over_the_current_screen(void)
{
    start_app();
    step();
    int presents = fake_hal_present_count();
    long pixels = fake_hal_pixels_written();
    app_show_notice("USB", "Connected to a computer");
    CHECK_EQUAL(presents + 1, fake_hal_present_count());
    CHECK(fake_hal_pixels_written() > pixels);
    CHECK(title_is("EchoPod"));
}

static void a_notice_turns_the_display_on(void)
{
    start_app();
    wait_ms(DEFAULT_TIMEOUT_MS);
    CHECK(!fake_hal_display_on());
    app_show_notice("USB", "Connected to a computer");
    CHECK(fake_hal_display_on());
}

static void waking_keeps_the_screen_on_for_a_full_timeout(void)
{
    start_app();
    step();
    now_ms += DEFAULT_TIMEOUT_MS * 4;
    fake_hal_set_milliseconds(now_ms);
    app_wake();
    wait_ms(DEFAULT_TIMEOUT_MS - 1000);
    CHECK(fake_hal_display_on());
    wait_ms(1000);
    CHECK(!fake_hal_display_on());
}

static void diagnostics_shows_the_firmware_version_from_the_hal(void)
{
    start_app();
    fake_hal_set_version("1e8bebb");
    const char *value = app_diagnostics_value(DIAGNOSTICS_FIRMWARE_INDEX);
    CHECK(value != NULL);
    CHECK(strcmp("1e8bebb", value) == 0);
}

static uint16_t cover_probe(void)
{
    return fake_hal_pixel(DEFAULT_THEME.metrics.padding + 56, 108);
}

static void now_playing_shows_the_album_cover(void)
{
    start_app_with_library();
    play_first_album_track();
    wait_ms(SLIDE_DURATION_MS);
    step();
    CHECK_EQUAL(0xF800, cover_probe());
}

static void now_playing_without_a_cover_keeps_the_text_layout(void)
{
    start_app_with_library();
    open_music_entry(MUSIC_ALBUMS_INDEX);
    move_down(1);
    tap(KEY_PLAY);
    tap(KEY_PLAY);
    wait_ms(SLIDE_DURATION_MS);
    step();
    CHECK(title_is("Now Playing"));
    CHECK_EQUAL(DEFAULT_THEME.colors->background, cover_probe());
}

static void an_unchanged_frame_sends_no_pixels(void)
{
    start_app();
    step();
    long pixels = fake_hal_pixels_written();
    step();
    CHECK_EQUAL(pixels, fake_hal_pixels_written());
}

static void a_calm_frame_is_not_drawn_again_for_a_while(void)
{
    start_app();
    step();
    step();
    int presents = fake_hal_present_count();
    now_ms += 10;
    step();
    CHECK_EQUAL(presents, fake_hal_present_count());
    CHECK(app_idle());
    now_ms += 200;
    step();
    CHECK_EQUAL(presents + 1, fake_hal_present_count());
    CHECK(!app_idle());
}

static void a_key_draws_the_next_frame_at_once(void)
{
    start_app();
    step();
    step();
    int presents = fake_hal_present_count();
    fake_hal_queue_transition(KEY_VOLUME_UP, true, now_ms);
    now_ms += 10;
    step();
    CHECK_EQUAL(presents + 1, fake_hal_present_count());
}

static void play_opens_a_menu_row_while_the_key_is_still_down(void)
{
    start_app();
    step();
    fake_hal_queue_transition(KEY_PLAY, true, now_ms);
    now_ms += 10;
    step();
    CHECK(title_is("Music"));
    fake_hal_queue_transition(KEY_PLAY, false, now_ms);
    now_ms += 10;
    step();
    CHECK(title_is("Music"));
}

static void moving_the_selection_sends_only_part_of_the_screen(void)
{
    start_app();
    step();
    long pixels = fake_hal_pixels_written();
    tap(KEY_VOLUME_UP);
    long sent = fake_hal_pixels_written() - pixels;
    CHECK(sent > 0);
    CHECK(sent < FULL_FRAME_PIXELS / 2);
}

static void restarting_the_app_sends_a_whole_frame_again(void)
{
    start_app();
    step();
    restart_app();
    long pixels = fake_hal_pixels_written();
    step();
    CHECK_EQUAL(pixels + FULL_FRAME_PIXELS, fake_hal_pixels_written());
}

static void play_on_the_playing_track_opens_now_playing_without_restarting(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_BACK);
    CHECK(!title_is("Now Playing"));
    int plays = fake_hal_audio_play_count();
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
    CHECK_EQUAL(plays, fake_hal_audio_play_count());
}

static void play_on_another_track_starts_it(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_BACK);
    move_down(1);
    int plays = fake_hal_audio_play_count();
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
    CHECK_EQUAL(plays + 1, fake_hal_audio_play_count());
    CHECK(playing_path_is(SHOOT_TO_THRILL_PATH));
}

static void idling_in_the_menus_stays_put_while_playing(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_BACK);
    for (uint32_t waited = 0; waited < IDLE_MS; waited += 1000) {
        wait_ms(1000);
    }
    CHECK(fake_hal_display_on());
    CHECK(!title_is("Now Playing"));
}

static void the_key_test_stays_open_after_waking(void)
{
    start_app_with_library();
    play_first_album_track();
    hold_back();
    move_past_shuffle_all();
    move_down(HOME_DIAGNOSTICS_INDEX);
    tap(KEY_PLAY);
    move_down(DIAGNOSTICS_KEY_TEST_INDEX);
    tap(KEY_PLAY);
    CHECK(title_is("Key test"));
    tap(KEY_POWER);
    tap(KEY_POWER);
    CHECK(title_is("Key test"));
}

static void waking_the_screen_shows_now_playing_while_playing(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_BACK);
    tap(KEY_POWER);
    CHECK(!fake_hal_display_on());
    tap(KEY_POWER);
    CHECK(fake_hal_display_on());
    CHECK(title_is("Now Playing"));
}

static void waking_while_paused_keeps_the_screen(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_PLAY);
    tap(KEY_BACK);
    tap(KEY_POWER);
    tap(KEY_POWER);
    CHECK(!title_is("Now Playing"));
}

static void open_diagnostics_row(int index)
{
    move_past_shuffle_all();
    move_down(HOME_DIAGNOSTICS_INDEX);
    tap(KEY_PLAY);
    move_down(index);
}

static void the_cpu_clock_cycles_through_24_96_and_200_mhz(void)
{
    start_app();
    open_diagnostics_row(DIAGNOSTICS_CPU_CLOCK_INDEX);
    CHECK_EQUAL(200, hal_system_clock_mhz());
    tap(KEY_PLAY);
    CHECK_EQUAL(24, hal_system_clock_mhz());
    tap(KEY_PLAY);
    CHECK_EQUAL(96, hal_system_clock_mhz());
    tap(KEY_PLAY);
    CHECK_EQUAL(200, hal_system_clock_mhz());
}

static void ignored_power_taps_leave_the_screen_on_but_a_hold_still_switches_off(void)
{
    start_app();
    open_diagnostics_row(DIAGNOSTICS_POWER_TAPS_INDEX);
    tap(KEY_PLAY);
    tap(KEY_POWER);
    CHECK(fake_hal_display_on());
    hold_power();
    wait_ms(GOODBYE_MS);
    CHECK_EQUAL(1, fake_hal_power_off_count());
}

static void the_accelerator_test_runs_once_per_press(void)
{
    start_app();
    open_diagnostics_row(DIAGNOSTICS_ACCEL_INDEX);
    CHECK_EQUAL(0, fake_hal_core1_accel_count());
    tap(KEY_PLAY);
    CHECK_EQUAL(1, fake_hal_core1_accel_count());
    CHECK(title_is("Diagnostics"));
}

static void a_clock_that_does_not_lock_stays_where_it_was(void)
{
    start_app();
    fake_hal_refuse_clock_switch();
    open_diagnostics_row(DIAGNOSTICS_CPU_CLOCK_INDEX);
    tap(KEY_PLAY);
    CHECK_EQUAL(200, hal_system_clock_mhz());
    CHECK(title_is("Diagnostics"));
}

static void menu_opens_now_playing_from_anywhere_while_playing(void)
{
    start_app_with_library();
    play_first_album_track();
    hold_back();
    CHECK(title_is("EchoPod"));
    tap(KEY_MENU);
    CHECK(title_is("Now Playing"));
    int depth = app_screen_depth();
    tap(KEY_MENU);
    CHECK(title_is("Up Next"));
    CHECK_EQUAL(depth + 1, app_screen_depth());
}

static void menu_does_nothing_while_nothing_plays(void)
{
    start_app_with_library();
    tap(KEY_MENU);
    CHECK(title_is("EchoPod"));
}

static uint8_t history_settings[SETTINGS_FILE_SIZE];

static void start_app_with_history_and_chip(bool history_on, HalTime chip, uint32_t build_day)
{
    uint32_t size = 0;
    const uint8_t *bytes = fixture_bytes(&size);
    Settings settings = settings_defaults();
    settings.options[OPTION_LISTEN_HISTORY] = history_on ? LISTEN_HISTORY_ON : LISTEN_HISTORY_OFF;
    settings.options[OPTION_TIME_ZONE] = WALL_CLOCK_ZONE_UTC;
    settings_encode(&settings, history_settings);
    fake_hal_reset();
    fake_hal_add_file("/.echo/library.db", bytes, size);
    fake_hal_add_file("/.echo/settings.bin", history_settings, sizeof history_settings);
    fake_hal_add_file(LISTEN_HISTORY_PATH, NULL, 16 * HISTORY_SLOT_BYTES);
    fake_hal_set_time(chip);
    fake_hal_set_build_day(build_day);
    app_forget_clock();
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    step();
    app_release_audio();
}

static void start_app_with_history(bool history_on)
{
    start_app_with_history_and_chip(history_on, (HalTime){.present = false}, 0);
}

static int history_records(HistoryRecord *records, int capacity)
{
    uint32_t size = 0;
    const uint8_t *bytes = fake_hal_file_bytes(LISTEN_HISTORY_PATH, &size);
    int count = 0;
    for (uint32_t at = 0; bytes != NULL && at + HISTORY_SLOT_BYTES <= size && count < capacity;
         at += HISTORY_SLOT_BYTES) {
        count += listen_history_decode(bytes + at, &records[count]);
    }
    return count;
}

static void played_songs_go_to_the_listen_history_with_a_mark_for_usb(void)
{
    HistoryRecord records[16];
    start_app_with_history(true);
    int before = history_records(records, 16);
    play_first_album_track();
    wait_ms(40000);
    app_release_audio();
    int count = history_records(records, 16);
    CHECK_EQUAL(before + 2, count);
    CHECK_EQUAL(HISTORY_PLAY, records[count - 2].kind);
    CHECK(records[count - 2].played_ms >= 40000);
    CHECK_EQUAL(60000, records[count - 2].duration_ms);
    CHECK_EQUAL(HISTORY_COMPUTER, records[count - 1].kind);
    CHECK_EQUAL(now_ms, records[count - 1].end_ms);
}

static void the_clock_is_under_display_and_date_time_under_system(void)
{
    start_app_with_library();
    open_setting(SETTINGS_DISPLAY, DISPLAY_CLOCK_ROW);
    CHECK(title_is("Clock"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Display"));
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(CLOCK_ON, settings.options[OPTION_CLOCK]);
    tap(KEY_BACK);
    CHECK(title_is("Settings"));
    move_down(SETTINGS_SYSTEM - SETTINGS_DISPLAY);
    tap(KEY_PLAY);
    CHECK(title_is("System"));
    move_down(SYSTEM_DATE_TIME_ROW);
    tap(KEY_PLAY);
    CHECK(title_is("Date & time"));
    tap(KEY_BACK);
    CHECK(title_is("System"));
    tap(KEY_BACK);
    CHECK(title_is("Settings"));
}

static void back_leaves_a_setting_then_its_group_then_settings(void)
{
    start_app_with_library();
    open_setting(SETTINGS_SOUND, SOUND_GAIN_ROW);
    CHECK(title_is("Gain"));
    tap(KEY_BACK);
    CHECK(title_is("Sound"));
    tap(KEY_BACK);
    CHECK(title_is("Settings"));
    tap(KEY_BACK);
    CHECK(title_is("EchoPod"));
}

static void the_replay_gain_setting_reaches_the_audio_driver(void)
{
    start_app_with_library();
    CHECK_EQUAL(HAL_REPLAY_GAIN_OFF, fake_hal_audio_replay_gain().mode);
    open_setting(SETTINGS_SOUND, SOUND_REPLAY_GAIN_ROW);
    CHECK(title_is("ReplayGain"));
    move_down(REPLAY_GAIN_ALBUM);
    tap(KEY_PLAY);
    CHECK_EQUAL(HAL_REPLAY_GAIN_ALBUM, fake_hal_audio_replay_gain().mode);
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(REPLAY_GAIN_ALBUM, settings.options[OPTION_REPLAY_GAIN]);
    restart_app();
    CHECK_EQUAL(HAL_REPLAY_GAIN_ALBUM, fake_hal_audio_replay_gain().mode);
}

static void settings_and_its_groups_keep_their_selected_rows(void)
{
    start_app_with_library();
    open_setting(SETTINGS_DISPLAY, DISPLAY_BRIGHTNESS_ROW);
    tap(KEY_BACK);
    tap(KEY_BACK);
    tap(KEY_BACK);
    CHECK(title_is("EchoPod"));
    tap(KEY_PLAY);
    CHECK(title_is("Settings"));
    tap(KEY_PLAY);
    CHECK(title_is("Display"));
    tap(KEY_PLAY);
    CHECK(title_is("Brightness"));
}

static void holding_menu_opens_settings_once(void)
{
    start_app_with_library();
    hold(KEY_MENU);
    CHECK(title_is("Settings"));
    move_down(SETTINGS_FIRST_GROUP_INDEX + (int)SETTINGS_BUTTONS);
    tap(KEY_PLAY);
    CHECK(title_is("Buttons"));
    hold(KEY_MENU);
    CHECK(title_is("Buttons"));
    tap(KEY_BACK);
    CHECK(title_is("Settings"));
}

static void the_light_theme_lightens_the_screens_and_keeps_the_accent(void)
{
    start_app_with_library();
    open_setting(SETTINGS_DISPLAY, DISPLAY_THEME_ROW);
    CHECK(title_is("Theme"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Display"));
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(THEME_LIGHT, settings.options[OPTION_THEME]);
    Theme light = styled_theme(false, (StyledChoice){.theme = THEME_LIGHT});
    CHECK(light.colors->background != DEFAULT_THEME.colors->background);
    CHECK_EQUAL(light.colors->background, fake_hal_pixel(2, HAL_DISPLAY_HEIGHT - 1));
    Theme red_light = styled_theme(false, (StyledChoice){.theme = THEME_LIGHT, .accent = 1});
    Theme red_dark = styled_theme(false, (StyledChoice){.theme = THEME_DARK, .accent = 1});
    CHECK_EQUAL(red_dark.colors->selection_background, red_light.colors->selection_background);
    CHECK_EQUAL(red_dark.colors->selection_shine, red_light.colors->selection_shine);
}

typedef struct ThemeSetup {
    StyledChoice choice;
    int status_bar;
} ThemeSetup;

static void start_app_with_settings(const Settings *settings)
{
    static uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(settings, bytes);
    uint32_t size = 0;
    uint32_t covers_size = 0;
    const uint8_t *library = fixture_bytes(&size);
    const uint8_t *covers = fixture_covers_bytes(&covers_size);
    fake_hal_reset();
    fake_hal_add_file("/.echo/library.db", library, size);
    fake_hal_add_file("/.echo/covers.bin", covers, covers_size);
    fake_hal_add_file(SETTINGS_STORE_PATH, bytes, sizeof bytes);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
}

static void start_app_with_theme(ThemeSetup setup)
{
    Settings settings = settings_defaults();
    settings.options[OPTION_THEME] = (uint8_t)setup.choice.theme;
    settings.options[OPTION_ACCENT] = (uint8_t)setup.choice.accent;
    settings.options[OPTION_HIGHLIGHT] = setup.choice.flat ? 1 : 0;
    settings.options[OPTION_STATUS_BAR] = (uint8_t)setup.status_bar;
    start_app_with_settings(&settings);
}

static const ThemeColors LIGHT_BEFORE_THEMES = {
    .background = COLOR_RGB(244, 244, 247),
    .text = COLOR_RGB(18, 18, 22),
    .text_secondary = COLOR_RGB(84, 84, 92),
    .text_tertiary = COLOR_RGB(118, 118, 126),
    .selection_background = COLOR_RGB(34, 96, 208),
    .selection_top = COLOR_RGB(82, 145, 240),
    .selection_shine = COLOR_RGB(120, 170, 248),
    .selection_text = COLOR_RGB(255, 255, 255),
    .header_background = COLOR_RGB(232, 232, 238),
    .header_top = COLOR_RGB(208, 208, 218),
    .header_text = COLOR_RGB(18, 18, 22),
    .divider = COLOR_RGB(200, 200, 208),
    .scrollbar_thumb = COLOR_RGB(150, 150, 160),
    .danger = COLOR_RGB(200, 40, 30),
    .success = COLOR_RGB(24, 140, 56),
    .chevron = COLOR_RGB(132, 132, 140),
};

static bool same_colors(ThemeColors first, ThemeColors second)
{
    return memcmp(&first, &second, sizeof first) == 0;
}

static void the_dark_and_light_themes_keep_every_colour(void)
{
    Theme dark = styled_theme(false, (StyledChoice){.theme = THEME_DARK});
    CHECK(same_colors(*DEFAULT_THEME.colors, *dark.colors));
    CHECK_EQUAL(THEME_SELECTION_GRADIENT, dark.selection);
    Theme light = styled_theme(false, (StyledChoice){.theme = THEME_LIGHT});
    CHECK(same_colors(LIGHT_BEFORE_THEMES, *light.colors));
    CHECK_EQUAL(THEME_SELECTION_GRADIENT, light.selection);
    Theme flat = styled_theme(false, (StyledChoice){.theme = THEME_LIGHT, .flat = true});
    CHECK_EQUAL(LIGHT_BEFORE_THEMES.selection_background, flat.colors->selection_top);
    CHECK_EQUAL(LIGHT_BEFORE_THEMES.selection_shine, flat.colors->selection_shine);
}

static void every_theme_redraws_the_screen_in_its_own_background(void)
{
    for (int theme = 0; theme < THEME_COUNT; theme++) {
        for (int status_bar = 0; status_bar < 2; status_bar++) {
            ThemeSetup setup = {.choice = {.theme = theme}, .status_bar = status_bar};
            start_app_with_theme(setup);
            for (int frame = 0; frame < 3; frame++) {
                step();
            }
            Theme expected = styled_theme(false, setup.choice);
            CHECK_EQUAL(expected.colors->background, fake_hal_pixel(2, HAL_DISPLAY_HEIGHT - 1));
        }
    }
}

static void choosing_a_theme_redraws_the_screen_in_the_new_background(void)
{
    start_app_with_library();
    open_setting(SETTINGS_DISPLAY, DISPLAY_THEME_ROW);
    move_down(THEME_FJORD);
    tap(KEY_PLAY);
    CHECK(title_is("Display"));
    Theme fjord = styled_theme(false, (StyledChoice){.theme = THEME_FJORD});
    CHECK_EQUAL(fjord.colors->background, fake_hal_pixel(2, HAL_DISPLAY_HEIGHT - 1));
}

static void every_theme_change_redraws_with_a_large_status_bar(void)
{
    for (int theme = THEME_DARK; theme + 2 < THEME_COUNT; theme++) {
        start_app_with_theme(
            (ThemeSetup){.choice = {.theme = theme}, .status_bar = STATUS_BAR_LARGE});
        step();
        open_setting(SETTINGS_DISPLAY, DISPLAY_THEME_ROW);
        move_down(2);
        tap(KEY_PLAY);
        CHECK(title_is("Display"));
        Theme chosen = styled_theme(false, (StyledChoice){.theme = theme + 2});
        CHECK_EQUAL(chosen.colors->background, fake_hal_pixel(2, HAL_DISPLAY_HEIGHT - 1));
    }
}

typedef struct ContrastCheck {
    size_t foreground;
    size_t background;
    double floor;
} ContrastCheck;

#define ROLE(name) offsetof(ThemeColors, name)

static Color role_color(const ThemeColors *colors, size_t offset)
{
    return *(const Color *)((const char *)colors + offset);
}

static double linear_channel(unsigned value)
{
    double unit = (double)value / 255.0;
    return unit <= 0.04045 ? unit / 12.92 : pow((unit + 0.055) / 1.055, 2.4);
}

static double luminance(Color color)
{
    unsigned red = (unsigned)(color >> 11) & 31u;
    unsigned green = (unsigned)(color >> 5) & 63u;
    unsigned blue = (unsigned)color & 31u;
    return 0.2126 * linear_channel(red << 3 | red >> 2) +
           0.7152 * linear_channel(green << 2 | green >> 4) +
           0.0722 * linear_channel(blue << 3 | blue >> 2);
}

static double contrast(Color first, Color second)
{
    double a = luminance(first);
    double b = luminance(second);
    return (fmax(a, b) + 0.05) / (fmin(a, b) + 0.05);
}

static const ContrastCheck ROLE_FLOORS[] = {
    {ROLE(text), ROLE(background), 7.0},
    {ROLE(text_secondary), ROLE(background), 4.5},
    {ROLE(text_tertiary), ROLE(background), 3.0},
    {ROLE(selection_text), ROLE(selection_background), 4.5},
    {ROLE(header_text), ROLE(header_background), 7.0},
    {ROLE(header_text), ROLE(header_top), 4.5},
    {ROLE(danger), ROLE(header_background), 3.0},
    {ROLE(danger), ROLE(header_top), 3.0},
    {ROLE(success), ROLE(header_background), 3.0},
    {ROLE(success), ROLE(header_top), 3.0},
    {ROLE(text_tertiary), ROLE(header_background), 3.0},
    {ROLE(text_tertiary), ROLE(header_top), 3.0},
    {ROLE(selection_shine), ROLE(selection_background), 1.75},
    {ROLE(header_top), ROLE(background), 1.3},
    {ROLE(selection_background), ROLE(background), 3.0},
    {ROLE(selection_background), ROLE(divider), 2.5},
    {ROLE(text), ROLE(divider), 3.0},
    {ROLE(divider), ROLE(background), 1.3},
    {ROLE(scrollbar_thumb), ROLE(background), 3.0},
    {ROLE(chevron), ROLE(background), 3.0},
    {ROLE(success), ROLE(background), 3.0},
};

static bool is_stage_theme(int theme)
{
    return theme != THEME_LIGHT && theme != THEME_PAPER && theme != THEME_OLIVE;
}

static void check_selection_and_stage_contrast(int theme, const Theme *styled)
{
    const ThemeColors *colors = styled->colors;
    if (styled->selection == THEME_SELECTION_GRADIENT) {
        CHECK(contrast(colors->selection_text, colors->selection_top) >= 4.5);
    }
    double top_floor = styled->selection == THEME_SELECTION_OUTLINE ? 4.5 : 3.0;
    CHECK(contrast(colors->selection_top, colors->background) >= top_floor);
    if (is_stage_theme(theme)) {
        Color black = COLOR_RGB(0, 0, 0);
        CHECK(contrast(colors->text, black) >= 7.0);
        CHECK(contrast(colors->text_secondary, black) >= 4.5);
        CHECK(contrast(colors->divider, black) >= 1.3);
    }
}

static void every_new_palette_meets_the_contrast_floor_of_each_role(void)
{
    for (int theme = THEME_FJORD; theme < THEME_COUNT; theme++) {
        if (theme == THEME_MESH) {
            continue;
        }
        Theme styled = styled_theme(false, (StyledChoice){.theme = theme});
        for (size_t check = 0; check < sizeof ROLE_FLOORS / sizeof ROLE_FLOORS[0]; check++) {
            ContrastCheck floor = ROLE_FLOORS[check];
            double ratio = contrast(role_color(styled.colors, floor.foreground),
                                    role_color(styled.colors, floor.background));
            if (ratio < floor.floor) {
                CHECK_EQUAL(1000 * theme + (int)check, (int)(ratio * 100.0));
            }
        }
        check_selection_and_stage_contrast(theme, &styled);
    }
}

static int channel_steps(unsigned from, unsigned to)
{
    return (int)(from > to ? from - to : to - from);
}

static bool keeps_pace(int steps, int fastest)
{
    return steps == 0 || steps == fastest || steps * 2 == fastest;
}

static void check_gradient_steps(Color top, Color bottom)
{
    int red = channel_steps((unsigned)top >> 11, (unsigned)bottom >> 11);
    int green = channel_steps((unsigned)(top >> 5) & 63u, (unsigned)(bottom >> 5) & 63u);
    int blue = channel_steps((unsigned)top & 31u, (unsigned)bottom & 31u);
    int fastest = red > green ? (red > blue ? red : blue) : (green > blue ? green : blue);
    CHECK(keeps_pace(red, fastest));
    CHECK(keeps_pace(green, fastest));
    CHECK(keeps_pace(blue, fastest));
}

static void every_new_palette_gradient_steps_its_channels_together(void)
{
    for (int theme = THEME_FJORD; theme < THEME_COUNT; theme++) {
        if (theme == THEME_MESH) {
            continue;
        }
        Theme styled = styled_theme(false, (StyledChoice){.theme = theme});
        check_gradient_steps(styled.colors->selection_top, styled.colors->selection_background);
        check_gradient_steps(styled.colors->header_top, styled.colors->header_background);
    }
}

static void an_accent_tints_dark_and_light_and_leaves_signature_themes_alone(void)
{
    for (int theme = 0; theme < THEME_COUNT; theme++) {
        Theme blue = styled_theme(false, (StyledChoice){.theme = theme, .accent = 0});
        Theme red = styled_theme(false, (StyledChoice){.theme = theme, .accent = 1});
        bool tinted = theme == THEME_DARK || theme == THEME_LIGHT || theme == THEME_MESH;
        CHECK_EQUAL(tinted, takes_accent(theme));
        CHECK_EQUAL(tinted, blue.colors->selection_background != red.colors->selection_background);
    }
    Theme fjord = styled_theme(false, (StyledChoice){.theme = THEME_FJORD, .accent = 5});
    CHECK_EQUAL(COLOR_RGB(128, 168, 200), fjord.colors->selection_background);
}

static void the_flat_highlight_changes_only_gradient_themes(void)
{
    for (int theme = 0; theme < THEME_COUNT; theme++) {
        Theme gradient = styled_theme(false, (StyledChoice){.theme = theme});
        Theme flat = styled_theme(false, (StyledChoice){.theme = theme, .flat = true});
        bool gradient_theme = gradient.selection == THEME_SELECTION_GRADIENT;
        CHECK_EQUAL(gradient_theme, takes_highlight(theme));
        CHECK_EQUAL(gradient_theme ? THEME_SELECTION_FLAT : gradient.selection, flat.selection);
        Color top = takes_accent(theme) ? gradient.colors->selection_background
                                        : gradient.colors->selection_top;
        CHECK_EQUAL(top, flat.colors->selection_top);
        CHECK_EQUAL(gradient.colors->selection_shine, flat.colors->selection_shine);
    }
    CHECK(takes_highlight(THEME_FJORD));
    CHECK(takes_highlight(THEME_DUSK));
    CHECK(takes_highlight(THEME_PAPER));
    CHECK(!takes_highlight(THEME_NEON));
}

static void choose_option(int option)
{
    tap(KEY_PLAY);
    move_down(option);
    tap(KEY_PLAY);
    CHECK(title_is("Display"));
}

static void choosing_a_theme_leaves_the_stored_accent_and_highlight_untouched(void)
{
    start_app_with_library();
    open_top_setting(SETTINGS_FIRST_GROUP_INDEX + (int)SETTINGS_DISPLAY);
    move_down(DISPLAY_ACCENT_ROW);
    choose_option(3);
    move_down(DISPLAY_HIGHLIGHT_ROW - DISPLAY_ACCENT_ROW);
    choose_option(1);
    move_up(DISPLAY_HIGHLIGHT_ROW - DISPLAY_THEME_ROW);
    choose_option(THEME_NEON);
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(THEME_NEON, settings.options[OPTION_THEME]);
    CHECK_EQUAL(3, settings.options[OPTION_ACCENT]);
    CHECK_EQUAL(1, settings.options[OPTION_HIGHLIGHT]);
}

static void cover_flow_keeps_a_dark_themes_text_and_falls_back_to_dark_for_light_themes(void)
{
    Theme dark = styled_theme(false, (StyledChoice){.theme = THEME_DARK, .accent = 2});
    for (int theme = 0; theme < THEME_COUNT; theme++) {
        StyledChoice choice = {.theme = theme, .accent = 2};
        Theme styled = styled_theme(false, choice);
        Theme stage = staged_theme(false, choice);
        const Theme *expected = is_stage_theme(theme) ? &styled : &dark;
        CHECK_EQUAL(expected->colors->text, stage.colors->text);
        CHECK_EQUAL(expected->colors->text_secondary, stage.colors->text_secondary);
        CHECK_EQUAL(expected->colors->divider, stage.colors->divider);
    }
}

static ThemePackage theme_file_with_text(Color text, Color text_secondary)
{
    ThemePackage package = {.colors = DEFAULT_THEME_DARK_COLORS, .boxes = THEME_STANDARD_BOXES};
    package.colors.background = COLOR_RGB(236, 233, 216);
    package.colors.text = text;
    package.colors.text_secondary = text_secondary;
    package.colors.divider = COLOR_RGB(172, 168, 153);
    return package;
}

static Theme staged_file_theme(const ThemePackage *package)
{
    Theme theme = default_theme_for(false);
    default_theme_stage(&theme, package, (ThemeChoice){0}, &tinted_colors[0]);
    return theme;
}

static void cover_flow_falls_back_to_dark_for_a_theme_file_with_dark_text(void)
{
    ThemePackage package = theme_file_with_text(COLOR_RGB(0, 0, 0), COLOR_RGB(59, 59, 59));
    Theme stage = staged_file_theme(&package);
    CHECK(!default_theme_stage_keeps_colors(&package));
    CHECK_EQUAL(DEFAULT_THEME_DARK_COLORS.text, stage.colors->text);
    CHECK_EQUAL(DEFAULT_THEME_DARK_COLORS.text_secondary, stage.colors->text_secondary);
    CHECK_EQUAL(DEFAULT_THEME_DARK_COLORS.divider, stage.colors->divider);
}

static void cover_flow_falls_back_to_dark_when_only_the_secondary_text_is_too_dim(void)
{
    ThemePackage package = theme_file_with_text(COLOR_RGB(255, 255, 255), COLOR_RGB(80, 80, 80));
    Theme stage = staged_file_theme(&package);
    CHECK(!default_theme_stage_keeps_colors(&package));
    CHECK_EQUAL(DEFAULT_THEME_DARK_COLORS.text_secondary, stage.colors->text_secondary);
}

static void cover_flow_keeps_a_theme_files_colours_when_its_text_reads_on_black(void)
{
    ThemePackage package = theme_file_with_text(COLOR_RGB(255, 134, 71), COLOR_RGB(179, 97, 50));
    Theme stage = staged_file_theme(&package);
    CHECK(default_theme_stage_keeps_colors(&package));
    CHECK_EQUAL(package.colors.text, stage.colors->text);
    CHECK_EQUAL(package.colors.text_secondary, stage.colors->text_secondary);
}

static void cover_flow_follows_a_theme_files_dark_choice_even_with_light_text(void)
{
    ThemePackage package = theme_file_with_text(COLOR_RGB(255, 255, 255), COLOR_RGB(200, 200, 200));
    package.flags = THEME_FLAG_DARK_COVER_FLOW;
    Theme stage = staged_file_theme(&package);
    CHECK(!default_theme_stage_keeps_colors(&package));
    CHECK_EQUAL(DEFAULT_THEME_DARK_COLORS.text_secondary, stage.colors->text_secondary);
}

static void an_unknown_theme_falls_back_to_dark(void)
{
    Theme unknown = styled_theme(false, (StyledChoice){.theme = THEME_COUNT + 3});
    Theme dark = styled_theme(false, (StyledChoice){.theme = THEME_DARK});
    CHECK_EQUAL(dark.colors->background, unknown.colors->background);
    CHECK_EQUAL(dark.colors->selection_top, unknown.colors->selection_top);
}

static void a_large_status_bar_grows_the_portrait_status_band(void)
{
    start_app_with_library();
    open_setting(SETTINGS_DISPLAY, DISPLAY_STATUS_BAR_ROW);
    CHECK(title_is("Portrait status bar"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Display"));
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(STATUS_BAR_LARGE, settings.options[OPTION_STATUS_BAR]);
    Theme portrait = default_theme_for(true);
    Theme large = portrait;
    default_theme_enlarge_status(&large);
    CHECK(large.metrics.status_height > portrait.metrics.status_height);
    CHECK(large.metrics.status_icon_size > portrait.metrics.status_icon_size);
    CHECK_EQUAL(large.metrics.header_height - large.metrics.status_height,
                portrait.metrics.header_height - portrait.metrics.status_height);
    Theme landscape = default_theme_for(false);
    Theme unchanged = landscape;
    default_theme_enlarge_status(&unchanged);
    CHECK_EQUAL(landscape.metrics.header_height, unchanged.metrics.header_height);
    CHECK_EQUAL(landscape.metrics.status_icon_size, unchanged.metrics.status_icon_size);
    CHECK(unchanged.fonts.status == NULL);
}

static void power_on_hold_is_asked_for_at_the_next_start(void)
{
    start_app_with_library();
    CHECK(!fake_hal_start_hold_required());
    open_setting(SETTINGS_BUTTONS, BUTTONS_POWER_ON_ROW);
    CHECK(title_is("Power on"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("Buttons"));
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(POWER_ON_HOLD, settings.options[OPTION_POWER_ON]);
    restart_app();
    CHECK(fake_hal_start_hold_required());
}

static const uint8_t HELLS_BELLS_LYRICS[] = "[ti:Hells Bells]\n[00:00.50]I'm a rolling thunder\n"
                                            "[00:05.00][00:09.00]Pouring rain\n";

static void synced_lyrics_beside_a_track_follow_its_position(void)
{
    start_app_with_library();
    fake_hal_add_file("/AC DC/Back In Black/1-01 - Hells Bells.lrc", HELLS_BELLS_LYRICS,
                      sizeof HELLS_BELLS_LYRICS - 1);
    play_first_album_track();
    CHECK(title_is("Now Playing"));
    CHECK(app_now_playing_lyric() != NULL);
    CHECK_EQUAL(0, strcmp("", app_now_playing_lyric()));
    fake_hal_audio_set_position(1000);
    wait_ms(20);
    CHECK_EQUAL(0, strcmp("I'm a rolling thunder", app_now_playing_lyric()));
    fake_hal_audio_set_position(9500);
    wait_ms(20);
    CHECK_EQUAL(0, strcmp("Pouring rain", app_now_playing_lyric()));
    hold(KEY_PLAY);
    CHECK(app_now_playing_lyric() == NULL);
}

static void lyrics_in_capitals_are_found_and_the_setting_hides_them(void)
{
    start_app_with_library();
    fake_hal_add_file("/AC DC/Back In Black/1-01 - Hells Bells.LRC", HELLS_BELLS_LYRICS,
                      sizeof HELLS_BELLS_LYRICS - 1);
    play_first_album_track();
    CHECK(app_now_playing_lyric() != NULL);
    hold_back();
    open_setting(SETTINGS_LIBRARY, LIBRARY_LYRICS_ROW);
    CHECK(title_is("Lyrics"));
    move_down(1);
    tap(KEY_PLAY);
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(LYRICS_OFF, settings.options[OPTION_LYRICS]);
    hold_back();
    tap(KEY_MENU);
    CHECK(title_is("Now Playing"));
    CHECK(app_now_playing_lyric() == NULL);
}

static const uint8_t LONG_LYRICS[] =
    "[00:00.50]First line\n[00:01.00]\n"
    "[00:02.00]A much longer line of lyrics that cannot fit on one row of the screen at all\n"
    "[00:03.00]Fourth\n[00:04.00]Fifth\n[00:05.00]Sixth\n[00:06.00]Seventh\n[00:07.00]Eighth\n";

static void the_playing_row_of_up_next_opens_and_closes_the_lyrics_page(void)
{
    start_app_with_library();
    fake_hal_add_file("/AC DC/Back In Black/1-01 - Hells Bells.lrc", LONG_LYRICS,
                      sizeof LONG_LYRICS - 1);
    play_first_album_track();
    CHECK(!app_now_playing_shows_lyrics_page());
    tap(KEY_MENU);
    CHECK(title_is("Up Next"));
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
    CHECK(app_now_playing_shows_lyrics_page());
    for (uint32_t position = 0; position < 9000; position += 500) {
        fake_hal_audio_set_position(position);
        wait_ms(20);
    }
    hold(KEY_PLAY);
    CHECK(!app_now_playing_shows_lyrics_page());
    tap(KEY_BACK);
    CHECK(app_now_playing_shows_lyrics_page());
    tap(KEY_BACK);
    CHECK(title_is("Now Playing"));
    CHECK(!app_now_playing_shows_lyrics_page());
    tap(KEY_MENU);
    tap(KEY_PLAY);
    CHECK(app_now_playing_shows_lyrics_page());
    hold_back();
    CHECK(title_is("EchoPod"));
    tap(KEY_MENU);
    CHECK(title_is("Now Playing"));
    CHECK(!app_now_playing_shows_lyrics_page());
}

static void without_lyrics_the_playing_row_only_closes_up_next(void)
{
    start_app_with_library();
    play_first_album_track();
    tap(KEY_MENU);
    CHECK(title_is("Up Next"));
    tap(KEY_PLAY);
    CHECK(title_is("Now Playing"));
    CHECK(!app_now_playing_shows_lyrics_page());
}

static void a_track_without_lyrics_shows_none(void)
{
    start_app_with_library();
    play_first_album_track();
    CHECK(title_is("Now Playing"));
    CHECK(app_now_playing_lyric() == NULL);
}

typedef enum ShotState {
    SHOT_PLAYING,
    SHOT_PAUSED,
    SHOT_SCRUBBING,
    SHOT_VOLUME,
    SHOT_BADGE,
    SHOT_LYRICS,
    SHOT_NO_COVER,
    SHOT_STATE_COUNT
} ShotState;

typedef enum ShotLayout {
    SHOT_LANDSCAPE,
    SHOT_PORTRAIT,
    SHOT_PORTRAIT_LARGE,
    SHOT_LAYOUT_COUNT
} ShotLayout;

enum {
    SHOT_POSITION_MS = 61000,
    SHOT_SECOND_ALBUM = 1
};

static Orientation keeping_portrait(void)
{
    return swapping_portrait() == ORIENTATION_PORTRAIT ? ORIENTATION_PORTRAIT_FLIPPED
                                                       : ORIENTATION_PORTRAIT;
}

typedef struct ShotSetup {
    ShotLayout layout;
    ShotState state;
    uint8_t face;
    bool faces_present;
} ShotSetup;

static void start_app_for_shot(ShotSetup setup)
{
    Settings settings = settings_defaults();
    settings.orientation =
        setup.layout == SHOT_LANDSCAPE ? ORIENTATION_LANDSCAPE : keeping_portrait();
    settings.options[OPTION_STATUS_BAR] =
        setup.layout == SHOT_PORTRAIT_LARGE ? STATUS_BAR_LARGE : STATUS_BAR_STANDARD;
    settings.options[OPTION_NOW_PLAYING_FACE] = setup.face;
    start_app_with_settings(&settings);
    fake_hal_set_np_faces(setup.faces_present);
}

static void play_for_shot(ShotState state)
{
    if (state == SHOT_LYRICS) {
        fake_hal_add_file("/AC DC/Back In Black/1-01 - Hells Bells.lrc", HELLS_BELLS_LYRICS,
                          sizeof HELLS_BELLS_LYRICS - 1);
    }
    if (state == SHOT_NO_COVER) {
        open_music_entry(MUSIC_ALBUMS_INDEX);
        move_down(SHOT_SECOND_ALBUM);
        tap(KEY_PLAY);
        tap(KEY_PLAY);
    } else {
        play_first_album_track();
    }
    fake_hal_audio_set_position(state == SHOT_LYRICS ? 1000 : SHOT_POSITION_MS);
    wait_ms(SLIDE_DURATION_MS);
    step();
    step();
}

static void reach_shot_state(ShotState state)
{
    switch (state) {
    case SHOT_PAUSED:
        tap(KEY_PLAY);
        wait_ms(NOW_PLAYING_BADGE_MS);
        break;
    case SHOT_SCRUBBING:
        hold(KEY_PLAY);
        move_down(2);
        break;
    case SHOT_VOLUME:
        tap(KEY_VOLUME_UP);
        break;
    case SHOT_BADGE:
        tap(KEY_PLAY);
        break;
    default:
        break;
    }
}

static uint32_t screen_hash(void)
{
    bool portrait = fake_hal_display_rotation() != HAL_DISPLAY_LANDSCAPE;
    int width = portrait ? HAL_DISPLAY_SHORT_SIDE : HAL_DISPLAY_LONG_SIDE;
    int height = portrait ? HAL_DISPLAY_LONG_SIDE : HAL_DISPLAY_SHORT_SIDE;
    uint32_t hash = HASH_START;
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            uint16_t pixel = fake_hal_pixel(x, y);
            hash = hash_update(hash, &pixel, sizeof pixel);
        }
    }
    return hash;
}

static void reach_shot(ShotSetup setup)
{
    start_app_for_shot(setup);
    play_for_shot(setup.state);
    reach_shot_state(setup.state);
}

static uint32_t shot_hash(ShotSetup setup)
{
    reach_shot(setup);
    return screen_hash();
}

static const uint32_t STANDARD_SHOT_HASHES[SHOT_LAYOUT_COUNT][SHOT_STATE_COUNT] = {
    {0xD85EFC32U, 0xB6900B31U, 0x5C6D94A2U, 0xEEF8309CU, 0x02C98651U, 0xB9B220AEU, 0xF2A5A9BCU},
    {0x6AAFCF5FU, 0x4399E6B7U, 0x64CAA383U, 0x15AB758AU, 0x0E3E4DDFU, 0xD613A892U, 0x1ECD6D48U},
    {0x8F200FC4U, 0x0FD22AA3U, 0xB65AB530U, 0x0925EE81U, 0x426118CBU, 0x7E22F99DU, 0x18AF1BF7U},
};

static void the_standard_now_playing_keeps_its_pixels(void)
{
    for (int layout = 0; layout < SHOT_LAYOUT_COUNT; layout++) {
        for (int state = 0; state < SHOT_STATE_COUNT; state++) {
            ShotSetup setup = {(ShotLayout)layout, (ShotState)state, NP_FACE_STANDARD, true};
            CHECK_EQUAL(STANDARD_SHOT_HASHES[layout][state], shot_hash(setup));
        }
    }
}

static const uint8_t SHOT_FACES[2] = {NP_FACE_CASSETTE, NP_FACE_TURNTABLE};
static const ShotLayout SHOT_LAYOUTS[2] = {SHOT_LANDSCAPE, SHOT_PORTRAIT};

static const uint32_t FACE_SHOT_HASHES[2][2][SHOT_STATE_COUNT] = {
    {{0x396A393BU, 0x597D1834U, 0x43849A9FU, 0xCFF2446DU, 0x597D1834U, 0x6D9C1AABU, 0x8012DFC1U},
     {0xA645C254U, 0x3F3621E0U, 0xE0A0EB67U, 0x1F7EA59BU, 0x3F3621E0U, 0xA1865489U, 0x5F7ED099U}},
    {{0x9ADECCFBU, 0xA280B960U, 0x636CB1C6U, 0x6E36D80DU, 0x1BBBB831U, 0xB728924DU, 0x848B2E48U},
     {0x01E2A60BU, 0x17BDAA38U, 0x7D36264EU, 0x304BCF05U, 0xBEC6BF09U, 0x57F4736FU, 0xF6A14BE9U}},
};

static void the_cassette_and_turntable_frames_keep_their_pixels_in_every_state(void)
{
    for (int face = 0; face < 2; face++) {
        for (int layout = 0; layout < 2; layout++) {
            for (int state = 0; state < SHOT_STATE_COUNT; state++) {
                ShotSetup setup = {SHOT_LAYOUTS[layout], (ShotState)state, SHOT_FACES[face], true};
                CHECK_EQUAL(FACE_SHOT_HASHES[face][layout][state], shot_hash(setup));
            }
        }
    }
}

static void a_playing_face_changes_pixels_a_tick_later_and_a_paused_one_does_not(void)
{
    ShotSetup playing = {SHOT_LANDSCAPE, SHOT_PLAYING, NP_FACE_CASSETTE, true};
    reach_shot(playing);
    long pixels = fake_hal_pixels_written();
    fake_hal_audio_set_position(SHOT_POSITION_MS + NP_FACE_TICK_MS);
    wait_ms(NP_FACE_TICK_MS);
    CHECK(fake_hal_pixels_written() > pixels);
}

static const uint8_t UNTIMED_LYRICS[] = "first line\nsecond line\n";

static void untimed_lyrics_do_not_replace_the_artist_on_a_face(void)
{
    ShotSetup setup = {SHOT_LANDSCAPE, SHOT_PLAYING, NP_FACE_CASSETTE, true};
    start_app_for_shot(setup);
    fake_hal_add_file("/AC DC/Back In Black/1-01 - Hells Bells.lrc", UNTIMED_LYRICS,
                      sizeof UNTIMED_LYRICS - 1);
    play_for_shot(SHOT_PLAYING);
    CHECK_EQUAL(FACE_SHOT_HASHES[0][0][SHOT_PLAYING], screen_hash());
}

static const ThemeColors *own_colors(void)
{
    return &theme_store_package()->colors;
}

static void the_standard_face_is_drawn_when_the_face_code_is_missing_or_unknown(void)
{
    for (int layout = 0; layout < SHOT_LAYOUT_COUNT; layout++) {
        uint32_t standard = STANDARD_SHOT_HASHES[layout][SHOT_PLAYING];
        ShotSetup missing = {(ShotLayout)layout, SHOT_PLAYING, NP_FACE_CASSETTE, false};
        ShotSetup shown = {(ShotLayout)layout, SHOT_PLAYING, NP_FACE_CASSETTE, true};
        ShotSetup newer = {(ShotLayout)layout, SHOT_PLAYING, NP_FACE_OPTION_SLOTS - 1, true};
        uint32_t without = shot_hash(missing);
        CHECK_EQUAL(own_colors()->header_top, fake_hal_pixel(2, 0));
        CHECK(without != shot_hash(shown));
        CHECK_EQUAL(standard, shot_hash(newer));
    }
}

static const ThemeColors *face_chrome(int face)
{
    SceneCode code;
    const ThemeColors *chrome = NULL;
    (void)face;
    return theme_store_scene(THEME_SCENE_NOW_PLAYING, &code, &chrome) ? chrome : NULL;
}

static bool header_shows(Color color)
{
    for (int y = 0; y < DEFAULT_THEME.metrics.header_height; y++) {
        for (int x = 0; x < DEFAULT_THEME.metrics.screen_width; x++) {
            if (fake_hal_pixel(x, y) == color) {
                return true;
            }
        }
    }
    return false;
}

static void charge_the_battery(void)
{
    fake_hal_set_battery((HalBattery){
        .known = true, .percent = 60, .charging = true, .usb_power = true, .millivolts = 3900});
}

static void the_header_and_status_bar_take_the_face_colours_until_home(void)
{
    ShotSetup setup = {SHOT_LANDSCAPE, SHOT_PLAYING, NP_FACE_CASSETTE, true};
    reach_shot(setup);
    charge_the_battery();
    wait_ms(IDLE_MS);
    const ThemeColors *face = face_chrome(NP_FACE_CASSETTE);
    CHECK_EQUAL(face->header_top, fake_hal_pixel(2, 0));
    CHECK(header_shows(face->success));
    hold_back();
    wait_ms(SLIDE_DURATION_MS);
    CHECK(title_is("EchoPod"));
    CHECK_EQUAL(own_colors()->header_top, fake_hal_pixel(2, 0));
    CHECK(own_colors()->header_top != face->header_top);
}

static bool shows_chrome_of(const ThemeColors *chrome)
{
    return fake_hal_pixel(2, 0) == chrome->header_top && header_shows(chrome->success);
}

static void leaving_a_face_flips_the_header_and_status_bar_at_the_midpoint(void)
{
    ShotSetup setup = {SHOT_LANDSCAPE, SHOT_PLAYING, NP_FACE_CASSETTE, true};
    reach_shot(setup);
    charge_the_battery();
    wait_ms(KEY_HOLD_MS);
    const ThemeColors *face = face_chrome(NP_FACE_CASSETTE);
    hold_back();
    CHECK(title_is("EchoPod"));
    CHECK(shows_chrome_of(face));
    wait_ms(SLIDE_DURATION_MS * 3 / 4);
    CHECK(shows_chrome_of(own_colors()));
}

static void entering_a_face_flips_the_header_and_status_bar_at_the_midpoint(void)
{
    ShotSetup setup = {SHOT_LANDSCAPE, SHOT_PLAYING, NP_FACE_CASSETTE, true};
    reach_shot(setup);
    charge_the_battery();
    hold_back();
    wait_ms(SLIDE_DURATION_MS);
    const ThemeColors *face = face_chrome(NP_FACE_CASSETTE);
    tap(KEY_MENU);
    CHECK(title_is("Now Playing"));
    CHECK(shows_chrome_of(own_colors()));
    wait_ms(SLIDE_DURATION_MS * 3 / 4);
    CHECK(shows_chrome_of(face));
}

static void each_face_chrome_background_matches_the_backdrop_that_face_draws(void)
{
    for (int face = NP_FACE_CASSETTE; face < NP_FACE_COUNT; face++) {
        ShotSetup setup = {SHOT_LANDSCAPE, SHOT_PLAYING, (uint8_t)face, true};
        reach_shot(setup);
        const ThemeColors *chrome = face_chrome(face);
        CHECK_EQUAL(chrome->background, fake_hal_pixel(0, DEFAULT_THEME.metrics.header_height));
    }
}

static void choose_theme(int theme)
{
    open_setting(SETTINGS_DISPLAY, DISPLAY_THEME_ROW);
    move_down(theme);
    tap(KEY_PLAY);
    CHECK(title_is("Display"));
}

static void a_face_theme_chosen_in_settings_applies_without_a_restart(void)
{
    start_app_with_library();
    play_first_album_track();
    wait_ms(SLIDE_DURATION_MS);
    CHECK_EQUAL(DEFAULT_THEME.colors->header_top, fake_hal_pixel(2, 0));
    hold_back();
    choose_theme(THEME_LCD);
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(THEME_LCD, settings.options[OPTION_THEME]);
    hold_back();
    tap(KEY_MENU);
    wait_ms(SLIDE_DURATION_MS);
    const ThemeColors *face = face_chrome(NP_FACE_LCD);
    CHECK_EQUAL(face->header_top, fake_hal_pixel(2, 0));
    CHECK_EQUAL(face->background, fake_hal_pixel(2, HAL_DISPLAY_HEIGHT / 2));
}

static void a_paused_face_frame_followed_by_an_idle_frame_sends_nothing(void)
{
    ShotSetup setup = {SHOT_LANDSCAPE, SHOT_PAUSED, NP_FACE_CASSETTE, true};
    reach_shot(setup);
    wait_ms(NOW_PLAYING_BADGE_MS);
    step();
    long pixels = fake_hal_pixels_written();
    int presents = fake_hal_present_count();
    wait_ms(IDLE_MS);
    CHECK_EQUAL(presents + 1, fake_hal_present_count());
    CHECK_EQUAL(pixels, fake_hal_pixels_written());
}

static bool role_is_chrome(size_t offset)
{
    return offset == ROLE(background) || offset == ROLE(text_tertiary) ||
           offset == ROLE(header_background) || offset == ROLE(header_top) ||
           offset == ROLE(header_text) || offset == ROLE(divider) || offset == ROLE(danger) ||
           offset == ROLE(success);
}

static void every_face_chrome_meets_the_floors_of_the_roles_it_draws(void)
{
    for (int face = NP_FACE_CASSETTE; face < NP_FACE_COUNT; face++) {
        const ThemeColors *colors = face_chrome(face);
        for (size_t check = 0; check < sizeof ROLE_FLOORS / sizeof ROLE_FLOORS[0]; check++) {
            ContrastCheck floor = ROLE_FLOORS[check];
            if (!role_is_chrome(floor.foreground) || !role_is_chrome(floor.background)) {
                continue;
            }
            double ratio = contrast(role_color(colors, floor.foreground),
                                    role_color(colors, floor.background));
            if (ratio < floor.floor) {
                CHECK_EQUAL(1000 * face + (int)check, (int)(ratio * 100.0));
            }
        }
        check_gradient_steps(colors->header_top, colors->header_background);
    }
}

static void start_app_with_clock(bool clock_on)
{
    static uint8_t clock_settings[SETTINGS_FILE_SIZE];
    Settings settings = settings_defaults();
    settings.options[OPTION_CLOCK] = clock_on ? CLOCK_ON : CLOCK_OFF;
    settings_encode(&settings, clock_settings);
    fake_hal_reset();
    fake_hal_add_file("/.echo/settings.bin", clock_settings, sizeof clock_settings);
    fake_hal_set_time((HalTime){.present = true,
                                .valid = true,
                                .year = 2026,
                                .month = 11,
                                .day = 5,
                                .hour = 12,
                                .minute = 34});
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    step();
}

static void start_app_with_play_modes(bool icons_on, ShuffleMode shuffle)
{
    static uint8_t mode_settings[SETTINGS_FILE_SIZE];
    Settings settings = settings_defaults();
    settings.options[OPTION_PLAY_MODE_ICONS] = icons_on ? PLAY_MODE_ICONS_ON : PLAY_MODE_ICONS_OFF;
    settings.shuffle = shuffle;
    settings.repeat = REPEAT_ONE;
    settings_encode(&settings, mode_settings);
    fake_hal_reset();
    fake_hal_add_file("/.echo/settings.bin", mode_settings, sizeof mode_settings);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    step();
}

static void the_status_bar_shows_shuffle_and_repeat_only_when_the_setting_is_on(void)
{
    Rect shuffle = status_bar_shuffle_area(&DEFAULT_THEME);
    Rect repeat = status_bar_repeat_area(&DEFAULT_THEME);
    start_app_with_play_modes(false, SHUFFLE_SONGS);
    CHECK(!area_has_color(shuffle, DEFAULT_THEME.colors->header_text));
    CHECK(!area_has_color(repeat, DEFAULT_THEME.colors->header_text));
    start_app_with_play_modes(true, SHUFFLE_SONGS);
    CHECK(area_has_color(shuffle, DEFAULT_THEME.colors->header_text));
    CHECK(area_has_color(repeat, DEFAULT_THEME.colors->header_text));
}

static void repeat_takes_the_shuffle_slot_while_shuffle_is_off(void)
{
    Rect shuffle = status_bar_shuffle_area(&DEFAULT_THEME);
    Rect repeat = status_bar_repeat_area(&DEFAULT_THEME);
    start_app_with_play_modes(true, SHUFFLE_OFF);
    CHECK(area_has_color(shuffle, DEFAULT_THEME.colors->header_text));
    CHECK(!area_has_color(repeat, DEFAULT_THEME.colors->header_text));
}

static HalTime chip_on(uint16_t year, uint8_t month, uint8_t day)
{
    return (HalTime){
        .present = true, .valid = true, .year = year, .month = month, .day = day, .hour = 12};
}

static uint32_t day_of(uint32_t year, uint32_t month, uint32_t day)
{
    return wall_clock_days_from_civil(year, month, day);
}

static void a_clock_dated_before_the_firmware_shows_no_time(void)
{
    StatusBarState state = {.clock = "12:34"};
    Rect clock = status_bar_clock_area(&DEFAULT_THEME, state);
    start_app_with_clock(true);
    CHECK(area_has_color(clock, DEFAULT_THEME.colors->header_text));
    fake_hal_set_time(chip_on(2026, 1, 14));
    fake_hal_set_build_day(day_of(2026, 11, 1));
    app_forget_clock();
    restart_app();
    step();
    CHECK(!area_has_color(clock, DEFAULT_THEME.colors->header_text));
}

static void the_landscape_clock_and_battery_show_at_every_minute(void)
{
    char text[8] = "00:00";
    StatusBarState state = {.battery_known = true, .battery_percent = 100, .clock = text};
    int hidden = 0;
    for (int minute = 0; minute < 24 * 60; minute++) {
        int hour = minute / 60;
        text[0] = (char)('0' + hour / 10);
        text[1] = (char)('0' + hour % 10);
        text[3] = (char)('0' + minute % 60 / 10);
        text[4] = (char)('0' + minute % 10);
        Rect clock = status_bar_clock_area(&DEFAULT_THEME, state);
        hidden += rect_is_empty(clock) ? 1 : 0;
        Rect percent = status_bar_percent_area(&DEFAULT_THEME, "100%", false);
        hidden += HAL_DISPLAY_WIDTH - DEFAULT_THEME.metrics.header_inset > percent.x ? 1 : 0;
    }
    CHECK_EQUAL(0, hidden);
}

static uint32_t last_play_time(void)
{
    HistoryRecord records[16];
    play_first_album_track();
    wait_ms(40000);
    app_release_audio();
    int count = history_records(records, 16);
    CHECK(count >= 2);
    CHECK_EQUAL(HISTORY_PLAY, records[count - 2].kind);
    return records[count - 2].unix_time;
}

static void the_listen_history_has_no_time_while_the_clock_predates_the_firmware(void)
{
    start_app_with_history_and_chip(true, chip_on(2026, 1, 14), day_of(2026, 11, 1));
    CHECK_EQUAL(0, last_play_time());
    start_app_with_history_and_chip(true, chip_on(2026, 11, 5), day_of(2026, 11, 1));
    CHECK(last_play_time() >= day_of(2026, 11, 5) * 86400u);
}

static bool log_after_a_play(bool history_on)
{
    uint32_t size = 0;
    start_app_with_history_and_chip(history_on, chip_on(2026, 11, 5), day_of(2026, 11, 1));
    fake_hal_set_reserve_result(HAL_RESERVE_CREATED);
    play_first_album_track();
    wait_ms(40000);
    app_release_audio();
    struct ListenHistory *history = app_history_to_export();
    CHECK_EQUAL(history_on, history != NULL);
    if (history != NULL) {
        (void)scrobbler_log_write(history, hal_system_version());
    }
    const char *log = (const char *)fake_hal_file_bytes(SCROBBLER_LOG_PATH, &size);
    static const char HEADER[] = "#AUDIOSCROBBLER/1.1\n#TZ/UTC\n#CLIENT/EchoPod test\n";
    if (log == NULL) {
        return false;
    }
    CHECK(size > sizeof HEADER && memcmp(log, HEADER, sizeof HEADER - 1) == 0);
    CHECK_EQUAL('\n', log[size - 1]);
    CHECK(memchr(log + sizeof HEADER - 1, '\n', size - sizeof HEADER) == NULL);
    uint32_t mark_size = 0;
    const uint8_t *mark = fake_hal_file_bytes(SCROBBLER_MARK_PATH, &mark_size);
    CHECK(mark != NULL && mark_size == SCROBBLER_MARK_BYTES);
    return true;
}

static void connecting_writes_the_scrobbler_log_while_the_history_is_on(void)
{
    CHECK(log_after_a_play(true));
    CHECK(!log_after_a_play(false));
}

static void start_with_new_firmware(HalTime chip)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    step();
    fake_hal_set_version("newer");
    fake_hal_set_time(chip);
    fake_hal_set_build_day(day_of(2026, 11, 1));
    app_forget_clock();
    restart_app();
    app_show_splash();
    step();
}

static void a_new_firmware_asks_once_for_the_clock_after_the_start_up_screen(void)
{
    start_with_new_firmware(chip_on(2026, 1, 14));
    CHECK(title_is("EchoPod"));
    wait_ms(SPLASH_MS);
    CHECK(title_is("Set the date and time?"));
    move_down(1);
    tap(KEY_PLAY);
    CHECK(title_is("EchoPod"));
    restart_app();
    app_show_splash();
    wait_ms(SPLASH_MS);
    wait_ms(SPLASH_MS);
    CHECK(title_is("EchoPod"));
}

static void set_now_opens_the_date_and_time_at_the_build_date(void)
{
    start_with_new_firmware(chip_on(2026, 1, 14));
    wait_ms(SPLASH_MS);
    tap(KEY_PLAY);
    CHECK(title_is("Date & time"));
    tap(KEY_PLAY);
    move_down(1);
    move_up(1);
    tap(KEY_BACK);
    tap(KEY_BACK);
    CHECK(title_is("EchoPod"));
    CHECK_EQUAL(1, fake_hal_time_write_count());
    CHECK_EQUAL(2026, fake_hal_time().year);
    CHECK_EQUAL(11, fake_hal_time().month);
    CHECK_EQUAL(1, fake_hal_time().day);
}

static void a_new_firmware_does_not_ask_when_the_clock_is_set(void)
{
    start_with_new_firmware(chip_on(2026, 11, 5));
    wait_ms(SPLASH_MS);
    wait_ms(SPLASH_MS);
    CHECK(title_is("EchoPod"));
}

static void the_header_shows_the_time_only_while_the_clock_setting_is_on(void)
{
    StatusBarState state = {.clock = "12:34"};
    Rect clock = status_bar_clock_area(&DEFAULT_THEME, state);
    CHECK(clock.width > 0);
    start_app_with_clock(true);
    CHECK(area_has_color(clock, DEFAULT_THEME.colors->header_text));
    start_app_with_clock(false);
    CHECK(!area_has_color(clock, DEFAULT_THEME.colors->header_text));
}

static void a_clock_record_written_over_usb_sets_the_clock(void)
{
    start_app_with_library();
    fake_hal_set_time((HalTime){.present = true, .low_voltage = true});
    uint8_t record[CLOCK_RECORD_BYTES] = {'E', 'C', 'L', 'K', 1};
    uint32_t unix_time = 1793880000u;
    for (int index = 0; index < 4; index++) {
        record[8 + index] = (uint8_t)(unix_time >> (8 * index));
    }
    record[12] = 60;
    uint32_t check = hash_update(HASH_START, record, 16);
    for (int index = 0; index < 4; index++) {
        record[16 + index] = (uint8_t)(check >> (8 * index));
    }
    CHECK(hal_file_write(CLOCK_RECORD_PATH, record, sizeof record));
    step();
    CHECK_EQUAL(0, fake_hal_time_write_count());
    app_request_rescan_if_music_changed();
    step();
    CHECK_EQUAL(1, fake_hal_time_write_count());
    CHECK_EQUAL(13, fake_hal_time().hour);
    CHECK_EQUAL(0, fake_hal_time().minute);
    CHECK_EQUAL(5, fake_hal_time().day);
    Settings settings;
    CHECK(saved_settings(&settings));
    CHECK_EQUAL(wall_clock_zone_of(60), settings.options[OPTION_TIME_ZONE]);
}

static void a_listen_history_turned_off_records_nothing(void)
{
    HistoryRecord records[16];
    start_app_with_history(false);
    int before = history_records(records, 16);
    play_first_album_track();
    wait_ms(40000);
    app_release_audio();
    hold_power();
    CHECK_EQUAL(before, history_records(records, 16));
}

static void remember_theme_file(const char *name)
{
    static uint8_t record[28];
    memset(record, 0, sizeof record);
    memcpy(record, "ETHS", 4);
    memcpy(record + 4, name, strlen(name));
    fake_hal_add_file(THEME_STORE_PATH, record, sizeof record);
}

static void start_app_wearing(const char *fixture, const char *name)
{
    uint32_t size = 0;
    fake_hal_reset();
    char file[64];
    snprintf(file, sizeof file, "%s.echotheme", name);
    if (fixture != NULL) {
        theme_fixture_on_card(fixture, file, &size);
    }
    remember_theme_file(name);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    step();
}

static void a_remembered_theme_file_colours_the_screen_from_the_first_frame(void)
{
    start_app_wearing("ember.echotheme", "Ember");
    Color background = COLOR_RGB(0x18, 0x12, 0x10);
    CHECK(background != DEFAULT_THEME.colors->background);
    CHECK_EQUAL(background, fake_hal_pixel(2, HAL_DISPLAY_HEIGHT - 1));
}

static void a_theme_file_offers_its_accents_and_the_flat_highlight(void)
{
    Settings settings = settings_defaults();
    settings.options[OPTION_ACCENT] = 1;
    settings.options[OPTION_HIGHLIGHT] = 1;
    static uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    uint32_t size = 0;
    fake_hal_reset();
    fake_hal_add_file(SETTINGS_STORE_PATH, bytes, sizeof bytes);
    theme_fixture_on_card("light.echotheme", "Mine.echotheme", &size);
    remember_theme_file("Mine");
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    step();
    CHECK(theme_store_card());
    int row = DEFAULT_THEME.metrics.header_height + DEFAULT_THEME.metrics.row_height / 2;
    CHECK_EQUAL(COLOR_RGB(192, 38, 46), fake_hal_pixel(2, row));
}

static void without_its_built_in_themes_the_player_still_starts_dark(void)
{
    fake_hal_reset();
    fake_hal_set_builtin_themes(false);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    step();
    CHECK(theme_store_package() == NULL);
    CHECK_EQUAL(DEFAULT_THEME.colors->background, fake_hal_pixel(2, HAL_DISPLAY_HEIGHT - 1));
    CHECK(title_is("EchoPod"));
}

static void a_theme_file_draws_its_own_selection_box(void)
{
    start_app_wearing("ember.echotheme", "Ember");
    int row_top = DEFAULT_THEME.metrics.header_height;
    CHECK_EQUAL(COLOR_RGB(0xf8, 0xa0, 0x30), fake_hal_pixel(1, row_top + 4));
    CHECK_EQUAL(COLOR_RGB(0x38, 0x24, 0x18), fake_hal_pixel(4, row_top + 1));
}

static void a_theme_file_spaces_the_rows_it_draws(void)
{
    start_app_wearing("ember.echotheme", "Ember");
    int row_top = DEFAULT_THEME.metrics.header_height;
    Color fill = COLOR_RGB(0x38, 0x24, 0x18);
    CHECK(DEFAULT_THEME.metrics.row_height < 28);
    CHECK_EQUAL(fill, fake_hal_pixel(4, row_top + 27));
    CHECK(fill != fake_hal_pixel(4, row_top + 28));
}

static void a_theme_file_brings_its_icons_and_a_missing_one_brings_none(void)
{
    start_app_wearing("ember.echotheme", "Ember");
    const ThemeIcons *icons = theme_store_icons();
    CHECK(icons != NULL);
    CHECK_EQUAL(22, icons->masks[THEME_ICON_BATTERY].width);
    CHECK_EQUAL(7, icons->masks[THEME_ICON_CHEVRON].width);
    CHECK(icons->masks[THEME_ICON_CHEVRON].levels != NULL);
    start_app_wearing("dark.echotheme", "Dark");
    CHECK(theme_store_icons() != NULL);
    CHECK(theme_store_icons()->masks[THEME_ICON_BATTERY].levels == NULL);
    start_app_wearing(NULL, "Ember");
    CHECK(!theme_store_card());
    CHECK(theme_store_icons()->masks[THEME_ICON_CHEVRON].levels == NULL);
}

enum {
    PAPER_X = 10,
    PAPER_Y = 162
};

static Color paper_pixel(void)
{
    return fake_hal_pixel(PAPER_X, PAPER_Y);
}

static void a_theme_file_paints_its_wallpaper_from_the_first_frame(void)
{
    start_app_wearing("ember.echotheme", "Ember");
    CHECK_EQUAL(COLOR_RGB(0x22, 0x18, 0x14), paper_pixel());
    CHECK_EQUAL(COLOR_RGB(0x18, 0x12, 0x10), fake_hal_pixel(PAPER_X + 1, PAPER_Y));
    CHECK(theme_store_wallpaper(false)->ready);
}

static void a_wiped_wallpaper_is_never_drawn_and_comes_back_on_the_next_step(void)
{
    start_app_wearing("ember.echotheme", "Ember");
    fake_hal_wipe_theme_assets();
    app_show_notice("Busy", "Working");
    CHECK_EQUAL(COLOR_RGB(0x18, 0x12, 0x10), paper_pixel());
    CHECK(!theme_store_wallpaper(false)->ready);
    step();
    CHECK(theme_store_wallpaper(false)->ready);
    CHECK_EQUAL(COLOR_RGB(0x22, 0x18, 0x14), paper_pixel());
}

static void a_wallpaper_that_fails_its_check_leaves_the_plain_background(void)
{
    uint32_t size = 0;
    fake_hal_reset();
    uint8_t *bytes = theme_fixture_on_card("ember.echotheme", "Ember.echotheme", &size);
    bytes[size - 1] ^= 0x10;
    remember_theme_file("Ember");
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    step();
    step();
    CHECK_EQUAL(COLOR_RGB(0x18, 0x12, 0x10), paper_pixel());
    CHECK(!theme_store_wallpaper(false)->ready);
    CHECK(theme_store_icons() != NULL);
}

static void a_small_wallpaper_serves_the_upright_screen_too(void)
{
    start_app_wearing("ember.echotheme", "Ember");
    CHECK(theme_store_wallpaper(true) != NULL);
    start_app_wearing("dark.echotheme", "Dark");
    CHECK(theme_store_wallpaper(false) == NULL);
    CHECK(theme_store_wallpaper(true) == NULL);
}

static void start_app_lettered(LetteredSpoil spoil)
{
    uint32_t size = 0;
    fake_hal_reset();
    theme_fixture_lettered("Lettered.echotheme", spoil, &size);
    remember_theme_file("Lettered");
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    step();
}

static bool solid_square_in_first_row(Color color)
{
    int top = DEFAULT_THEME.metrics.header_height;
    for (int y = top; y + 4 <= top + DEFAULT_THEME.metrics.row_height; y++) {
        for (int x = 0; x < 80; x++) {
            bool solid = true;
            for (int cell = 0; cell < 16 && solid; cell++) {
                solid = fake_hal_pixel(x + cell % 4, y + cell / 4) == color;
            }
            if (solid) {
                return true;
            }
        }
    }
    return false;
}

static void a_theme_font_draws_the_letters_it_has_and_borrows_the_rest(void)
{
    start_app_lettered(LETTERED_SOUND);
    const Font *body = theme_store_font(THEME_FONT_BODY);
    CHECK(body != NULL);
    CHECK_EQUAL(2, body->glyph_count);
    CHECK_EQUAL(4, font_find_glyph(body, 'M')->width);
    CHECK(font_find_glyph(body, 'u') == font_find_glyph(DEFAULT_THEME.fonts.body, 'u'));
    CHECK(theme_store_font(THEME_FONT_TITLE) == NULL);
    CHECK(solid_square_in_first_row(DEFAULT_THEME_DARK_COLORS.selection_text));
    start_app_wearing("dark.echotheme", "Dark");
    CHECK(!solid_square_in_first_row(DEFAULT_THEME_DARK_COLORS.selection_text));
}

static void a_wiped_theme_font_borrows_every_letter_until_it_is_read_again(void)
{
    start_app_lettered(LETTERED_SOUND);
    fake_hal_wipe_theme_assets();
    app_show_notice("Busy", "Working");
    const Font *body = theme_store_font(THEME_FONT_BODY);
    CHECK_EQUAL(0, body->glyph_count);
    CHECK(font_find_glyph(body, 'M') == font_find_glyph(DEFAULT_THEME.fonts.body, 'M'));
    CHECK_EQUAL(DEFAULT_THEME.fonts.body->ascent, body->ascent);
    step();
    CHECK_EQUAL(2, theme_store_font(THEME_FONT_BODY)->glyph_count);
    CHECK(solid_square_in_first_row(DEFAULT_THEME_DARK_COLORS.selection_text));
}

static void a_theme_font_that_fails_its_checks_is_left_for_the_players_own(void)
{
    const LetteredSpoil spoils[] = {LETTERED_DAMAGED, LETTERED_OUT_OF_ORDER};
    for (int index = 0; index < 2; index++) {
        start_app_lettered(spoils[index]);
        CHECK(theme_store_package() != NULL);
        CHECK_EQUAL(0, theme_store_font(THEME_FONT_BODY)->glyph_count);
        CHECK(!solid_square_in_first_row(DEFAULT_THEME_DARK_COLORS.selection_text));
    }
}

static void a_wallpaper_lies_after_the_fonts_in_the_shared_memory(void)
{
    start_app_lettered(LETTERED_PAPERED);
    const Font *body = theme_store_font(THEME_FONT_BODY);
    const Wallpaper *wallpaper = theme_store_wallpaper(false);
    CHECK(wallpaper->ready);
    CHECK_EQUAL(2, body->glyph_count);
    CHECK_EQUAL(32, (const uint8_t *)(const void *)wallpaper->pairs -
                        (const uint8_t *)(const void *)body->glyphs);
    CHECK_EQUAL(0xFFFFu, wallpaper->pairs[0x01] & 0xFFFFu);
    CHECK_EQUAL(0u, wallpaper->pairs[0x01] >> 16);
}

static ThemeLayout unplaced(void)
{
    ThemeLayout layout;
    for (int id = 0; id < THEME_LAYOUT_COUNT; id++) {
        layout.boxes[id] = (ThemeLayoutBox){.align = THEME_ALIGN_UNSET};
    }
    return layout;
}

static void start_library_placed(const ThemeLayout *wide)
{
    uint32_t size = 0;
    uint32_t covers_size = 0;
    const uint8_t *bytes = fixture_bytes(&size);
    const uint8_t *covers = fixture_covers_bytes(&covers_size);
    fake_hal_reset();
    fake_hal_add_file("/.echo/library.db", bytes, size);
    fake_hal_add_file("/.echo/covers.bin", covers, covers_size);
    fake_hal_add_file("/.echo/build.tmp", NULL, 16 * 1024 * 1024);
    if (wide != NULL) {
        theme_fixture_placed("Placed.echotheme", wide, NULL, &size);
        remember_theme_file("Placed");
    }
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
}

static bool band_is_plain(Rect band, Color color)
{
    for (int y = band.y; y < band.y + band.height; y++) {
        for (int x = band.x; x < band.x + band.width; x++) {
            if (fake_hal_pixel(x, y) != color) {
                return false;
            }
        }
    }
    return true;
}

static Rect builtin_box(ThemeLayoutId id)
{
    ThemeLayout layout;
    app_now_playing_layout(&layout);
    ThemeLayoutBox box = layout.boxes[id];
    return (Rect){box.x, box.y + 2, box.width, box.height - 4};
}

static void a_theme_layout_moves_the_progress_bar_and_hides_the_title(void)
{
    Color background = DEFAULT_THEME_DARK_COLORS.background;
    start_library_placed(NULL);
    play_first_album_track();
    wait_ms(1000);
    Rect title = builtin_box(THEME_LAYOUT_TITLE);
    CHECK(!band_is_plain(title, background));
    ThemeLayout layout = unplaced();
    layout.boxes[THEME_LAYOUT_PROGRESS] = (ThemeLayoutBox){0, 100, 320, 6, THEME_ALIGN_LEFT};
    layout.boxes[THEME_LAYOUT_TITLE] = (ThemeLayoutBox){0, 0, 0, 22, THEME_ALIGN_LEFT};
    start_library_placed(&layout);
    play_first_album_track();
    wait_ms(1000);
    CHECK(title_is("Now Playing"));
    CHECK(theme_store_package() != NULL);
    CHECK(band_is_plain(title, background));
    CHECK_EQUAL(DEFAULT_THEME_DARK_COLORS.divider, fake_hal_pixel(160, 103));
    CHECK_EQUAL(background, fake_hal_pixel(160, 149));
    CHECK_EQUAL(title.x, builtin_box(THEME_LAYOUT_TITLE).x);
}

static void lyrics_hide_only_the_lines_they_overlap(void)
{
    Color background = DEFAULT_THEME_DARK_COLORS.background;
    start_library_placed(NULL);
    fake_hal_add_file("/AC DC/Back In Black/1-01 - Hells Bells.lrc", HELLS_BELLS_LYRICS,
                      sizeof HELLS_BELLS_LYRICS - 1);
    play_first_album_track();
    wait_ms(1000);
    fake_hal_audio_set_position(1000);
    wait_ms(1000);
    Rect artist = builtin_box(THEME_LAYOUT_ARTIST);
    Rect detail = builtin_box(THEME_LAYOUT_DETAIL);
    CHECK(band_is_plain(artist, background));
    ThemeLayout layout = unplaced();
    layout.boxes[THEME_LAYOUT_LYRICS] = (ThemeLayoutBox){10, 128, 300, 38, THEME_ALIGN_LEFT};
    start_library_placed(&layout);
    fake_hal_add_file("/AC DC/Back In Black/1-01 - Hells Bells.lrc", HELLS_BELLS_LYRICS,
                      sizeof HELLS_BELLS_LYRICS - 1);
    play_first_album_track();
    wait_ms(1000);
    fake_hal_audio_set_position(1000);
    wait_ms(1000);
    CHECK_EQUAL(0, strcmp("I'm a rolling thunder", app_now_playing_lyric()));
    CHECK(!band_is_plain(artist, background));
    CHECK(band_is_plain(detail, background));
}

static void a_remembered_theme_file_that_is_gone_leaves_the_built_in_theme(void)
{
    start_app_wearing(NULL, "Ember");
    CHECK_EQUAL(DEFAULT_THEME.colors->background, fake_hal_pixel(2, HAL_DISPLAY_HEIGHT - 1));
}

static void the_theme_file_record_is_one_of_the_player_files(void)
{
    start_on_a_fresh_card(HAL_RESERVE_CREATED);
    CHECK_EQUAL(4096, fake_hal_reserved_size(THEME_STORE_PATH));
}

static void the_app_starts_through_its_loaded_start_up_code(void)
{
    start_app_with_library();
    CHECK_EQUAL(2, fake_hal_startup_loads());
    CHECK_EQUAL(2, fake_hal_startup_releases());
    CHECK(title_is("EchoPod"));
    restart_app();
    CHECK_EQUAL(4, fake_hal_startup_loads());
    CHECK_EQUAL(4, fake_hal_startup_releases());
}

static void start_without_start_up_code(void)
{
    fake_hal_reset();
    fake_hal_set_startup(false);
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
}

static void without_its_start_up_code_the_app_says_so_and_turns_off(void)
{
    start_without_start_up_code();
    CHECK(fake_hal_display_on());
    CHECK_EQUAL(1, fake_hal_startup_releases());
    wait_ms(START_REFUSAL_SHOWN_MS - 1);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    wait_ms(1);
    CHECK_EQUAL(1, fake_hal_power_off_count());
    wait_ms(1000);
    CHECK_EQUAL(1, fake_hal_power_off_count());
}

static void a_start_that_finds_its_code_again_runs_normally(void)
{
    start_without_start_up_code();
    fake_hal_set_startup(true);
    restart_app();
    wait_ms(START_REFUSAL_SHOWN_MS + 1000);
    CHECK_EQUAL(0, fake_hal_power_off_count());
    CHECK(title_is("EchoPod"));
}

static void start_wearing_a_scene(void)
{
    Settings settings = settings_defaults();
    static uint8_t bytes[SETTINGS_FILE_SIZE];
    settings_encode(&settings, bytes);
    uint32_t size = 0;
    uint32_t covers_size = 0;
    const uint8_t *library = fixture_bytes(&size);
    const uint8_t *covers = fixture_covers_bytes(&covers_size);
    fake_hal_reset();
    fake_hal_add_file("/.echo/library.db", library, size);
    fake_hal_add_file("/.echo/covers.bin", covers, covers_size);
    fake_hal_add_file(SETTINGS_STORE_PATH, bytes, sizeof bytes);
    theme_fixture_on_card("cassette.echotheme", "Tape.echotheme", &size);
    remember_theme_file("Tape");
    now_ms = START_MS;
    fake_hal_set_milliseconds(now_ms);
    launch();
    play_first_album_track();
    wait_ms(SLIDE_DURATION_MS);
    step();
}

static void a_theme_with_a_scene_draws_now_playing_with_it(void)
{
    start_wearing_a_scene();
    CHECK(title_is("Now Playing"));
    CHECK_EQUAL(COLOR_RGB(240, 228, 200), fake_hal_pixel(30, 40));
    CHECK_EQUAL(COLOR_RGB(72, 68, 72), fake_hal_pixel(2, 0));
    fake_hal_wipe_scene_memory();
    wait_ms(KEY_HOLD_MS);
    CHECK_EQUAL(COLOR_RGB(240, 228, 200), fake_hal_pixel(30, 40));
    fake_hal_set_scene_memory(false);
    wait_ms(1500);
    CHECK(fake_hal_pixel(30, 40) != COLOR_RGB(240, 228, 200));
    CHECK_EQUAL(own_colors()->header_top, fake_hal_pixel(2, 0));
}

static void a_face_chosen_before_becomes_its_theme(void)
{
    Settings settings = settings_defaults();
    settings.options[OPTION_NOW_PLAYING_FACE] = NP_FACE_TURNTABLE;
    start_app_with_settings(&settings);
    CHECK(theme_store_has_scene(THEME_SCENE_NOW_PLAYING));
    CHECK_EQUAL(0, strcmp("Turntable", theme_store_package()->name));
}

static bool area_shows(Rect area, Color color)
{
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            if (fake_hal_pixel(x, y) == color) {
                return true;
            }
        }
    }
    return false;
}

static void a_theme_chosen_while_a_track_plays_shows_its_text_on_now_playing(void)
{
    start_app_with_library();
    play_first_album_track();
    wait_ms(SLIDE_DURATION_MS);
    hold_back();
    choose_theme(THEME_CASSETTE);
    hold_back();
    tap(KEY_MENU);
    wait_ms(SLIDE_DURATION_MS);
    CHECK(title_is("Now Playing"));
    CHECK(area_shows((Rect){33, 33, 253, 20}, COLOR_RGB(40, 32, 32)));
    CHECK(area_shows((Rect){33, 56, 253, 20}, COLOR_RGB(96, 80, 72)));
}

static void a_theme_worn_while_the_screen_is_idle_is_drawn_on_the_next_step(void)
{
    uint32_t size = 0;
    start_app_with_library();
    wait_ms(IDLE_MS);
    theme_fixture_on_card("ember.echotheme", "Ember.echotheme", &size);
    CHECK(theme_store_wear("Ember"));
    step();
    CHECK_EQUAL(COLOR_RGB(0x18, 0x12, 0x10), fake_hal_pixel(2, HAL_DISPLAY_HEIGHT - 1));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_remembered_theme_file_colours_the_screen_from_the_first_frame),
        TEST_CASE(a_theme_file_draws_its_own_selection_box),
        TEST_CASE(a_theme_with_a_scene_draws_now_playing_with_it),
        TEST_CASE(a_theme_file_offers_its_accents_and_the_flat_highlight),
        TEST_CASE(without_its_built_in_themes_the_player_still_starts_dark),
        TEST_CASE(a_theme_file_spaces_the_rows_it_draws),
        TEST_CASE(a_theme_file_brings_its_icons_and_a_missing_one_brings_none),
        TEST_CASE(a_theme_file_paints_its_wallpaper_from_the_first_frame),
        TEST_CASE(a_wiped_wallpaper_is_never_drawn_and_comes_back_on_the_next_step),
        TEST_CASE(a_wallpaper_that_fails_its_check_leaves_the_plain_background),
        TEST_CASE(a_small_wallpaper_serves_the_upright_screen_too),
        TEST_CASE(a_theme_font_draws_the_letters_it_has_and_borrows_the_rest),
        TEST_CASE(a_wiped_theme_font_borrows_every_letter_until_it_is_read_again),
        TEST_CASE(a_theme_font_that_fails_its_checks_is_left_for_the_players_own),
        TEST_CASE(a_wallpaper_lies_after_the_fonts_in_the_shared_memory),
        TEST_CASE(a_theme_layout_moves_the_progress_bar_and_hides_the_title),
        TEST_CASE(lyrics_hide_only_the_lines_they_overlap),
        TEST_CASE(a_remembered_theme_file_that_is_gone_leaves_the_built_in_theme),
        TEST_CASE(the_theme_file_record_is_one_of_the_player_files),
        TEST_CASE(the_app_starts_through_its_loaded_start_up_code),
        TEST_CASE(without_its_start_up_code_the_app_says_so_and_turns_off),
        TEST_CASE(a_start_that_finds_its_code_again_runs_normally),
        TEST_CASE(a_notice_is_drawn_at_once_over_the_current_screen),
        TEST_CASE(a_notice_turns_the_display_on),
        TEST_CASE(waking_keeps_the_screen_on_for_a_full_timeout),
        TEST_CASE(a_step_writes_one_full_frame_and_presents_it),
        TEST_CASE(audio_gets_a_turn_after_every_strip),
        TEST_CASE(bluetooth_gets_a_turn_after_every_strip),
        TEST_CASE(an_unchanged_frame_sends_no_pixels),
        TEST_CASE(moving_the_selection_sends_only_part_of_the_screen),
        TEST_CASE(restarting_the_app_sends_a_whole_frame_again),
        TEST_CASE(the_home_menu_is_the_root),
        TEST_CASE(selecting_music_opens_the_music_menu),
        TEST_CASE(back_returns_to_the_previous_screen),
        TEST_CASE(a_long_back_returns_home_from_deep_screens),
        TEST_CASE(the_frame_overlay_is_off_until_enabled_in_diagnostics),
        TEST_CASE(the_frame_overlay_splits_the_frame_time),
        TEST_CASE(the_frame_overlay_splits_the_drawing),
        TEST_CASE(the_frame_overlay_shows_the_audio_numbers),
        TEST_CASE(the_frame_overlay_shows_average_and_longest_block_times),
        TEST_CASE(the_frame_overlay_shows_zero_before_any_block),
        TEST_CASE(diagnostics_shows_the_firmware_version_from_the_hal),
        TEST_CASE(albums_open_from_the_library),
        TEST_CASE(album_rows_show_a_chevron_and_track_rows_do_not),
        TEST_CASE(an_artist_leads_to_their_albums),
        TEST_CASE(back_returns_to_the_previous_list),
        TEST_CASE(folders_can_be_browsed_down_to_an_album),
        TEST_CASE(a_folder_listing_starts_with_shuffle_all),
        TEST_CASE(without_a_library_the_lists_explain_what_is_missing),
        TEST_CASE(without_a_card_the_lists_ask_for_one),
        TEST_CASE(without_a_card_a_setting_change_asks_for_one),
        TEST_CASE(selecting_a_track_plays_it_and_shows_now_playing),
        TEST_CASE(play_on_the_playing_track_opens_now_playing_without_restarting),
        TEST_CASE(play_on_another_track_starts_it),
        TEST_CASE(menu_opens_now_playing_from_anywhere_while_playing),
        TEST_CASE(idling_in_the_menus_stays_put_while_playing),
        TEST_CASE(the_key_test_stays_open_after_waking),
        TEST_CASE(waking_the_screen_shows_now_playing_while_playing),
        TEST_CASE(waking_while_paused_keeps_the_screen),
        TEST_CASE(the_cpu_clock_cycles_through_24_96_and_200_mhz),
        TEST_CASE(ignored_power_taps_leave_the_screen_on_but_a_hold_still_switches_off),
        TEST_CASE(the_accelerator_test_runs_once_per_press),
        TEST_CASE(a_clock_that_does_not_lock_stays_where_it_was),
        TEST_CASE(menu_does_nothing_while_nothing_plays),
        TEST_CASE(now_playing_shows_the_album_cover),
        TEST_CASE(now_playing_without_a_cover_keeps_the_text_layout),
        TEST_CASE(now_playing_keys_control_the_player),
        TEST_CASE(lists_still_move_as_soon_as_a_volume_key_goes_down),
        TEST_CASE(the_home_menu_shows_now_playing_last_once_a_track_is_loaded),
        TEST_CASE(the_home_menu_hides_now_playing_with_nothing_loaded),
        TEST_CASE(home_art_shows_a_library_cover_when_idle),
        TEST_CASE(home_art_moves_on_and_skips_albums_without_a_cover),
        TEST_CASE(home_art_keeps_the_playing_album),
        TEST_CASE(settings_choose_shuffle_and_repeat),
        TEST_CASE(brightness_is_applied_and_saved),
        TEST_CASE(the_equalizer_opens_from_settings_and_is_applied),
        TEST_CASE(gain_is_applied),
        TEST_CASE(saved_settings_are_restored_at_start),
        TEST_CASE(the_orientation_setting_is_saved),
        TEST_CASE(a_swapping_portrait_turns_the_rocker_around_in_lists),
        TEST_CASE(the_other_portrait_and_landscape_keep_the_rocker),
        TEST_CASE(the_rocker_stays_turned_around_after_a_restart),
        TEST_CASE(choosing_portrait_turns_the_screen),
        TEST_CASE(the_flipped_portrait_turns_the_panel_the_other_way),
        TEST_CASE(the_screen_starts_in_the_saved_orientation),
        TEST_CASE(the_chosen_language_is_loaded_when_the_app_starts_again),
        TEST_CASE(english_is_requested_before_the_saved_language_is_known),
        TEST_CASE(choosing_landscape_again_turns_the_screen_back),
        TEST_CASE(a_new_screen_slides_in_from_the_right),
        TEST_CASE(going_back_slides_the_screen_out_to_the_right),
        TEST_CASE(waking_draws_a_frame_before_the_backlight_comes_on),
        TEST_CASE(the_clock_never_changes_with_the_screen_while_audio_is_up),
        TEST_CASE(with_the_screen_off_the_cpu_drops_to_96_mhz_once_audio_is_down),
        TEST_CASE(the_audio_may_slow_the_clock_only_while_the_screen_is_off),
        TEST_CASE(the_player_turns_itself_off_after_five_idle_minutes_on_battery),
        TEST_CASE(playing_or_usb_power_keeps_the_player_on),
        TEST_CASE(the_screen_turns_off_after_the_timeout),
        TEST_CASE(after_a_timeout_volume_changes_without_waking),
        TEST_CASE(the_timeout_setting_is_used),
        TEST_CASE(with_the_screen_off_media_keys_keep_working),
        TEST_CASE(holding_power_saves_and_turns_the_player_off),
        TEST_CASE(a_one_second_power_hold_only_turns_the_screen_off),
        TEST_CASE(a_slightly_long_press_wakes_the_screen_without_switching_off),
        TEST_CASE(a_volume_hold_under_a_second_changes_the_volume),
        TEST_CASE(keys_are_ignored_while_saying_goodbye),
        TEST_CASE(the_splash_ignores_keys_until_it_ends),
        TEST_CASE(the_splash_draws_over_the_home_screen),
        TEST_CASE(the_sleep_timer_turns_the_player_off),
        TEST_CASE(a_refused_track_says_why_it_was_skipped),
        TEST_CASE(music_folders_leaves_an_unticked_folder_out_of_the_rescan),
        TEST_CASE(toggling_music_folders_again_and_again_keeps_rescanning),
        TEST_CASE(a_library_file_that_cannot_be_opened_is_not_called_a_full_card),
        TEST_CASE(a_missing_library_file_on_a_full_card_says_there_is_no_room),
        TEST_CASE(rescanning_without_a_card_says_so),
        TEST_CASE(a_rescan_of_an_empty_card_writes_an_empty_library),
        TEST_CASE(a_rescan_keeps_the_stall_watch_fed),
        TEST_CASE(a_rescan_rebuilds_the_covers_file),
        TEST_CASE(a_rescan_after_an_installed_update_asks_for_a_restart),
        TEST_CASE(a_rescan_without_scratch_memory_says_so),
        TEST_CASE(a_rescan_borrows_the_idle_audio_buffer_for_its_listing),
        TEST_CASE(each_way_a_scan_runs_out_has_its_own_message),
        TEST_CASE(the_music_check_after_an_installed_update_skips_the_walk),
        TEST_CASE(a_fresh_card_gets_the_player_files_and_a_first_scan),
        TEST_CASE(a_card_that_has_the_files_is_not_rescanned),
        TEST_CASE(unchanged_music_is_not_rescanned_after_usb),
        TEST_CASE(a_different_stored_fingerprint_is_rescanned_after_usb),
        TEST_CASE(a_new_firmware_checks_the_music_once_without_rescanning),
        TEST_CASE(a_new_firmware_shows_the_splash_then_checks_the_music_on_a_lit_screen),
        TEST_CASE(the_music_check_after_usb_says_so_before_walking_the_card),
        TEST_CASE(a_new_firmware_rescans_music_that_changed),
        TEST_CASE(a_new_firmware_rebuilds_a_library_it_cannot_read),
        TEST_CASE(a_card_that_cannot_be_walked_is_rescanned_after_usb),
        TEST_CASE(a_full_card_says_it_is_full),
        TEST_CASE(an_empty_battery_saves_and_turns_the_player_off),
        TEST_CASE(an_empty_battery_on_usb_power_keeps_playing),
        TEST_CASE(switching_off_on_usb_power_shows_the_charge_screen),
        TEST_CASE(the_charge_screen_goes_dark_and_a_key_lights_it),
        TEST_CASE(holding_power_on_the_charge_screen_turns_the_player_on),
        TEST_CASE(unplugging_on_the_charge_screen_turns_the_player_off),
        TEST_CASE(a_cable_start_opens_the_charge_screen),
        TEST_CASE(holding_play_on_an_album_adds_it_to_favorites),
        TEST_CASE(menu_on_now_playing_opens_up_next),
        TEST_CASE(choosing_a_song_in_up_next_plays_it),
        TEST_CASE(holding_play_on_a_song_offers_up_next),
        TEST_CASE(play_next_from_a_list_queues_the_song),
        TEST_CASE(add_to_up_next_from_a_list_queues_the_song),
        TEST_CASE(play_next_with_nothing_playing_starts_the_song),
        TEST_CASE(holding_play_in_favorites_removes_the_album),
        TEST_CASE(favorites_survive_a_restart),
        TEST_CASE(a_toast_disappears_after_a_while),
        TEST_CASE(playlists_open_from_the_music_menu),
        TEST_CASE(holding_play_on_a_folder_adds_it_to_playlists),
        TEST_CASE(holding_play_on_a_folder_in_playlists_removes_it),
        TEST_CASE(folders_in_playlists_survive_a_restart),
        TEST_CASE(the_start_screen_setting_opens_albums),
        TEST_CASE(the_start_screen_setting_opens_now_playing),
        TEST_CASE(the_header_shows_the_play_state_and_battery),
        TEST_CASE(cover_flow_opens_from_the_music_menu),
        TEST_CASE(cover_flow_needs_a_library),
        TEST_CASE(cover_flow_runs_by_album_artist_and_opens_the_centre_album),
        TEST_CASE(cover_flow_shows_the_centre_cover),
        TEST_CASE(cover_flow_starts_at_the_playing_album),
        TEST_CASE(holding_play_in_cover_flow_toggles_a_favorite),
        TEST_CASE(cover_flow_starts_with_a_random_album),
        TEST_CASE(folders_open_as_cover_flow_of_their_subfolders),
        TEST_CASE(folders_stay_lists_by_default),
        TEST_CASE(playlists_open_as_cover_flow_of_their_albums),
        TEST_CASE(holding_play_in_folder_cover_flow_adds_the_folder_to_playlists),
        TEST_CASE(a_playlist_flow_starts_at_the_playing_album),
        TEST_CASE(a_playlist_flow_joins_neighbouring_tracks_of_one_album),
        TEST_CASE(stopping_the_app_saves_the_session),
        TEST_CASE(each_step_records_its_duration),
        TEST_CASE(a_calm_frame_is_not_drawn_again_for_a_while),
        TEST_CASE(a_key_draws_the_next_frame_at_once),
        TEST_CASE(play_opens_a_menu_row_while_the_key_is_still_down),
        TEST_CASE(played_songs_go_to_the_listen_history_with_a_mark_for_usb),
        TEST_CASE(a_listen_history_turned_off_records_nothing),
        TEST_CASE(connecting_writes_the_scrobbler_log_while_the_history_is_on),
        TEST_CASE(the_clock_is_under_display_and_date_time_under_system),
        TEST_CASE(a_clock_dated_before_the_firmware_shows_no_time),
        TEST_CASE(the_status_bar_shows_shuffle_and_repeat_only_when_the_setting_is_on),
        TEST_CASE(repeat_takes_the_shuffle_slot_while_shuffle_is_off),
        TEST_CASE(the_landscape_clock_and_battery_show_at_every_minute),
        TEST_CASE(the_listen_history_has_no_time_while_the_clock_predates_the_firmware),
        TEST_CASE(a_new_firmware_asks_once_for_the_clock_after_the_start_up_screen),
        TEST_CASE(set_now_opens_the_date_and_time_at_the_build_date),
        TEST_CASE(a_new_firmware_does_not_ask_when_the_clock_is_set),
        TEST_CASE(back_leaves_a_setting_then_its_group_then_settings),
        TEST_CASE(the_replay_gain_setting_reaches_the_audio_driver),
        TEST_CASE(settings_and_its_groups_keep_their_selected_rows),
        TEST_CASE(holding_menu_opens_settings_once),
        TEST_CASE(the_light_theme_lightens_the_screens_and_keeps_the_accent),
        TEST_CASE(the_dark_and_light_themes_keep_every_colour),
        TEST_CASE(every_theme_redraws_the_screen_in_its_own_background),
        TEST_CASE(choosing_a_theme_redraws_the_screen_in_the_new_background),
        TEST_CASE(every_theme_change_redraws_with_a_large_status_bar),
        TEST_CASE(every_new_palette_meets_the_contrast_floor_of_each_role),
        TEST_CASE(every_new_palette_gradient_steps_its_channels_together),
        TEST_CASE(an_accent_tints_dark_and_light_and_leaves_signature_themes_alone),
        TEST_CASE(the_flat_highlight_changes_only_gradient_themes),
        TEST_CASE(choosing_a_theme_leaves_the_stored_accent_and_highlight_untouched),
        TEST_CASE(cover_flow_keeps_a_dark_themes_text_and_falls_back_to_dark_for_light_themes),
        TEST_CASE(cover_flow_falls_back_to_dark_for_a_theme_file_with_dark_text),
        TEST_CASE(cover_flow_falls_back_to_dark_when_only_the_secondary_text_is_too_dim),
        TEST_CASE(cover_flow_keeps_a_theme_files_colours_when_its_text_reads_on_black),
        TEST_CASE(cover_flow_follows_a_theme_files_dark_choice_even_with_light_text),
        TEST_CASE(an_unknown_theme_falls_back_to_dark),
        TEST_CASE(a_large_status_bar_grows_the_portrait_status_band),
        TEST_CASE(power_on_hold_is_asked_for_at_the_next_start),
        TEST_CASE(synced_lyrics_beside_a_track_follow_its_position),
        TEST_CASE(lyrics_in_capitals_are_found_and_the_setting_hides_them),
        TEST_CASE(a_track_without_lyrics_shows_none),
        TEST_CASE(the_playing_row_of_up_next_opens_and_closes_the_lyrics_page),
        TEST_CASE(without_lyrics_the_playing_row_only_closes_up_next),
        TEST_CASE(the_standard_now_playing_keeps_its_pixels),
        TEST_CASE(the_cassette_and_turntable_frames_keep_their_pixels_in_every_state),
        TEST_CASE(a_playing_face_changes_pixels_a_tick_later_and_a_paused_one_does_not),
        TEST_CASE(untimed_lyrics_do_not_replace_the_artist_on_a_face),
        TEST_CASE(the_standard_face_is_drawn_when_the_face_code_is_missing_or_unknown),
        TEST_CASE(the_header_and_status_bar_take_the_face_colours_until_home),
        TEST_CASE(leaving_a_face_flips_the_header_and_status_bar_at_the_midpoint),
        TEST_CASE(entering_a_face_flips_the_header_and_status_bar_at_the_midpoint),
        TEST_CASE(each_face_chrome_background_matches_the_backdrop_that_face_draws),
        TEST_CASE(a_face_theme_chosen_in_settings_applies_without_a_restart),
        TEST_CASE(a_face_chosen_before_becomes_its_theme),
        TEST_CASE(a_theme_worn_while_the_screen_is_idle_is_drawn_on_the_next_step),
        TEST_CASE(a_theme_chosen_while_a_track_plays_shows_its_text_on_now_playing),
        TEST_CASE(a_paused_face_frame_followed_by_an_idle_frame_sends_nothing),
        TEST_CASE(every_face_chrome_meets_the_floors_of_the_roles_it_draws),
        TEST_CASE(the_header_shows_the_time_only_while_the_clock_setting_is_on),
        TEST_CASE(a_clock_record_written_over_usb_sets_the_clock),
        TEST_CASE(dac_keys_follow_the_swap_setting),
        TEST_CASE(dac_keys_turn_around_in_a_swapping_portrait),
        TEST_CASE(volume_only_swaps_the_volume_and_keeps_the_lists),
        TEST_CASE(dac_power_tap_toggles_the_screen_and_a_hold_does_nothing),
        TEST_CASE(lists_only_swaps_the_lists_and_keeps_the_volume),
        TEST_CASE(volume_only_in_a_swapping_portrait_raises_the_volume_from_the_top),
        TEST_CASE(dac_keys_skip_on_a_held_rocker_and_play_pause_on_play),
        TEST_CASE(dac_keys_keep_changing_the_volume_when_held_right_after_a_tap),
        TEST_CASE(dac_keys_leave_on_a_long_back_press_and_then_serve_the_screens_again),
        TEST_CASE(a_usb_choice_is_picked_with_play),
        TEST_CASE(a_dismissed_usb_choice_keeps_the_saved_one),
        TEST_CASE(the_usb_choice_lights_the_screen_and_keeps_the_audio_served),
        TEST_CASE(the_last_setting_asks_whether_to_prompt_on_usb),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
