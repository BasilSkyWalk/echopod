#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hal/storage.h"

enum {
    CARD_FILE_SMALL_BYTES = 4096
};

typedef struct CardFile {
    const char *path;
    uint32_t size;
} CardFile;

extern const CardFile INTERFACE_CARD_FILES[];
extern const uint32_t INTERFACE_CARD_FILE_COUNT;

typedef struct CardFilesReport {
    bool library_created;
    bool card_full;
} CardFilesReport;

CardFilesReport card_files_prepare(void (*creating)(void));
uint32_t card_files_covers_size(uint32_t albums);
void card_files_fit_covers(uint32_t albums);
HalReserveResult card_files_reserve(const char *path);
