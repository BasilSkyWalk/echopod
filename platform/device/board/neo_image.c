#include "neo_image.h"

#include "hal/storage.h"

enum {
    IMAGE_SECTOR_BYTES = 512,
    IMAGE_SLOT_SECTORS = 0xD00000 / IMAGE_SECTOR_BYTES
};

static const char IMAGE_PATH[] = "/.echo/neo_image.bin";

static HalFile image;
static bool opened;

bool neo_card_image_open(void)
{
    if (!opened) {
        opened = hal_file_open(&image, IMAGE_PATH) && image.size >= IMAGE_SECTOR_BYTES;
    }
    return opened;
}

static void forget_image(void)
{
    if (opened) {
        hal_file_close(&image);
    }
    opened = false;
}

bool neo_card_image_start(EmmcInfo *info)
{
    *info = (EmmcInfo){0};
    if (!neo_card_image_open()) {
        return false;
    }
    info->sector_count = image.size / IMAGE_SECTOR_BYTES;
    info->layout = (EmmcLayout){.slot_1 = 0,
                                .slot_2 = 0,
                                .slot_sectors = IMAGE_SLOT_SECTORS,
                                .firmware_end = info->sector_count};
    return true;
}

bool neo_card_image_read(uint32_t lba, uint32_t count, void *buffer)
{
    uint32_t length = count * IMAGE_SECTOR_BYTES;
    if (!neo_card_image_open()) {
        return false;
    }
    if (hal_file_read(image, lba * IMAGE_SECTOR_BYTES, buffer, length)) {
        return true;
    }
    forget_image();
    return neo_card_image_open() && hal_file_read(image, lba * IMAGE_SECTOR_BYTES, buffer, length);
}
