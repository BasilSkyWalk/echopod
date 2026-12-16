#pragma once

#include <stdbool.h>

#include "browse_screen.h"
#include "core/power_policy.h"
#include "diagnostics_values.h"
#include "engine/cover_cache.h"
#include "engine/favorites_store.h"
#include "engine/library_store.h"
#include "engine/player.h"
#include "engine/settings_store.h"
#include "hal/audio.h"
#include "home_art.h"
#include "screens/bluetooth_screen.h"
#include "screens/cover_flow_screen.h"
#include "screens/date_time_screen.h"
#include "screens/equalizer_screen.h"
#include "screens/now_playing_screen.h"
#include "screens/ipod_games.h"
#include "screens/test_pattern_screen.h"
#include "screens/up_next_screen.h"
#include "settings/settings.h"
#include "settings_screens.h"
#include "ui/menu_screen.h"
#include "ui/message_screen.h"
#include "ui/toast.h"

enum {
    HOME_ITEM_COUNT = 8,
    SHELF_COUNT = 2,
    MUSIC_ITEM_COUNT = 9,
    DIAGNOSTICS_ITEM_COUNT = 23,
    START_PATH_CAPACITY = 2
};

typedef struct AppOptions {
    bool show_frame_time;
    bool ignore_power_taps;
} AppOptions;

typedef struct ClockOption {
    bool failed;
} ClockOption;

typedef struct Core1AccelOption {
    bool run;
    HalCore1Accel result;
} Core1AccelOption;

typedef struct BrowseEntry {
    BrowsePool *pool;
    const LibraryStore *store;
    Screen *unavailable;
    BrowseQuery query;
    bool favorites;
    CoverFlowScreen *flow;
    SpokenKind shelf;
    bool present;
} BrowseEntry;

typedef struct HomeMenuVisibility {
    const SettingsStore *settings;
    Player *player;
    uint8_t index;
    bool available;
    bool requires_track;
} HomeMenuVisibility;

typedef struct MusicMenuVisibility {
    const SettingsStore *settings;
    uint8_t index;
} MusicMenuVisibility;

typedef struct AppScreens {
    MenuScreen home;
    MenuScreen music;
    SettingsScreens settings;
    MenuScreen diagnostics;
    MenuScreen games;
    MessageScreen no_library;
    BrowsePool browse;
    NowPlayingScreen now_playing;
    UpNextScreen up_next;
    CoverFlowScreen cover_flow;
    BrowseEntry browse_entries[MUSIC_ITEM_COUNT];
    BrowseEntry shelf_entries[SHELF_COUNT];
    TestPatternScreen test_pattern;
    BluetoothScreen bluetooth;
    EqualizerScreen equalizer;
    DateTimeScreen date_time;
    FoldersScreen folders;
    ClockOption clock;
    Core1AccelOption core1_accel;
    MenuItem home_items[HOME_ITEM_COUNT];
    MenuItem game_items[4];
    IpodGameScreen ipod_games[IPOD_GAME_COUNT];
    HomeMenuVisibility home_visibility[HOME_ITEM_COUNT];
    HomeArt home_art;
    MenuScene home_scene;
    MenuItem music_items[MUSIC_ITEM_COUNT];
    MusicMenuVisibility music_visibility[MUSIC_ITEM_COUNT];
    MenuItem diagnostics_items[DIAGNOSTICS_ITEM_COUNT];
} AppScreens;

typedef struct AppScreensContext {
    AppOptions *options;
    const Theme *theme;
    const Theme *stage_theme;
    const LibraryStore *store;
    Player *player;
    SettingsStore *settings;
    FavoritesStore *favorites;
    PowerPolicy *power;
    Toast *toast;
    CoverCache *covers;
    bool *rescan_requested;
    SpokenStore *spoken;
    BluetoothLink *bluetooth;
    EqualizerStore *equalizer;
    ClockStore *clock;
} AppScreensContext;

Screen *app_screens_init(AppScreens *screens, AppScreensContext context);
MenuItem app_screens_open_item(const char *label, Screen *target);
Screen *app_screens_build_menu(MenuScreen *menu, const char *title, const MenuItem *items,
                               int count, const Theme *theme);
void diagnostics_menu_build(AppScreens *screens, AppOptions *options, const Theme *theme);
int app_screens_start_path(AppScreens *screens, StartScreen start, Screen **path);
