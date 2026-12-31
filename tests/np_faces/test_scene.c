#include <string.h>

#include "check.h"
#include "np_faces/scene.h"
#include "np_faces_test.h"

#define SCENE_OP(id, name, kind, count, raw) OP_##id,
enum {
#include "np_faces/scene_ops.def"
    OP_COUNT
};
#undef SCENE_OP

#define SCENE_SOURCE(id, name) SOURCE_##id,
enum {
#include "np_faces/scene_sources.def"
    SOURCE_COUNT
};
#undef SCENE_SOURCE

enum {
    IMMEDIATE = 0x8000,
    FIRST_FREE = 40,
    MOST_BYTES = 256,
    RED = 0xF800,
    TEXT_LEFT = 10,
    TEXT_TOP = 30,
    TEXT_WIDTH = 100,
    TEXT_ROW = 20,
    TEXT_INK = 31
};

typedef struct Program {
    uint8_t bytes[MOST_BYTES];
    uint32_t size;
} Program;

static Color pixels[NP_TEST_PIXELS];

static void put(Program *program, uint16_t value)
{
    program->bytes[program->size++] = (uint8_t)value;
    program->bytes[program->size++] = (uint8_t)(value >> 8);
}

static void op(Program *program, int code)
{
    program->bytes[program->size++] = (uint8_t)code;
}

static uint16_t number(int value)
{
    return (uint16_t)(IMMEDIATE | ((unsigned)value & 0x7FFF));
}

static void rect(Program *program, int x, int y, uint16_t color)
{
    op(program, OP_RECT);
    put(program, number(x));
    put(program, number(y));
    put(program, number(4));
    put(program, number(4));
    put(program, color);
}

static void red(Program *program, uint16_t target)
{
    op(program, OP_CONST);
    put(program, target);
    put(program, RED);
    put(program, 0);
}

static NpTestScene run_themed(const Program *program, const SceneMenu *menu,
                              const ThemeIcons *icons)
{
    NpTestScene scene = np_test_scene(NP_FACE_STANDARD, NP_TEST_LAYOUTS[0], NP_TEST_PLAYING);
    static uint32_t work[SCENE_WORK_BYTES / sizeof(uint32_t)];
    scene.frame.scene = (SceneCode){program->bytes, program->size, NULL, 0, work, sizeof work};
    if (icons != NULL) {
        scene.theme.icons = icons;
    }
    np_test_clear(pixels);
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, scene.layout.width, scene.layout.height});
    NowPlayingFrame frame = np_test_frame(&scene);
    frame.menu = menu;
    scene_draw(&frame, &canvas);
    return scene;
}

static NpTestScene run_with(const Program *program, const SceneMenu *menu)
{
    return run_themed(program, menu, NULL);
}

static void run_scene(NpTestScene *scene, const Program *program, const char *strings,
                      uint32_t strings_size)
{
    static uint32_t work[SCENE_WORK_BYTES / sizeof(uint32_t)];
    scene->frame.scene =
        (SceneCode){program->bytes, program->size, strings, strings_size, work, sizeof work};
    np_test_clear(pixels);
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, scene->layout.width, scene->layout.height});
    NowPlayingFrame frame = np_test_frame(scene);
    scene_draw(&frame, &canvas);
}

static NpTestScene run(const Program *program, const char *strings, uint32_t strings_size)
{
    NpTestScene scene = np_test_scene(NP_FACE_STANDARD, NP_TEST_LAYOUTS[0], NP_TEST_PLAYING);
    run_scene(&scene, program, strings, strings_size);
    return scene;
}

static const char *const LABELS[] = {"Music", "Settings", "Diagnostics"};
static Rect menu_area;
static int menu_draws;

static int label_count(const void *context)
{
    (void)context;
    return 3;
}

static const char *label_at(const void *context, int index)
{
    (void)context;
    return LABELS[index];
}

static void draw_menu(void *context, Canvas *canvas, Rect area)
{
    (void)context;
    (void)canvas;
    menu_area = area;
    menu_draws++;
}

static int slot_at(void *context, int position)
{
    (void)context;
    return position == 0 ? 0 : position + 2;
}

static const ListModel MODEL = {.count = label_count, .label = label_at};
static const SceneMenu MENU = {&MODEL, 2, draw_menu, slot_at, NULL};

static void value(Program *program, int code, uint16_t target)
{
    op(program, code);
    put(program, target);
}

static void plain_item(Program *program, int index, int y)
{
    op(program, OP_ITEM);
    put(program, FIRST_FREE + 3);
    put(program, number(index));
    op(program, OP_PLAIN);
    put(program, FIRST_FREE + 3);
    put(program, number(1));
    put(program, number(0));
    put(program, number(y));
    put(program, number(120));
    put(program, number(20));
    put(program, number(31));
}

static Color at(const NpTestScene *scene, int x, int y)
{
    return np_test_pixel(pixels, scene->layout, x, y);
}

static bool drawn_in(const NpTestScene *scene, Rect area)
{
    for (int y = area.y; y < area.y + area.height; y++) {
        for (int x = area.x; x < area.x + area.width; x++) {
            if (at(scene, x, y) != NP_TEST_SENTINEL) {
                return true;
            }
        }
    }
    return false;
}

static void a_scene_computes_and_draws(void)
{
    Program program = {.size = 0};
    red(&program, FIRST_FREE);
    op(&program, OP_ADD);
    put(&program, FIRST_FREE + 1);
    put(&program, number(10));
    put(&program, number(20));
    rect(&program, 0, 0, FIRST_FREE);
    op(&program, OP_ADD);
    put(&program, FIRST_FREE + 2);
    put(&program, FIRST_FREE + 1);
    put(&program, number(5));
    op(&program, OP_RECT);
    put(&program, FIRST_FREE + 2);
    put(&program, number(50));
    put(&program, number(2));
    put(&program, number(2));
    put(&program, FIRST_FREE);
    op(&program, OP_END);
    NpTestScene scene = run(&program, NULL, 0);
    CHECK_EQUAL(RED, at(&scene, 1, 1));
    CHECK_EQUAL(RED, at(&scene, 35, 50));
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 34, 50));
}

static void an_empty_or_missing_scene_draws_nothing(void)
{
    Program program = {.size = 0};
    NpTestScene scene = run(&program, NULL, 0);
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 1, 1));
    scene.frame.scene = (SceneCode){0};
    NowPlayingFrame frame = np_test_frame(&scene);
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, scene.layout.width, scene.layout.height});
    scene_draw(&frame, &canvas);
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 1, 1));
}

static void a_cut_short_or_unknown_op_stops_the_scene(void)
{
    Program program = {.size = 0};
    rect(&program, 0, 0, number(31));
    op(&program, OP_COUNT);
    rect(&program, 10, 10, number(31));
    NpTestScene scene = run(&program, NULL, 0);
    CHECK_EQUAL(31, at(&scene, 1, 1));
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 11, 11));
    program.size = 0;
    rect(&program, 0, 0, number(31));
    rect(&program, 10, 10, number(31));
    program.size -= 3;
    scene = run(&program, NULL, 0);
    CHECK_EQUAL(31, at(&scene, 1, 1));
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 11, 11));
}

static void an_endless_loop_stops_after_its_steps(void)
{
    Program program = {.size = 0};
    rect(&program, 0, 0, number(31));
    op(&program, OP_JUMP);
    put(&program, 0);
    NpTestScene scene = run(&program, NULL, 0);
    CHECK_EQUAL(31, at(&scene, 1, 1));
    program.size = 0;
    op(&program, OP_JUMP);
    put(&program, 60000);
    scene = run(&program, NULL, 0);
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 1, 1));
}

static void inputs_and_registers_out_of_range_cannot_be_written(void)
{
    Program program = {.size = 0};
    op(&program, OP_SET);
    put(&program, 0);
    put(&program, number(100));
    op(&program, OP_SET);
    put(&program, 5000);
    put(&program, number(7));
    op(&program, OP_DIV);
    put(&program, FIRST_FREE);
    put(&program, number(9));
    put(&program, number(0));
    op(&program, OP_RECT);
    put(&program, 0);
    put(&program, FIRST_FREE);
    put(&program, number(4));
    put(&program, number(4));
    put(&program, number(31));
    NpTestScene scene = run(&program, NULL, 0);
    CHECK_EQUAL(31, at(&scene, 1, 1));
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 101, 1));
}

static void text_row(Program *program, int source, int row)
{
    op(program, OP_TEXT);
    put(program, number(source));
    put(program, number(1));
    put(program, number(TEXT_LEFT));
    put(program, number(TEXT_TOP + TEXT_ROW * row));
    put(program, number(TEXT_WIDTH));
    put(program, number(TEXT_ROW));
    put(program, number(0));
    put(program, number(TEXT_INK));
}

static bool row_written(const NpTestScene *scene, int row)
{
    int top = TEXT_TOP + TEXT_ROW * row;
    for (int y = top; y < top + TEXT_ROW; y++) {
        for (int x = TEXT_LEFT; x < TEXT_LEFT + TEXT_WIDTH; x++) {
            if (at(scene, x, y) == TEXT_INK) {
                return true;
            }
        }
    }
    return false;
}

static void text_past_the_string_table_is_left_out(void)
{
    static const char STRINGS[] = {'A', 'B', '\0', 'C'};
    Program program = {.size = 0};
    for (int index = 0; index < 3; index++) {
        text_row(&program, SCENE_STRING_BASE + index, index);
    }
    NpTestScene scene = run(&program, STRINGS, sizeof STRINGS);
    CHECK(row_written(&scene, 0));
    CHECK(!row_written(&scene, 1));
    CHECK(!row_written(&scene, 2));
}

static void a_scene_shows_the_lyric_lines_around_the_current_one(void)
{
    static const int ROWS[] = {SOURCE_LYRIC_BEFORE2, SOURCE_LYRIC_BEFORE, SOURCE_LYRIC,
                               SOURCE_LYRIC_AFTER, SOURCE_LYRIC_AFTER2};
    Program program = {.size = 0};
    for (int row = 0; row < 5; row++) {
        text_row(&program, ROWS[row], row);
    }
    NpTestScene scene = np_test_scene(NP_FACE_STANDARD, NP_TEST_LAYOUTS[0], NP_TEST_LYRIC);
    scene.frame.lyric_before[0] = "AB";
    scene.frame.lyric_after[1] = "AB";
    scene.frame.lyric_after[0] = "";
    run_scene(&scene, &program, NULL, 0);
    CHECK(!row_written(&scene, 0));
    CHECK(row_written(&scene, 1));
    CHECK(row_written(&scene, 2));
    CHECK(!row_written(&scene, 3));
    CHECK(row_written(&scene, 4));
}

static void a_song_without_lyrics_shows_no_lyric_lines(void)
{
    Program program = {.size = 0};
    for (int source = SOURCE_LYRIC_BEFORE; source < SOURCE_COUNT; source++) {
        text_row(&program, source, source - SOURCE_LYRIC_BEFORE);
    }
    NpTestScene scene = run(&program, NULL, 0);
    for (int row = 0; row < SOURCE_COUNT - SOURCE_LYRIC_BEFORE; row++) {
        CHECK(!row_written(&scene, row));
    }
}

static void clips_nest_and_extra_unclips_are_harmless(void)
{
    Program program = {.size = 0};
    for (int depth = 0; depth < 6; depth++) {
        op(&program, OP_CLIP);
        put(&program, number(0));
        put(&program, number(0));
        put(&program, number(20 - depth));
        put(&program, number(20));
    }
    rect(&program, 0, 0, number(31));
    op(&program, OP_RECT);
    put(&program, number(0));
    put(&program, number(0));
    put(&program, number(40));
    put(&program, number(2));
    put(&program, number(30));
    for (int depth = 0; depth < 8; depth++) {
        op(&program, OP_UNCLIP);
    }
    rect(&program, 30, 0, number(29));
    NpTestScene scene = run(&program, NULL, 0);
    CHECK_EQUAL(30, at(&scene, 16, 1));
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 17, 1));
    CHECK_EQUAL(29, at(&scene, 31, 1));
}

static void a_home_scene_reads_the_menu(void)
{
    Program program = {.size = 0};
    value(&program, OP_ITEMS, FIRST_FREE);
    value(&program, OP_SELECTED, FIRST_FREE + 1);
    op(&program, OP_RECT);
    put(&program, FIRST_FREE);
    put(&program, FIRST_FREE + 1);
    put(&program, number(1));
    put(&program, number(1));
    put(&program, number(30));
    plain_item(&program, 1, 40);
    plain_item(&program, 3, 70);
    op(&program, OP_MENU);
    put(&program, number(5));
    put(&program, number(6));
    put(&program, number(70));
    put(&program, number(28));
    menu_draws = 0;
    NpTestScene scene = run_with(&program, &MENU);
    CHECK_EQUAL(30, at(&scene, 3, 2));
    CHECK(drawn_in(&scene, (Rect){0, 40, 120, 20}));
    CHECK(!drawn_in(&scene, (Rect){0, 70, 120, 20}));
    CHECK_EQUAL(1, menu_draws);
    CHECK_EQUAL(5, menu_area.x);
    CHECK_EQUAL(6, menu_area.y);
    CHECK_EQUAL(70, menu_area.width);
    CHECK_EQUAL(28, menu_area.height);
}

static void without_a_menu_the_menu_ops_draw_nothing(void)
{
    Program program = {.size = 0};
    value(&program, OP_ITEMS, FIRST_FREE);
    value(&program, OP_SELECTED, FIRST_FREE + 1);
    op(&program, OP_RECT);
    put(&program, FIRST_FREE);
    put(&program, FIRST_FREE + 1);
    put(&program, number(1));
    put(&program, number(1));
    put(&program, number(30));
    plain_item(&program, 0, 40);
    op(&program, OP_MENU);
    put(&program, number(0));
    put(&program, number(0));
    put(&program, number(10));
    put(&program, number(10));
    menu_draws = 0;
    NpTestScene scene = run_with(&program, NULL);
    CHECK_EQUAL(30, at(&scene, 0, 0));
    CHECK(!drawn_in(&scene, (Rect){0, 40, 120, 20}));
    CHECK_EQUAL(0, menu_draws);
}

static void item_icon(Program *program, int position, int x)
{
    op(program, OP_ITEM_ICON);
    put(program, number(position));
    put(program, number(x));
    put(program, number(10));
    put(program, number(2));
    put(program, number(2));
    put(program, FIRST_FREE);
}

static Program item_icons(void)
{
    Program program = {.size = 0};
    red(&program, FIRST_FREE);
    item_icon(&program, 0, 10);
    item_icon(&program, 1, 20);
    item_icon(&program, 3, 30);
    item_icon(&program, -1, 40);
    return program;
}

static const uint8_t SOLID_ICON[] = {0xFF, 0xFF};

static void a_tile_draws_the_icon_of_the_item_it_holds(void)
{
    static ThemeIcons icons;
    icons.masks[THEME_ICON_HOME_SETTINGS] = (IconMask){SOLID_ICON, 2, 2};
    Program program = item_icons();
    NpTestScene scene = run_themed(&program, &MENU, &icons);
    CHECK_EQUAL(RED, at(&scene, 20, 10));
    CHECK_EQUAL(RED, at(&scene, 21, 11));
    CHECK(!drawn_in(&scene, (Rect){10, 10, 2, 2}));
    CHECK(!drawn_in(&scene, (Rect){30, 10, 2, 2}));
    CHECK(!drawn_in(&scene, (Rect){40, 10, 2, 2}));
}

static void without_a_menu_or_an_icon_a_tile_draws_no_icon(void)
{
    static ThemeIcons icons;
    icons.masks[THEME_ICON_HOME_SETTINGS] = (IconMask){SOLID_ICON, 2, 2};
    Program program = item_icons();
    NpTestScene scene = run_themed(&program, NULL, &icons);
    CHECK(!drawn_in(&scene, (Rect){0, 10, 60, 2}));
    scene = run_with(&program, &MENU);
    CHECK(!drawn_in(&scene, (Rect){0, 10, 60, 2}));
}

static void a_backdrop_fills_its_area_with_the_theme(void)
{
    Program program = {.size = 0};
    op(&program, OP_BACKDROP);
    put(&program, number(0));
    put(&program, number(0));
    put(&program, number(8));
    put(&program, number(8));
    NpTestScene scene = run(&program, NULL, 0);
    CHECK(at(&scene, 7, 7) != NP_TEST_SENTINEL);
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 8, 8));
}

enum {
    MESH_SIDE = 10,
    MESH_LIGHT = 174,
    MESH_RED = 0xF800,
    MESH_GREEN = 0x07E0,
    MESH_BLUE = 0x001F,
    MESH_WHITE = 0xFFFF
};

static Color mesh_boost(Color color)
{
    int red = (color >> 11) & 0x1F;
    int green = (color >> 6) & 0x1F;
    int blue = color & 0x1F;
    int gray = (red * 299 + green * 587 + blue * 114) / 1000;
    int boosted_red = gray + (red - gray) * 23 / 20;
    int boosted_green = gray + (green - gray) * 23 / 20;
    int boosted_blue = gray + (blue - gray) * 23 / 20;
    red = boosted_red < 0 ? 0 : (boosted_red > 31 ? 31 : boosted_red);
    green = boosted_green < 0 ? 0 : (boosted_green > 31 ? 31 : boosted_green);
    blue = boosted_blue < 0 ? 0 : (boosted_blue > 31 ? 31 : boosted_blue);
    return (Color)((red << 11) | ((green << 1) << 5) | blue);
}

static Color mesh_block(const Image *cover, int left, int top)
{
    int width = cover->width >= 2 ? 2 : 1;
    int height = cover->height >= 2 ? 2 : 1;
    left = left < cover->width - width ? left : cover->width - width;
    top = top < cover->height - height ? top : cover->height - height;
    left = left > 0 ? left : 0;
    top = top > 0 ? top : 0;
    int red = 0;
    int green = 0;
    int blue = 0;
    for (int y = top; y < top + height; y++) {
        for (int x = left; x < left + width; x++) {
            Color color = cover->pixels[y * cover->width + x];
            red += (color >> 11) & 0x1F;
            green += (color >> 5) & 0x3F;
            blue += color & 0x1F;
        }
    }
    int count = width * height;
    return (Color)(((red / count) << 11) | ((green / count) << 5) | (blue / count));
}

static void mesh_corners(const Image *cover, Color corners[4])
{
    int crop_width = cover->width * 7 / 10;
    int crop_height = cover->height * 7 / 10;
    crop_width = crop_width > 0 ? crop_width : cover->width;
    crop_height = crop_height > 0 ? crop_height : cover->height;
    int crop_left = (cover->width - crop_width) / 2;
    int crop_top = (cover->height - crop_height) / 2;
    int right = crop_left + crop_width - 1;
    int bottom = crop_top + crop_height - 1;
    corners[0] = mesh_block(cover, crop_left, crop_top);
    corners[1] = mesh_block(cover, right, crop_top);
    corners[2] = mesh_block(cover, crop_left, bottom);
    corners[3] = mesh_block(cover, right, bottom);
    for (int corner = 0; corner < 4; corner++) {
        corners[corner] = color_scale(mesh_boost(corners[corner]), MESH_LIGHT);
    }
}

static Color mesh_lerp(Color from, Color to, int fraction)
{
    int from_red = (from >> 11) & 0x1F;
    int from_green = (from >> 5) & 0x3F;
    int from_blue = from & 0x1F;
    int to_red = (to >> 11) & 0x1F;
    int to_green = (to >> 5) & 0x3F;
    int to_blue = to & 0x1F;
    int red = (from_red * (256 - fraction) + to_red * fraction) >> 8;
    int green = (from_green * (256 - fraction) + to_green * fraction) >> 8;
    int blue = (from_blue * (256 - fraction) + to_blue * fraction) >> 8;
    return (Color)((red << 11) | (green << 5) | blue);
}

static void a_mesh_paints_the_ambient_gradient_from_the_cover_corners(void)
{
    static Color cover_pixels[MESH_SIDE * MESH_SIDE];
    for (int y = 0; y < MESH_SIDE; y++) {
        for (int x = 0; x < MESH_SIDE; x++) {
            bool right = x >= MESH_SIDE / 2;
            bool bottom = y >= MESH_SIDE / 2;
            cover_pixels[y * MESH_SIDE + x] =
                bottom ? (right ? MESH_WHITE : MESH_BLUE) : (right ? MESH_GREEN : MESH_RED);
        }
    }
    Image cover = {cover_pixels, MESH_SIDE, MESH_SIDE};
    Color corners[4];
    mesh_corners(&cover, corners);
    Program program = {.size = 0};
    op(&program, OP_MESH);
    put(&program, number(0));
    NpTestScene scene = np_test_scene(NP_FACE_STANDARD, NP_TEST_LAYOUTS[0], NP_TEST_PLAYING);
    scene.frame.area = (Rect){0, 0, 9, 9};
    Rect area = scene.frame.area;
    scene.frame.cover = cover;
    run_scene(&scene, &program, NULL, 0);
    CHECK_EQUAL(corners[0], at(&scene, area.x, area.y));
    CHECK_EQUAL(corners[1], at(&scene, area.x + area.width - 1, area.y));
    CHECK_EQUAL(corners[2], at(&scene, area.x, area.y + area.height - 1));
    CHECK_EQUAL(corners[3], at(&scene, area.x + area.width - 1, area.y + area.height - 1));
    Color left = mesh_lerp(corners[0], corners[2], 128);
    Color right = mesh_lerp(corners[1], corners[3], 128);
    CHECK_EQUAL(mesh_lerp(left, right, 128),
                at(&scene, area.x + area.width / 2, area.y + area.height / 2));
}

static void a_mesh_without_a_cover_fills_the_area_with_its_fallback(void)
{
    Program program = {.size = 0};
    op(&program, OP_MESH);
    put(&program, number(0x1234));
    NpTestScene scene = np_test_scene(NP_FACE_STANDARD, NP_TEST_LAYOUTS[0], NP_TEST_NO_COVER);
    run_scene(&scene, &program, NULL, 0);
    CHECK_EQUAL(0x1234, at(&scene, 1, 25));
    CHECK_EQUAL(0x1234, at(&scene, 319, 169));
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 0, 0));
    CHECK_EQUAL(NP_TEST_SENTINEL, at(&scene, 0, 23));
}

static SceneLyricsStyle lyrics_seen;
static const void *lyrics_context_seen;
static int lyrics_draws;

static void note_lyrics(const void *context, Canvas *canvas, const SceneLyricsStyle *style)
{
    (void)canvas;
    lyrics_context_seen = context;
    lyrics_seen = *style;
    lyrics_draws++;
}

static void a_lyrics_block_hands_its_box_font_and_colours_to_the_screen(void)
{
    Program program = {.size = 0};
    op(&program, OP_LYRICS);
    const int args[] = {2, 5, 6, 50, 40, 2};
    for (size_t index = 0; index < sizeof args / sizeof args[0]; index++) {
        put(&program, number(args[index]));
    }
    put(&program, number(0x1234));
    put(&program, number(31));
    static uint32_t work[SCENE_WORK_BYTES / sizeof(uint32_t)];
    NpTestScene scene = np_test_scene(NP_FACE_STANDARD, NP_TEST_LAYOUTS[0], NP_TEST_PLAYING);
    scene.frame.scene = (SceneCode){program.bytes, program.size, NULL, 0, work, sizeof work};
    np_test_clear(pixels);
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, scene.layout.width, scene.layout.height});
    NowPlayingFrame frame = np_test_frame(&scene);
    frame.lyrics = NULL;
    lyrics_draws = 0;
    scene_draw(&frame, &canvas);
    CHECK_EQUAL(0, lyrics_draws);
    static const int context = 7;
    frame.lyrics = note_lyrics;
    frame.lyrics_context = &context;
    scene_draw(&frame, &canvas);
    CHECK_EQUAL(1, lyrics_draws);
    CHECK(lyrics_context_seen == &context);
    CHECK(lyrics_seen.font == scene.theme.fonts.small);
    CHECK_EQUAL(5, lyrics_seen.area.x);
    CHECK_EQUAL(6, lyrics_seen.area.y);
    CHECK_EQUAL(50, lyrics_seen.area.width);
    CHECK_EQUAL(40, lyrics_seen.area.height);
    CHECK_EQUAL(2, lyrics_seen.align);
    CHECK_EQUAL(0x1234, lyrics_seen.lit);
    CHECK_EQUAL(31, lyrics_seen.dim);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_scene_computes_and_draws),
        TEST_CASE(an_empty_or_missing_scene_draws_nothing),
        TEST_CASE(a_cut_short_or_unknown_op_stops_the_scene),
        TEST_CASE(an_endless_loop_stops_after_its_steps),
        TEST_CASE(inputs_and_registers_out_of_range_cannot_be_written),
        TEST_CASE(text_past_the_string_table_is_left_out),
        TEST_CASE(a_scene_shows_the_lyric_lines_around_the_current_one),
        TEST_CASE(a_song_without_lyrics_shows_no_lyric_lines),
        TEST_CASE(clips_nest_and_extra_unclips_are_harmless),
        TEST_CASE(a_home_scene_reads_the_menu),
        TEST_CASE(without_a_menu_the_menu_ops_draw_nothing),
        TEST_CASE(a_backdrop_fills_its_area_with_the_theme),
        TEST_CASE(a_mesh_paints_the_ambient_gradient_from_the_cover_corners),
        TEST_CASE(a_mesh_without_a_cover_fills_the_area_with_its_fallback),
        TEST_CASE(a_lyrics_block_hands_its_box_font_and_colours_to_the_screen),
        TEST_CASE(a_tile_draws_the_icon_of_the_item_it_holds),
        TEST_CASE(without_a_menu_or_an_icon_a_tile_draws_no_icon),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
