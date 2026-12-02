#pragma once

#include <stdint.h>

#include "engine/player.h"
#include "library/library.h"
#include "screens/now_playing_screen.h"
#include "ui/list_view.h"
#include "ui/screen.h"
#include "ui/theme.h"

enum {
    UP_NEXT_ROWS = 11,
    UP_NEXT_LABEL_CAPACITY = 128,
    UP_NEXT_DETAIL_CAPACITY = 64,
    UP_NEXT_QUEUE_ROWS = 500
};

typedef struct UpNextConfig {
    const Library *library;
    const Theme *theme;
    Player *player;
    NowPlayingScreen *now_playing;
} UpNextConfig;

typedef struct UpNextScreen {
    Screen screen;
    UpNextConfig config;
    ListModel model;
    ListView list;
    int count;
    int added;
    bool chapters;
    uint16_t chapter_track;
    int rows_first;
    int rows_count;
    char labels[UP_NEXT_ROWS][UP_NEXT_LABEL_CAPACITY];
    char details[UP_NEXT_ROWS][UP_NEXT_DETAIL_CAPACITY];
    uint32_t now_ms;
} UpNextScreen;

Screen *up_next_screen_init(UpNextScreen *up_next, UpNextConfig config);
