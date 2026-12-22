#include "face_blur_mesh.h"

#include <stddef.h>

#include "core/resident.h"

enum {
    MESH_SHIFT = 8,
    MESH_ONE = 1 << MESH_SHIFT,
    MESH_LIGHT = 174,
    MESH_CROP_NUMERATOR = 7,
    MESH_CROP_DENOMINATOR = 10,
    VIBRANCY_NUMERATOR = 23,
    VIBRANCY_DENOMINATOR = 20
};

ECHO_NP_FACES_CODE static Color *pixel_address(Canvas *canvas, int x, int y)
{
    Rect bounds = canvas->bounds;
    return &canvas->pixels[(y - bounds.y) * bounds.width + (x - bounds.x)];
}

ECHO_NP_FACES_CODE static Color lerp(Color from, Color to, int fraction)
{
    int from_red = (from >> 11) & 0x1F;
    int from_green = (from >> 5) & 0x3F;
    int from_blue = from & 0x1F;
    int to_red = (to >> 11) & 0x1F;
    int to_green = (to >> 5) & 0x3F;
    int to_blue = to & 0x1F;
    int red = (from_red * (MESH_ONE - fraction) + to_red * fraction) >> MESH_SHIFT;
    int green = (from_green * (MESH_ONE - fraction) + to_green * fraction) >> MESH_SHIFT;
    int blue = (from_blue * (MESH_ONE - fraction) + to_blue * fraction) >> MESH_SHIFT;
    return (Color)((red << 11) | (green << 5) | blue);
}

ECHO_NP_FACES_CODE static Color block_average(const Image *cover, int left, int top)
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

ECHO_NP_FACES_CODE static Color color_boost_vibrancy(Color color, int num, int den)
{
    int red = (color >> 11) & 0x1F;
    int green = (color >> 6) & 0x1F;
    int blue = color & 0x1F;
    int gray = (red * 299 + green * 587 + blue * 114) / 1000;
    int boosted_red = gray + (red - gray) * num / den;
    int boosted_green = gray + (green - gray) * num / den;
    int boosted_blue = gray + (blue - gray) * num / den;
    red = boosted_red < 0 ? 0 : (boosted_red > 31 ? 31 : boosted_red);
    green = boosted_green < 0 ? 0 : (boosted_green > 31 ? 31 : boosted_green);
    blue = boosted_blue < 0 ? 0 : (boosted_blue > 31 ? 31 : boosted_blue);
    return (Color)((red << 11) | ((green << 1) << 5) | blue);
}

ECHO_NP_FACES_CODE static void corner_sample(const Image *cover, Color corners[4])
{
    int crop_width = cover->width * MESH_CROP_NUMERATOR / MESH_CROP_DENOMINATOR;
    int crop_height = cover->height * MESH_CROP_NUMERATOR / MESH_CROP_DENOMINATOR;
    crop_width = crop_width > 0 ? crop_width : cover->width;
    crop_height = crop_height > 0 ? crop_height : cover->height;
    int crop_left = (cover->width - crop_width) / 2;
    int crop_top = (cover->height - crop_height) / 2;
    int right = crop_left + crop_width - 1;
    int bottom = crop_top + crop_height - 1;
    corners[0] = block_average(cover, crop_left, crop_top);
    corners[1] = block_average(cover, right, crop_top);
    corners[2] = block_average(cover, crop_left, bottom);
    corners[3] = block_average(cover, right, bottom);
    for (int corner = 0; corner < 4; corner++) {
        Color vibrant =
            color_boost_vibrancy(corners[corner], VIBRANCY_NUMERATOR, VIBRANCY_DENOMINATOR);
        corners[corner] = color_scale(vibrant, MESH_LIGHT);
    }
}

ECHO_NP_FACES_CODE void mesh_draw_ambient(Canvas *canvas, const Image *cover, Rect area,
                                          Color fallback)
{
    if (cover == NULL || cover->pixels == NULL || cover->width <= 0 || cover->height <= 0) {
        canvas_fill_rect(canvas, area, fallback);
        return;
    }
    Rect visible = rect_intersection(canvas->clip, area);
    if (rect_is_empty(visible)) {
        return;
    }
    Color corners[4];
    corner_sample(cover, corners);
    int last_column = area.width > 1 ? area.width - 1 : 1;
    int last_row = area.height > 1 ? area.height - 1 : 1;
    uint32_t step_x = ((uint32_t)MESH_ONE << 16) / (uint32_t)last_column;
    uint32_t row_fx = (uint32_t)(visible.x - area.x) * step_x;
    int right = visible.x + visible.width;
    int bottom = visible.y + visible.height;
    for (int y = visible.y; y < bottom; y++) {
        int fraction_y = (int)((uint32_t)(y - area.y) * MESH_ONE / (uint32_t)last_row);
        Color left_color = lerp(corners[0], corners[2], fraction_y);
        Color right_color = lerp(corners[1], corners[3], fraction_y);
        Color *target = pixel_address(canvas, visible.x, y);
        uint32_t fixed = row_fx;
        for (int x = visible.x; x < right; x++) {
            *target++ = lerp(left_color, right_color, (int)(fixed >> 16));
            fixed += step_x;
        }
    }
}
