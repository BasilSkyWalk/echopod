#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "emmc.h"

bool neo_card_image_start(EmmcInfo *info);
bool neo_card_image_read(uint32_t lba, uint32_t count, void *buffer);
bool neo_card_image_open(void);
