#include <stddef.h>

#include "board.h"
#include "core/volume_path.h"
#include "device/fat.h"
#include "emmc.h"
#include "hal/storage.h"
#include "hal/time.h"
#include "sd.h"
#include "storage_reset.h"

enum {
    DOS_FIRST_YEAR = 1980
};

enum {
    OPEN_FILE_CAPACITY = 8,
    OPEN_DIR_CAPACITY = 16
};

enum {
    CARD_VOLUME,
    INTERNAL_VOLUME,
    VOLUME_COUNT
};

typedef enum MountState {
    MOUNT_NOT_TRIED,
    MOUNT_READY,
    MOUNT_FAILED
} MountState;

_Static_assert((int)HAL_NAME_CAPACITY == (int)FAT_NAME_CAPACITY, "listed names fit the HAL entry");

static MountState mount_state[VOLUME_COUNT];
static FatVolume volumes[VOLUME_COUNT];
static FatFile files[OPEN_FILE_CAPACITY];
static bool in_use[OPEN_FILE_CAPACITY];
static uint8_t file_volume[OPEN_FILE_CAPACITY];
static FatDirCursor dirs[OPEN_DIR_CAPACITY];
static bool dir_in_use[OPEN_DIR_CAPACITY];
static uint8_t dir_volume[OPEN_DIR_CAPACITY];
static bool owes_internal[OPEN_DIR_CAPACITY];
static FatDirEntry listed;

static bool start_device(int which, BlockDevice *device)
{
    if (which == CARD_VOLUME) {
        return sd_start(device);
    }
    EmmcInfo info;
    *device = (BlockDevice){emmc_volume_read, NULL, NULL};
    return emmc_start(&info);
}

static FatVolume *mounted(int which)
{
    if (mount_state[which] == MOUNT_NOT_TRIED) {
        BlockDevice device;
        bool ready = start_device(which, &device) && fat_mount(&volumes[which], device);
        mount_state[which] = ready ? MOUNT_READY : MOUNT_FAILED;
    }
    return mount_state[which] == MOUNT_READY ? &volumes[which] : NULL;
}

static FatVolume *volume_for(const char **path, int *which)
{
    const char *inside = volume_internal_path(*path);
    *which = inside != NULL ? INTERNAL_VOLUME : CARD_VOLUME;
    *path = inside != NULL ? inside : *path;
    return mounted(*which);
}

static int free_slot(void)
{
    for (int slot = 0; slot < OPEN_FILE_CAPACITY; slot++) {
        if (!in_use[slot]) {
            return slot;
        }
    }
    return -1;
}

static FatFile *file_of(HalFile file)
{
    if (file.handle < 0 || file.handle >= OPEN_FILE_CAPACITY || !in_use[file.handle]) {
        return NULL;
    }
    return &files[file.handle];
}

bool hal_file_open(HalFile *file, const char *path)
{
    *file = (HalFile){.handle = -1, .size = 0};
    int slot = free_slot();
    int which = CARD_VOLUME;
    FatVolume *volume = slot < 0 ? NULL : volume_for(&path, &which);
    if (volume == NULL || !fat_open(volume, path, &files[slot])) {
        return false;
    }
    in_use[slot] = true;
    file_volume[slot] = (uint8_t)which;
    *file = (HalFile){.handle = slot, .size = files[slot].size};
    return true;
}

bool hal_file_read(HalFile file, uint32_t offset, void *buffer, uint32_t length)
{
    FatFile *open = file_of(file);
    return open != NULL &&
           fat_read(&volumes[file_volume[file.handle]], open, offset, buffer, length);
}

void hal_file_close(HalFile *file)
{
    if (file_of(*file) != NULL) {
        in_use[file->handle] = false;
    }
    file->handle = -1;
}

bool hal_file_write(const char *path, const void *bytes, uint32_t length)
{
    FatFile file;
    FatVolume *volume = mounted(CARD_VOLUME);
    if (volume == NULL || !fat_open(volume, path, &file)) {
        return false;
    }
    board_start_record_step(HAL_START_STEP_CARD_WRITE);
    bool written = fat_write(volume, &file, 0, bytes, length);
    board_start_record_step_done();
    return written;
}

bool hal_file_write_at(const char *path, uint32_t offset, const void *bytes, uint32_t length)
{
    FatFile file;
    FatVolume *volume = mounted(CARD_VOLUME);
    if (volume == NULL || !fat_open(volume, path, &file)) {
        return false;
    }
    board_start_record_step(HAL_START_STEP_CARD_WRITE);
    bool written = fat_write(volume, &file, offset, bytes, length);
    board_start_record_step_done();
    return written;
}

static BlockDevice card_device;

static bool read_and_beat(void *context, uint32_t lba, uint32_t count, void *buffer)
{
    board_stall_beat();
    return card_device.read(context, lba, count, buffer);
}

static HalReserveResult reserve_result(FatReserveResult result)
{
    switch (result) {
    case FAT_RESERVE_EXISTS:
        return HAL_RESERVE_EXISTS;
    case FAT_RESERVE_CREATED:
        return HAL_RESERVE_CREATED;
    case FAT_RESERVE_NO_SPACE:
        return HAL_RESERVE_NO_SPACE;
    case FAT_RESERVE_FAILED:
        return HAL_RESERVE_FAILED;
    }
    return HAL_RESERVE_FAILED;
}

static void stamp_from_clock(void)
{
    static bool stamped;
    HalTime time;
    if (stamped) {
        return;
    }
    stamped = true;
    if (hal_time_read(&time) && time.valid && time.year >= DOS_FIRST_YEAR) {
        fat_set_new_stamp((uint32_t)(time.year - DOS_FIRST_YEAR) << 25 |
                          (uint32_t)time.month << 21 | (uint32_t)time.day << 16 |
                          (uint32_t)time.hour << 11 | (uint32_t)time.minute << 5 |
                          time.second / 2u);
    }
}

static HalReserveResult change_card(FatReserveResult (*change)(FatVolume *, const char *, uint32_t),
                                    const char *path, uint32_t size)
{
    FatVolume *volume = mounted(CARD_VOLUME);
    if (volume == NULL) {
        return HAL_RESERVE_FAILED;
    }
    stamp_from_clock();
    card_device = volume->device;
    volume->device.read = read_and_beat;
    board_start_record_step(HAL_START_STEP_CARD_WRITE);
    FatReserveResult result = change(volume, path, size);
    board_start_record_step_done();
    volume->device = card_device;
    return reserve_result(result);
}

HalReserveResult hal_file_reserve(const char *path, uint32_t size)
{
    return change_card(fat_reserve, path, size);
}

HalReserveResult hal_file_grow(const char *path, uint32_t size)
{
    return change_card(fat_grow, path, size);
}

void storage_reset(void)
{
    mount_state[CARD_VOLUME] = MOUNT_NOT_TRIED;
    mount_state[INTERNAL_VOLUME] = MOUNT_NOT_TRIED;
    for (int slot = 0; slot < OPEN_FILE_CAPACITY; slot++) {
        in_use[slot] = false;
    }
    for (int slot = 0; slot < OPEN_DIR_CAPACITY; slot++) {
        dir_in_use[slot] = false;
    }
}

static int free_dir_slot(void)
{
    for (int slot = 0; slot < OPEN_DIR_CAPACITY; slot++) {
        if (!dir_in_use[slot]) {
            return slot;
        }
    }
    return -1;
}

bool hal_storage_card_ready(void)
{
    return mounted(CARD_VOLUME) != NULL;
}

uint64_t hal_storage_capacity_bytes(void)
{
    FatVolume *volume = mounted(CARD_VOLUME);
    if (volume == NULL) {
        return 0;
    }
    uint64_t sectors_per_cluster = UINT64_C(1) << volume->cluster_shift;
    return (uint64_t)volume->cluster_count * sectors_per_cluster * FAT_SECTOR_SIZE;
}

bool hal_dir_open(HalDir *dir, const char *path)
{
    dir->handle = -1;
    int slot = free_dir_slot();
    int which = CARD_VOLUME;
    FatVolume *volume = slot < 0 ? NULL : volume_for(&path, &which);
    if (volume == NULL || !fat_open_directory(volume, path, &dirs[slot])) {
        return false;
    }
    dir_in_use[slot] = true;
    dir_volume[slot] = (uint8_t)which;
    owes_internal[slot] = which == CARD_VOLUME && path[0] == '/' && path[1] == '\0';
    dir->handle = slot;
    return true;
}

static bool list_internal_folder(int slot)
{
    if (!owes_internal[slot]) {
        return false;
    }
    owes_internal[slot] = false;
    if (mounted(INTERNAL_VOLUME) == NULL) {
        return false;
    }
    listed.file.directory = true;
    listed.hidden = false;
    listed.modified = 0;
    for (size_t index = 0; index <= VOLUME_INTERNAL_NAME_LENGTH; index++) {
        listed.name[index] = VOLUME_INTERNAL_NAME[index];
    }
    return true;
}

bool hal_dir_next(HalDir *dir, HalDirEntry *entry)
{
    int slot = dir->handle;
    if (slot < 0 || slot >= OPEN_DIR_CAPACITY || !dir_in_use[slot] ||
        (!fat_next_entry(&volumes[dir_volume[slot]], &dirs[slot], &listed) &&
         !list_internal_folder(slot))) {
        return false;
    }
    entry->directory = listed.file.directory;
    entry->hidden = listed.hidden;
    entry->size = listed.file.directory ? 0 : listed.listed_size;
    entry->modified = listed.modified;
    for (size_t index = 0; index < sizeof entry->name; index++) {
        entry->name[index] = listed.name[index];
    }
    return true;
}

void hal_dir_close(HalDir *dir)
{
    if (dir->handle >= 0 && dir->handle < OPEN_DIR_CAPACITY) {
        dir_in_use[dir->handle] = false;
    }
    dir->handle = -1;
}
