#include "engine/album_colors.h"

enum {
    BUCKET_BITS = 2,
    BUCKETS = 1 << (3 * BUCKET_BITS),
    NEAR_BLACK = 0x0020
};

typedef struct Totals {
    uint32_t red;
    uint32_t green;
    uint32_t blue;
    uint32_t count;
} Totals;

static uint32_t bucket_of(Color color)
{
    uint32_t red = (uint32_t)(color >> 11) >> (5 - BUCKET_BITS);
    uint32_t green = (uint32_t)(color >> 5 & 0x3F) >> (6 - BUCKET_BITS);
    uint32_t blue = (uint32_t)(color & 0x1F) >> (5 - BUCKET_BITS);
    return red << (2 * BUCKET_BITS) | green << BUCKET_BITS | blue;
}

static uint32_t busiest_bucket(const Color *pixels, uint32_t count)
{
    uint16_t tally[BUCKETS] = {0};
    uint32_t best = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint32_t bucket = bucket_of(pixels[index]);
        tally[bucket]++;
        if (tally[bucket] > tally[best]) {
            best = bucket;
        }
    }
    return best;
}

Color album_colors_main(const Color *pixels, uint32_t count)
{
    if (count == 0) {
        return ALBUM_COLORS_NONE;
    }
    uint32_t best = busiest_bucket(pixels, count);
    Totals totals = {0, 0, 0, 0};
    for (uint32_t index = 0; index < count; index++) {
        Color color = pixels[index];
        if (bucket_of(color) == best) {
            totals.red += (uint32_t)(color >> 11);
            totals.green += (uint32_t)(color >> 5 & 0x3F);
            totals.blue += (uint32_t)(color & 0x1F);
            totals.count++;
        }
    }
    Color main = (Color)((totals.red / totals.count) << 11 | (totals.green / totals.count) << 5 |
                         (totals.blue / totals.count));
    return main == ALBUM_COLORS_NONE ? NEAR_BLACK : main;
}
