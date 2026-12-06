#include "engine/favorites_store.h"
#include "core/resident.h"

#include "core/i18n.h"
#include "hal/storage.h"

const char FAVORITES_STORE_PATH[] = "/.echo/favorites.bin";

static bool read_favorites(uint8_t *bytes, uint32_t *length)
{
    HalFile file;
    if (!hal_file_open(&file, FAVORITES_STORE_PATH)) {
        return false;
    }
    *length = file.size < FAVORITES_FILE_CAPACITY ? file.size : FAVORITES_FILE_CAPACITY;
    bool read = hal_file_read(file, 0, bytes, *length);
    hal_file_close(&file);
    return read;
}

ECHO_STARTUP_CODE void favorites_store_load(FavoritesStore *store, const Library *library)
{
    uint8_t bytes[FAVORITES_FILE_CAPACITY];
    uint32_t length = 0;
    store->library = library;
    store->revision++;
    if (!read_favorites(bytes, &length) || !favorites_decode(bytes, length, &store->favorites)) {
        favorites_clear(&store->favorites);
    }
}

bool favorites_store_contains_album(const FavoritesStore *store, uint16_t album)
{
    if (store->favorites.count == 0) {
        return false;
    }
    return favorites_contains(&store->favorites, library_album_key(store->library, album));
}

static bool save(const FavoritesStore *store)
{
    uint8_t bytes[FAVORITES_FILE_CAPACITY];
    uint32_t length = favorites_encode(&store->favorites, bytes);
    return hal_file_write(FAVORITES_STORE_PATH, bytes, length);
}

static FavoriteResult toggle_key(FavoritesStore *store, uint32_t key)
{
    bool present = favorites_contains(&store->favorites, key);
    if (!present && store->favorites.count == FAVORITES_CAPACITY) {
        return (FavoriteResult){.change = FAVORITE_FULL, .saved = true};
    }
    favorites_toggle(&store->favorites, key);
    store->revision++;
    FavoriteChange change = present ? FAVORITE_REMOVED : FAVORITE_ADDED;
    return (FavoriteResult){.change = change, .saved = save(store)};
}

FavoriteResult favorites_store_toggle_album(FavoritesStore *store, uint16_t album)
{
    return toggle_key(store, library_album_key(store->library, album));
}

bool favorites_store_contains_folder(const FavoritesStore *store, uint16_t folder)
{
    return store->favorites.count > 0 &&
           favorites_contains(&store->favorites, library_folder_key(store->library, folder));
}

FavoriteResult favorites_store_toggle_folder(FavoritesStore *store, uint16_t folder)
{
    FavoriteResult result = toggle_key(store, library_folder_key(store->library, folder));
    if (result.change != FAVORITE_FULL) {
        result.change = result.change == FAVORITE_ADDED ? FAVORITE_PINNED : FAVORITE_UNPINNED;
    }
    return result;
}

const char *favorites_store_message(FavoriteResult result)
{
    if (!result.saved) {
        return i18n_text(STR_MENU_FAVORITES_SAVE_FAILED);
    }
    switch (result.change) {
    case FAVORITE_ADDED:
        return i18n_text(STR_MENU_FAVORITES_ADDED);
    case FAVORITE_REMOVED:
        return i18n_text(STR_MENU_FAVORITES_REMOVED);
    case FAVORITE_FULL:
        return i18n_text(STR_MENU_FAVORITES_FULL);
    case FAVORITE_PINNED:
        return i18n_text(STR_MENU_PLAYLISTS_ADDED);
    case FAVORITE_UNPINNED:
        return i18n_text(STR_MENU_PLAYLISTS_REMOVED);
    }
    return "";
}
