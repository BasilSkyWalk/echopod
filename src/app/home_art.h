#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/cover_cache.h"
#include "engine/library_store.h"
#include "engine/player.h"
#include "gfx/canvas.h"
#include "ui/theme.h"

enum {
    HOME_ART_WIDTH = 144,
    HOME_ART_MIN_HEIGHT = 128,
    HOME_ART_CYCLE_MS = 5000,
    HOME_ART_ALBUMS_PER_UPDATE = 4
};

typedef struct HomeArt {
    CoverCache *covers;
    const LibraryStore *store;
    Player *player;
    const Theme *theme;
    const char *notice;
    bool cycling;
    bool searching;
    bool chosen;
    bool has_album;
    uint16_t album;
    uint16_t probe;
    uint32_t probes_left;
    uint32_t next_change_ms;
} HomeArt;

void home_art_init(HomeArt *art, CoverCache *covers, const LibraryStore *store, Player *player,
                   const Theme *theme);
void home_art_update(void *context, uint32_t now_ms);
void home_art_draw(void *context, Canvas *canvas, Rect area);
