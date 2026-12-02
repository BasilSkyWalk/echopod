#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "device/block_device.h"
#include "device/emmc_layout.h"

typedef struct EmmcInfo {
    uint32_t sector_count;
    uint32_t serial;
    bool sd_nand;
    EmmcLayout layout;
} EmmcInfo;

bool emmc_start(EmmcInfo *info);
bool emmc_status(uint32_t *status);
bool emmc_is_sd_nand(void);
#ifdef ECHO_BOARD_NEO
bool emmc_internal(void);
#endif
bool emmc_read(void *context, uint32_t lba, uint32_t count, void *buffer);
bool emmc_write(void *context, uint32_t lba, uint32_t count, const void *buffer);
BlockDevice emmc_device(void);
uint32_t emmc_fifo_depth_words(void);
bool emmc_volume_read(void *context, uint32_t lba, uint32_t count, void *buffer);
bool emmc_volume_write(void *context, uint32_t lba, uint32_t count, const void *buffer);
