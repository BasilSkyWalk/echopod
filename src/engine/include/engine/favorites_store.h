#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "library/favorites.h"
#include "library/library.h"

extern const char FAVORITES_STORE_PATH[];

typedef enum FavoriteChange {
    FAVORITE_ADDED,
    FAVORITE_REMOVED,
    FAVORITE_FULL,
    FAVORITE_PINNED,
    FAVORITE_UNPINNED
} FavoriteChange;

typedef struct FavoriteResult {
    FavoriteChange change;
    bool saved;
} FavoriteResult;

typedef struct FavoritesStore {
    Favorites favorites;
    const Library *library;
    uint32_t revision;
} FavoritesStore;

void favorites_store_load(FavoritesStore *store, const Library *library);
bool favorites_store_contains_album(const FavoritesStore *store, uint16_t album);
FavoriteResult favorites_store_toggle_album(FavoritesStore *store, uint16_t album);
bool favorites_store_contains_folder(const FavoritesStore *store, uint16_t folder);
FavoriteResult favorites_store_toggle_folder(FavoritesStore *store, uint16_t folder);
const char *favorites_store_message(FavoriteResult result);
