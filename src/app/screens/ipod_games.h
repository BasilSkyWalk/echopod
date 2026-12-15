#pragma once

#include "ui/screen.h"
#include "ui/theme.h"

typedef enum IpodGameKind {
    IPOD_GAME_BRICK,
    IPOD_GAME_MUSIC_QUIZ,
    IPOD_GAME_PARACHUTE,
    IPOD_GAME_SOLITAIRE,
    IPOD_GAME_COUNT
} IpodGameKind;

typedef struct IpodGameScreen {
    Screen screen;
    const Theme *theme;
    IpodGameKind kind;
    int player_x;
    int ball_x;
    int ball_y;
    int ball_dx;
    int ball_dy;
    int score;
    int lives;
    int selected;
    int round;
    uint32_t last_tick;
    bool active;
    bool answered;
} IpodGameScreen;

Screen *ipod_game_screen_init(IpodGameScreen *game, IpodGameKind kind, const Theme *theme);
