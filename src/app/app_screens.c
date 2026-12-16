#include "app_screens.h"
#include "core/resident.h"

#include <stdbool.h>
#include <stddef.h>

#include "core/i18n.h"
#include "diagnostics_values.h"
#include "hal/clock.h"
#include "hal/power.h"
#include "hal/storage.h"
#include "hal/system.h"
#include "theme_store.h"

typedef enum MusicSource {
    MUSIC_COVER_FLOW,
    MUSIC_LIBRARY,
    MUSIC_FAVORITES
} MusicSource;

typedef struct MusicEntry {
    StringId label;
    MusicSource source;
    BrowseKind kind;
} MusicEntry;

enum {
    START_HOME_ONLY = -1
};

static const int8_t START_ENTRIES[START_SCREEN_COUNT] = {
    [START_MAIN_MENU] = START_HOME_ONLY,
    [START_NOW_PLAYING] = START_HOME_ONLY,
    [START_ALBUMS] = 3,
    [START_ARTISTS] = 1,
    [START_FAVORITES] = 8,
    [START_PLAYLISTS] = 7,
    [START_COVER_FLOW] = 0,
    [START_ALBUM_ARTISTS] = 2,
    [START_GENRES] = 4,
    [START_FOLDERS] = 5,
    [START_ALL_SONGS] = 6,
};

static const MusicEntry MUSIC_ENTRIES[MUSIC_ITEM_COUNT] = {
    {STR_MENU_COVER_FLOW, MUSIC_COVER_FLOW, BROWSE_ALBUMS},
    {STR_MENU_ARTISTS, MUSIC_LIBRARY, BROWSE_ARTISTS},
    {STR_MENU_ALBUM_ARTISTS, MUSIC_LIBRARY, BROWSE_ALBUM_ARTISTS},
    {STR_MENU_ALBUMS, MUSIC_LIBRARY, BROWSE_ALBUMS},
    {STR_MENU_GENRES, MUSIC_LIBRARY, BROWSE_GENRES},
    {STR_MENU_FOLDERS, MUSIC_LIBRARY, BROWSE_FOLDER},
    {STR_MENU_ALL_SONGS, MUSIC_LIBRARY, BROWSE_ALL_SONGS},
    {STR_MENU_PLAYLISTS, MUSIC_LIBRARY, BROWSE_PLAYLISTS},
    {STR_MENU_FAVORITES, MUSIC_FAVORITES, BROWSE_ALBUMS},
};

static bool home_item_shown(const void *context)
{
    const HomeMenuVisibility *item = context;
    uint8_t hidden = item->settings->settings.options[OPTION_HOME_MENU];
    return item->available && (hidden & (1u << item->index)) == 0 &&
           (!item->requires_track || player_status(item->player).has_track);
}

static bool music_item_shown(const void *context)
{
    const MusicMenuVisibility *item = context;
    const uint8_t *options = item->settings->settings.options;
    uint16_t hidden = (uint16_t)(options[OPTION_MUSIC_MENU] |
                                 ((uint16_t)options[OPTION_MUSIC_MENU_EXTRA] << 8));
    return (hidden & (1u << item->index)) == 0;
}

static ScreenAction shuffle_all(void *context)
{
    AppScreens *screens = context;
    const BrowsePoolConfig *config = &screens->browse.config;
    BrowseQuery source = browse_root_query(BROWSE_ALL_SONGS);
    uint32_t count = browse_count(config->library, source);
    if (count == 0) {
        return screen_action_none();
    }
    uint32_t seed = hal_clock_microseconds();
    PlayerListStart start = {.source = source,
                             .position = seed % count,
                             .seed = seed,
                             .in_order = false,
                             .shuffled = true};
    if (!player_play_from(config->player, start)) {
        return screen_action_none();
    }
    return screen_action_push(config->now_playing);
}

MenuItem app_screens_open_item(const char *label, Screen *target)
{
    return (MenuItem){.label = label,
                      .select = menu_open_screen,
                      .context = target,
                      .value = NULL,
                      .opens = true};
}

Screen *app_screens_build_menu(MenuScreen *menu, const char *title, const MenuItem *items,
                               int count, const Theme *theme)
{
    return menu_screen_init(
        menu, (MenuConfig){.title = title, .items = items, .item_count = count, .theme = theme});
}

static Screen *browse_screen_for(BrowseEntry *entry)
{
    if (!entry->store->available) {
        return entry->unavailable;
    }
    if (entry->flow != NULL && entry->query.kind != BROWSE_FOLDER) {
        return cover_flow_screen_open_all(entry->flow);
    }
    const uint8_t *options = entry->pool->config.options;
    if (entry->flow != NULL && options != NULL && options[OPTION_FOLDER_VIEW] != 0) {
        Screen *folders = cover_flow_screen_open_group(entry->flow, LIBRARY_FOLDERS, 0, 0);
        if (folders != NULL) {
            return folders;
        }
    }
    if (entry->favorites) {
        return browse_pool_open_favorites(entry->pool, 0);
    }
    if (entry->shelf != SPOKEN_NONE) {
        return browse_pool_open_shelf(entry->pool, 0, entry->shelf);
    }
    return browse_pool_open(entry->pool, 0, entry->query);
}

static ScreenAction open_browse(void *context)
{
    return screen_action_push(browse_screen_for(context));
}

static MenuItem music_item(AppScreens *screens, const LibraryStore *store, int index)
{
    const MusicEntry *entry = &MUSIC_ENTRIES[index];
    screens->browse_entries[index] = (BrowseEntry){
        .pool = &screens->browse,
        .store = store,
        .unavailable = &screens->no_library.screen,
        .query = browse_root_query(entry->kind),
        .favorites = entry->source == MUSIC_FAVORITES,
        .flow = entry->source == MUSIC_COVER_FLOW || entry->kind == BROWSE_FOLDER
                    ? &screens->cover_flow
                    : NULL,
        .shelf = SPOKEN_NONE,
        .present = true,
    };
    return (MenuItem){.label = i18n_text(entry->label),
                      .select = open_browse,
                      .context = &screens->browse_entries[index],
                      .value = NULL,
                      .opens = true};
}

static Screen *open_group_flow(void *context, LibrarySection group, uint16_t subject, int level)
{
    return cover_flow_screen_open_group(context, group, subject, level);
}

static void build_music(AppScreens *screens, AppScreensContext context)
{
    BrowsePoolConfig browse = {
        .library = &context.store->library,
        .theme = context.theme,
        .player = context.player,
        .now_playing = &screens->now_playing.screen,
        .favorites = context.favorites,
        .toast = context.toast,
        .spoken = context.spoken,
        .options = context.settings->settings.options,
        .open_flow = open_group_flow,
        .flow_context = &screens->cover_flow,
    };
    browse_pool_init(&screens->browse, browse);
    CoverFlowConfig cover_flow = {
        .library = &context.store->library,
        .theme = context.stage_theme != NULL ? context.stage_theme : context.theme,
        .covers = context.covers,
        .favorites = context.favorites,
        .toast = context.toast,
        .browse = &screens->browse,
        .player = context.player,
        .options = context.settings->settings.options,
    };
    cover_flow_screen_init(&screens->cover_flow, cover_flow);
    for (int index = 0; index < MUSIC_ITEM_COUNT; index++) {
        screens->music_items[index] = music_item(screens, context.store, index);
        screens->music_visibility[index] =
            (MusicMenuVisibility){context.settings, (uint8_t)index};
        screens->music_items[index].shown = music_item_shown;
        screens->music_items[index].shown_context = &screens->music_visibility[index];
    }
    app_screens_build_menu(&screens->music, i18n_text(STR_RESCAN_MUSIC_TITLE), screens->music_items,
                           MUSIC_ITEM_COUNT, context.theme);
}

static void build_settings(AppScreens *screens, AppScreensContext context)
{
    SettingsContext settings = {
        .store = context.settings,
        .player = context.player,
        .power = context.power,
        .toast = context.toast,
        .rescan_requested = context.rescan_requested,
        .bluetooth = &screens->bluetooth,
        .equalizer = &screens->equalizer,
        .date_time = &screens->date_time,
        .folders = &screens->folders,
        .sleep_option = 0,
    };
    DateTimeConfig date_time = {.clock = context.clock,
                                .store = context.settings,
                                .toast = context.toast,
                                .theme = context.theme};
    date_time_screen_init(&screens->date_time, date_time);
    FoldersConfig folders = {.toast = context.toast,
                             .rescan_requested = context.rescan_requested,
                             .theme = context.theme};
    folders_screen_init(&screens->folders, folders);
    settings_screens_init(&screens->settings, settings, context.theme);
}

static bool shelf_present(const void *context)
{
    const BrowseEntry *entry = context;
    return entry->present;
}

static MenuItem shelf_item(AppScreens *screens, AppScreensContext context, SpokenKind shelf)
{
    uint16_t folder = 0;
    BrowseEntry *entry = &screens->shelf_entries[shelf == SPOKEN_PODCAST ? 1 : 0];
    *entry = (BrowseEntry){
        .pool = &screens->browse,
        .store = context.store,
        .unavailable = &screens->no_library.screen,
        .shelf = shelf,
        .present = context.store->available &&
                   spoken_shelf_folder(&context.store->library, shelf, &folder),
    };
    return (MenuItem){
        .label = i18n_text(shelf == SPOKEN_PODCAST ? STR_MENU_PODCASTS : STR_MENU_AUDIOBOOKS),
        .select = open_browse,
        .context = entry,
        .opens = true,
        .shown = shelf_present,
        .shown_context = entry};
}

_Static_assert(THEME_ICON_COUNT - THEME_ICON_HOME_MUSIC == 6,
               "Home scene icons match the music shortcuts");

static int home_scene_slot(void *context, int position)
{
    int index = menu_screen_scene_slot(context, position);
    if (index <= 1) return 0;
    int slot = index - 1;
    int slots = THEME_ICON_COUNT - THEME_ICON_HOME_MUSIC;
    return slot < slots ? slot : slots - 1;
}

static bool home_scene_update(void *context, uint32_t now_ms)
{
    AppScreens *screens = context;
    if (!theme_store_has_scene(THEME_SCENE_HOME)) {
        return false;
    }
    now_playing_follow(&screens->now_playing, now_ms);
    home_art_update(&screens->home_art, now_ms);
    return true;
}

static bool home_scene_draw(void *context, Canvas *canvas, MenuScreen *menu)
{
    const AppScreens *screens = context;
    const HomeArt *art = &screens->home_art;
    SceneMenu items = {&menu->model, menu->list.selected, menu_screen_scene_list,
                       home_scene_slot, menu};
    NowPlayingHome stage = {.title = menu->config.title, .menu = &items};
    if (!art->has_album ||
        cover_cache_full(art->covers, art->album, &stage.cover) != COVER_LOADED) {
        stage.cover = (Image){0};
    }
    return now_playing_draw_home(&screens->now_playing, &stage, canvas);
}

static void build_home(AppScreens *screens, AppScreensContext context)
{
    const Theme *theme = context.theme;
    screens->home_items[0] = (MenuItem){.label = i18n_text(STR_MENU_SHUFFLE_ALL),
                                        .select = shuffle_all,
                                        .context = screens,
                                        .opens = true};
    screens->home_items[1] =
        app_screens_open_item(i18n_text(STR_RESCAN_MUSIC_TITLE), &screens->music.screen);
    screens->home_items[2] = shelf_item(screens, context, SPOKEN_AUDIOBOOK);
    screens->home_items[3] = shelf_item(screens, context, SPOKEN_PODCAST);
    screens->home_items[4] =
        app_screens_open_item(i18n_text(STR_MENU_SETTINGS), &screens->settings.menu.screen);
    screens->home_items[5] =
        app_screens_open_item(i18n_text(STR_DIAG_TITLE), &screens->diagnostics.screen);
    screens->home_items[6] =
        app_screens_open_item(i18n_text(STR_MENU_NOW_PLAYING), &screens->now_playing.screen);
    screens->home_items[7] = app_screens_open_item("Games", &screens->games.screen);
    for (int index = 0; index < HOME_ITEM_COUNT; index++) {
        int shelf_index = index == 2 ? 0 : index == 3 ? 1 : -1;
        screens->home_visibility[index] = (HomeMenuVisibility){
            .settings = context.settings,
            .player = context.player,
            .index = (uint8_t)index,
            .available = index != 0 ||
                         browse_count(&context.store->library,
                                      browse_root_query(BROWSE_ALL_SONGS)) > 0,
            .requires_track = index == 6};
        if (shelf_index >= 0) {
            BrowseEntry *entry = &screens->shelf_entries[shelf_index];
            screens->home_visibility[index].available = entry->present;
        }
        screens->home_items[index].shown = home_item_shown;
        screens->home_items[index].shown_context = &screens->home_visibility[index];
    }
    home_art_init(&screens->home_art, context.covers, context.store, context.player, theme);
    screens->home_art.notice = hal_storage_card_ready() ? NULL : i18n_text(STR_MENU_NO_CARD);
    screens->home_scene = (MenuScene){home_scene_update, home_scene_draw, screens, false};
    MenuConfig home = {.title = "EchoPod",
                       .items = screens->home_items,
                       .item_count = HOME_ITEM_COUNT,
                       .theme = theme,
                       .panel = {.width = HOME_ART_WIDTH,
                                 .min_height = HOME_ART_MIN_HEIGHT,
                                 .update = home_art_update,
                                 .draw = home_art_draw,
                                 .context = &screens->home_art},
                       .scene = &screens->home_scene};
    menu_screen_init(&screens->home, home);
}

static void build_games(AppScreens *screens, const Theme *theme)
{
    static const char *const labels[IPOD_GAME_COUNT] = {"Brick", "Music Quiz", "Parachute", "Solitaire"};
    for (int i = 0; i < IPOD_GAME_COUNT; i++) {
        Screen *target = ipod_game_screen_init(&screens->ipod_games[i], (IpodGameKind)i, theme);
        screens->game_items[i] = app_screens_open_item(labels[i], target);
    }
    app_screens_build_menu(&screens->games, "Games", screens->game_items, IPOD_GAME_COUNT, theme);
}

ECHO_STARTUP_CODE Screen *app_screens_init(AppScreens *screens, AppScreensContext context)
{
    const Theme *theme = context.theme;
    bool card = hal_storage_card_ready();
    MessageConfig no_library = {
        .title = i18n_text(card ? STR_MENU_NO_LIBRARY : STR_MENU_NO_CARD),
        .message = i18n_text(card ? STR_MENU_NO_LIBRARY_HINT : STR_MENU_NO_CARD_HINT),
        .theme = theme};
    UpNextConfig up_next = {.library = &context.store->library,
                            .theme = theme,
                            .player = context.player,
                            .now_playing = &screens->now_playing};
    NowPlayingConfig now_playing = {.player = context.player,
                                    .library = &context.store->library,
                                    .theme = theme,
                                    .covers = context.covers,
                                    .up_next = up_next_screen_init(&screens->up_next, up_next),
                                    .options = context.settings->settings.options};
    EqualizerConfig equalizer = {
        .store = context.equalizer, .toast = context.toast, .theme = theme};
    now_playing.equalizer = equalizer_screen_init(&screens->equalizer, equalizer);
    message_screen_init(&screens->no_library, no_library);
    bluetooth_screen_init(&screens->bluetooth, context.bluetooth, theme);
    now_playing_screen_init(&screens->now_playing, now_playing);
    build_music(screens, context);
    build_games(screens, theme);
    build_settings(screens, context);
    diagnostics_menu_build(screens, context.options, theme);
    build_home(screens, context);
    return &screens->home.screen;
}

static int music_path(AppScreens *screens, int entry, Screen **path)
{
    BrowseEntry *browse = &screens->browse_entries[entry];
    if (!browse->store->available) {
        return 0;
    }
    int position = 0;
    for (int index = 0; index < entry; index++) {
        const MenuItem *item = &screens->music_items[index];
        position += item->shown == NULL || item->shown(item->shown_context);
    }
    list_view_select(&screens->music.list, position, 0);
    path[0] = &screens->music.screen;
    path[1] = browse_screen_for(browse);
    return path[1] != NULL ? START_PATH_CAPACITY : 1;
}

int app_screens_start_path(AppScreens *screens, StartScreen start, Screen **path)
{
    if (start == START_NOW_PLAYING) {
        int position = 0;
        for (int index = 0; index < 6; index++) {
            const MenuItem *item = &screens->home_items[index];
            position += item->shown == NULL || item->shown(item->shown_context);
        }
        list_view_select(&screens->home.list, position, 0);
        path[0] = &screens->now_playing.screen;
        return 1;
    }
    if ((int)start >= (int)START_SCREEN_COUNT || START_ENTRIES[start] == START_HOME_ONLY) {
        return 0;
    }
    return music_path(screens, START_ENTRIES[start], path);
}
