#include "ipod_games.h"

#include "gfx/canvas.h"
#include "ui/header.h"
#include "ui/label.h"
#include "ui/navigation.h"

enum { FIELD_X = 14, FIELD_Y = 44, FIELD_W = 212, FIELD_H = 112, BRICK_ROWS = 3, BRICK_COLS = 7 };

static const char *const TITLES[IPOD_GAME_COUNT] = {"Brick", "Music Quiz", "Parachute", "Solitaire"};

static void enter(void *context, uint32_t now_ms)
{
    IpodGameScreen *game = context;
    game->score = 0;
    game->lives = 3;
    game->selected = 0;
    game->round = 0;
    game->answered = false;
    game->active = false;
    game->player_x = FIELD_X + FIELD_W / 2;
    game->ball_x = game->player_x;
    game->ball_y = FIELD_Y + FIELD_H - 16;
    game->ball_dx = 2;
    game->ball_dy = -2;
    game->last_tick = now_ms;
}

static void move_selection(IpodGameScreen *game, int delta)
{
    if (game->kind == IPOD_GAME_BRICK) {
        game->player_x += delta * 12;
        if (game->player_x < FIELD_X + 10) game->player_x = FIELD_X + 10;
        if (game->player_x > FIELD_X + FIELD_W - 10) game->player_x = FIELD_X + FIELD_W - 10;
    } else if (game->kind == IPOD_GAME_PARACHUTE) {
        game->player_x += delta * 14;
        if (game->player_x < FIELD_X + 5) game->player_x = FIELD_X + 5;
        if (game->player_x > FIELD_X + FIELD_W - 5) game->player_x = FIELD_X + FIELD_W - 5;
    } else {
        game->selected = (game->selected + delta + 4) % 4;
    }
}

static ScreenAction handle_key(void *context, KeyEvent event, uint32_t now_ms)
{
    (void)now_ms;
    IpodGameScreen *game = context;
    ScreenAction exit = navigation_exit_action(event);
    if (exit.type != SCREEN_ACTION_NONE) return exit;
    if (event.gesture != KEY_GESTURE_PRESS && event.gesture != KEY_GESTURE_REPEAT) return screen_action_none();
    int direction = event.key == KEY_WHEEL_UP || event.key == KEY_VOLUME_UP ? -1 :
                    event.key == KEY_WHEEL_DOWN || event.key == KEY_VOLUME_DOWN ? 1 : 0;
    if (direction != 0) {
        move_selection(game, direction);
    } else if (event.key == KEY_PLAY) {
        if (game->kind == IPOD_GAME_BRICK || game->kind == IPOD_GAME_PARACHUTE) {
            game->active = !game->active;
        } else if (game->kind == IPOD_GAME_MUSIC_QUIZ) {
            if (!game->answered) game->score += game->selected == game->round % 4 ? 1 : 0;
            game->answered = true;
            game->round++;
            game->selected = 0;
        } else {
            game->score++;
            game->selected = (game->selected + 1) % 4;
        }
    }
    return screen_action_none();
}

static void update(void *context, uint32_t now_ms)
{
    IpodGameScreen *game = context;
    if (now_ms - game->last_tick < 70) return;
    game->last_tick = now_ms;
    if (!game->active) return;
    if (game->kind == IPOD_GAME_BRICK) {
        game->ball_x += game->ball_dx;
        game->ball_y += game->ball_dy;
        if (game->ball_x <= FIELD_X + 2 || game->ball_x >= FIELD_X + FIELD_W - 2) game->ball_dx = -game->ball_dx;
        if (game->ball_y <= FIELD_Y + 2) game->ball_dy = 2;
        if (game->ball_y >= FIELD_Y + FIELD_H - 13 && game->ball_x >= game->player_x - 13 && game->ball_x <= game->player_x + 13) {
            game->ball_dy = -2;
            game->score++;
        } else if (game->ball_y > FIELD_Y + FIELD_H) {
            if (--game->lives <= 0) game->active = false;
            game->ball_x = game->player_x;
            game->ball_y = FIELD_Y + FIELD_H - 16;
        }
    } else if (game->kind == IPOD_GAME_PARACHUTE) {
        game->round = (game->round + 1) % FIELD_W;
        if (game->round % 8 == 0) game->score++;
    }
}

static void centered(Canvas *canvas, TextStyle style, Rect area, const char *text)
{
    label_draw(canvas, style, (Label){.area = label_centered_area(style.font, area, text), .text = text});
}

static void draw(void *context, Canvas *canvas)
{
    IpodGameScreen *game = context;
    const Theme *theme = game->theme;
    Rect content = theme_content_area(theme);
    Color fg = theme->colors->text;
    Color muted = theme->colors->text_secondary;
    header_draw(canvas, theme, game->screen.title);
    canvas_fill_rect(canvas, (Rect){FIELD_X, FIELD_Y, FIELD_W, FIELD_H}, theme->colors->background);
    TextStyle body = {.font = theme->fonts.body, .color = fg};
    TextStyle small = {.font = theme->fonts.small, .color = muted};
    if (game->kind == IPOD_GAME_BRICK) {
        for (int row = 0; row < BRICK_ROWS; row++) for (int col = 0; col < BRICK_COLS; col++) {
            if ((row * BRICK_COLS + col + game->score) % 11 == 0) continue;
            canvas_fill_rect(canvas, (Rect){FIELD_X + 4 + col * 29, FIELD_Y + 5 + row * 11, 25, 7}, fg);
        }
        canvas_fill_rect(canvas, (Rect){game->player_x - 12, FIELD_Y + FIELD_H - 8, 24, 3}, fg);
        canvas_fill_rect(canvas, (Rect){game->ball_x - 2, game->ball_y - 2, 4, 4}, fg);
        centered(canvas, body, (Rect){content.x, 159, content.width, 22}, game->active ? "Score: playing" : "Wheel moves  Play starts");
    } else if (game->kind == IPOD_GAME_PARACHUTE) {
        for (int i = 0; i < 3; i++) {
            int x = FIELD_X + 28 + ((game->round + i * 63) % (FIELD_W - 44));
            int y = FIELD_Y + 9 + ((game->round / 3 + i * 23) % 65);
            canvas_fill_rect(canvas, (Rect){x - 6, y, 12, 2}, fg);
            canvas_fill_rect(canvas, (Rect){x - 4, y + 2, 2, 4}, fg);
            canvas_fill_rect(canvas, (Rect){x + 2, y + 2, 2, 4}, fg);
            canvas_fill_rect(canvas, (Rect){x - 1, y + 6, 2, 5}, fg);
        }
        canvas_fill_rect(canvas, (Rect){game->player_x - 3, FIELD_Y + FIELD_H - 16, 6, 10}, fg);
        centered(canvas, body, (Rect){content.x, 159, content.width, 22}, "Wheel moves  Play fires");
    } else if (game->kind == IPOD_GAME_MUSIC_QUIZ) {
        static const char *const questions[] = {"Which format is lossless?", "Which unit measures tempo?", "What stores album art?", "Which is a music codec?"};
        static const char *const answers[][4] = {{"MP3", "FLAC", "AAC", "WAV"}, {"BPM", "Hz", "dB", "kB"}, {"Cover", "Queue", "Track", "Codec"}, {"FLAC", "PNG", "JPEG", "MP3"}};
        int q = game->round % 4;
        centered(canvas, body, (Rect){content.x, 46, content.width, 20}, questions[q]);
        for (int i = 0; i < 4; i++) {
            int y = 72 + i * 21;
            if (i == game->selected) canvas_fill_rect(canvas, (Rect){FIELD_X + 14, y, FIELD_W - 28, 19}, theme->colors->selection_background);
            TextStyle option = body; if (i == game->selected) option.color = theme->colors->selection_text;
            centered(canvas, option, (Rect){FIELD_X + 14, y, FIELD_W - 28, 19}, answers[q][i]);
        }
        centered(canvas, small, (Rect){content.x, 160, content.width, 18}, game->answered ? "Play for next question" : "Wheel selects  Play answers");
    } else {
        centered(canvas, body, (Rect){content.x, 50, content.width, 22}, "SOLITAIRE");
        for (int i = 0; i < 4; i++) {
            int x = FIELD_X + 9 + i * 49;
            canvas_fill_rect(canvas, (Rect){x, 80, 36, 52}, i == game->selected ? theme->colors->selection_background : fg);
            TextStyle card = body; if (i == game->selected) card.color = theme->colors->selection_text;
            centered(canvas, card, (Rect){x, 89, 36, 27}, i == (game->score % 4) ? "A" : (i % 2 ? "7" : "K"));
        }
        centered(canvas, small, (Rect){content.x, 145, content.width, 32}, "Select a card, Play moves it\nBuild your stacks");
    }
    centered(canvas, small, (Rect){content.x, content.y + content.height - 20, content.width, 18}, "Back returns to Games");
}

Screen *ipod_game_screen_init(IpodGameScreen *game, IpodGameKind kind, const Theme *theme)
{
    *game = (IpodGameScreen){.theme = theme, .kind = kind};
    game->screen = (Screen){.title = TITLES[kind], .context = game, .stays_on_wake = true,
                            .enter = enter, .handle_key = handle_key, .update = update, .draw = draw};
    return &game->screen;
}
