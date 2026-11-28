#include "settings/rocker.h"

static const Orientation ROCKER_SWAPPED_ORIENTATION = ORIENTATION_PORTRAIT;

bool rocker_swapped_in(Orientation orientation)
{
    return orientation == ROCKER_SWAPPED_ORIENTATION;
}

Key rocker_key(Key key, bool swapped)
{
    if (!swapped) {
        return key;
    }
    if (key == KEY_VOLUME_UP) {
        return KEY_VOLUME_DOWN;
    }
    if (key == KEY_VOLUME_DOWN) {
        return KEY_VOLUME_UP;
    }
    return key;
}

bool rocker_swaps_lists(uint8_t volume_keys)
{
    return volume_keys == VOLUME_KEYS_SWAPPED || volume_keys == VOLUME_KEYS_LISTS_ONLY;
}

bool rocker_turns_volume(uint8_t volume_keys)
{
    return volume_keys == VOLUME_KEYS_VOLUME_ONLY || volume_keys == VOLUME_KEYS_LISTS_ONLY;
}
