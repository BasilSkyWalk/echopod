#include "emmc.h"

#include <stddef.h>

#include "hal/storage.h"

enum {
    IMAGE_SECTOR_BYTES = 512,
    IMAGE_SLOT_SECTORS = 0xD00000 / IMAGE_SECTOR_BYTES
};

static const char IMAGE_PATH[] = "/.echo/neo_image.bin";

static HalFile image;
static bool opened;

static bool open_image(void)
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

bool emmc_start(EmmcInfo *info)
{
    *info = (EmmcInfo){0};
    if (!open_image()) {
        return false;
    }
    info->sector_count = image.size / IMAGE_SECTOR_BYTES;
    info->layout = (EmmcLayout){.slot_1 = 0,
                                .slot_2 = 0,
                                .slot_sectors = IMAGE_SLOT_SECTORS,
                                .firmware_end = info->sector_count};
    return true;
}

bool emmc_status(uint32_t *status)
{
    *status = 0;
    return open_image();
}

bool emmc_is_sd_nand(void)
{
    return false;
}

bool emmc_read(void *context, uint32_t lba, uint32_t count, void *buffer)
{
    (void)context;
    uint32_t length = count * IMAGE_SECTOR_BYTES;
    if (!open_image()) {
        return false;
    }
    if (hal_file_read(image, lba * IMAGE_SECTOR_BYTES, buffer, length)) {
        return true;
    }
    forget_image();
    return open_image() && hal_file_read(image, lba * IMAGE_SECTOR_BYTES, buffer, length);
}

bool emmc_write(void *context, uint32_t lba, uint32_t count, const void *buffer)
{
    (void)context;
    (void)lba;
    (void)count;
    (void)buffer;
    return false;
}

BlockDevice emmc_device(void)
{
    return (BlockDevice){emmc_read, NULL, NULL};
}

uint32_t emmc_fifo_depth_words(void)
{
    return 0;
}

bool emmc_volume_read(void *context, uint32_t lba, uint32_t count, void *buffer)
{
    (void)context;
    (void)lba;
    (void)count;
    (void)buffer;
    return false;
}

bool emmc_volume_write(void *context, uint32_t lba, uint32_t count, const void *buffer)
{
    (void)context;
    (void)lba;
    (void)count;
    (void)buffer;
    return false;
}
