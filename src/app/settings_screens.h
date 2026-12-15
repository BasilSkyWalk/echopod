#pragma once

#include <stdint.h>

#include "core/i18n.h"
#include "core/power_policy.h"
#include "engine/player.h"
#include "engine/settings_store.h"
#include "screens/bluetooth_screen.h"
#include "screens/date_time_screen.h"
#include "screens/equalizer_screen.h"
#include "screens/folders_screen.h"
#include "ui/choice_screen.h"
#include "ui/menu_screen.h"
#include "ui/theme.h"
#include "ui/toast.h"

typedef enum SettingsGroup {
    SETTINGS_SOUND,
    SETTINGS_DISPLAY,
    SETTINGS_LIBRARY,
    SETTINGS_BUTTONS,
    SETTINGS_SYSTEM,
    SETTINGS_GROUP_COUNT
} SettingsGroup;

enum {
    SETTINGS_CHOICE_COUNT = 35,
    ABOUT_ITEM_COUNT = 5,
    SETTINGS_TOP_COUNT = 5 + SETTINGS_GROUP_COUNT,
    SETTINGS_GROUP_ROWS_MAX = 11,
    HOME_MENU_ROWS = 7,
    MUSIC_MENU_ROWS = 9
};

typedef struct SettingsContext {
    SettingsStore *store;
    Player *player;
    PowerPolicy *power;
    Toast *toast;
    bool *rescan_requested;
    BluetoothScreen *bluetooth;
    EqualizerScreen *equalizer;
    DateTimeScreen *date_time;
    FoldersScreen *folders;
    int sleep_option;
} SettingsContext;

typedef struct SettingChoice {
    StringId title;
    const StringId *options;
    const char *const *plain_options;
    int option_count;
    int (*current)(const void *context);
    void (*choose)(void *context, int index);
    const char *(*describe)(int current);
    uint8_t slot;
} SettingChoice;

typedef struct SettingsScreens SettingsScreens;

typedef struct SettingsEntry {
    const SettingChoice *choice;
    SettingsScreens *owner;
} SettingsEntry;

typedef struct SettingsGroupLink {
    SettingsScreens *owner;
    uint8_t group;
} SettingsGroupLink;

typedef struct SettingsHomeMenuEntry {
    SettingsScreens *owner;
    uint8_t index;
    bool music_menu;
} SettingsHomeMenuEntry;

struct SettingsScreens {
    SettingsContext context;
    const Theme *theme;
    MenuScreen menu;
    MenuScreen group;
    MenuScreen about;
    MenuScreen home_menu;
    MenuScreen music_menu;
    ChoiceScreen choice;
    SettingsEntry entries[SETTINGS_CHOICE_COUNT];
    SettingsGroupLink links[SETTINGS_GROUP_COUNT];
    uint8_t selected[SETTINGS_GROUP_COUNT];
    uint8_t shown;
    MenuItem items[SETTINGS_TOP_COUNT];
    MenuItem rows[SETTINGS_GROUP_ROWS_MAX];
    MenuItem about_items[ABOUT_ITEM_COUNT];
    MenuItem home_menu_items[HOME_MENU_ROWS];
    SettingsHomeMenuEntry home_menu_entries[HOME_MENU_ROWS];
    MenuItem music_menu_items[MUSIC_MENU_ROWS];
    SettingsHomeMenuEntry music_menu_entries[MUSIC_MENU_ROWS];
};

Screen *settings_screens_init(SettingsScreens *screens, SettingsContext context,
                              const Theme *theme);
