#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "device/image_crc.h"
#include "device/updater.h"

enum {
    IMAGE_SIZE = 0xD00004,
    FW_SIZE = 0xC94000,
    FW_END = 0xD00000,
    SLOT_SECTORS = FW_END / 512 + 16,
    SLOT_1 = 16,
    SLOT_2 = SLOT_1 + SLOT_SECTORS,
    STORAGE_SECTORS = SLOT_2 + SLOT_SECTORS,
    PAYLOAD_END = 0x5000,
    CODE_OFFSET = 0xD68,
    CODE_SIZE = PAYLOAD_END - CODE_OFFSET - 8
};

#define RESET_HANDLER 0x03050101u

static uint8_t *disk;
static uint8_t *image;
static uint32_t image_size;

static void put_le32(uint8_t *bytes, uint32_t value)
{
    for (int index = 0; index < 4; index++) {
        bytes[index] = (uint8_t)(value >> (8 * index));
    }
}

static uint8_t *neo_image(uint32_t size, uint32_t fw_size, uint32_t fw_end, bool echo_row)
{
    uint8_t *bytes = calloc(size, 1);
    put_le32(bytes + 0x1F4, fw_size);
    memcpy(bytes + 0x1F8, "RKnanoFW", 8);
    put_le32(bytes + 0x80, PAYLOAD_END);
    for (uint32_t index = CODE_OFFSET; index < PAYLOAD_END; index++) {
        bytes[index] = (uint8_t)(index * 7);
    }
    put_le32(bytes + 0x200, 0x03050000);
    put_le32(bytes + 0x204, 91);
    uint32_t rows[3][4] = {{0x03050B68, 0x03050000, CODE_SIZE, 0x03050B68 + CODE_SIZE},
                           {0x03004000, 8, 0x03004008, 0x100},
                           {0x03078CD0, 0x03079DCC, 4, 0}};
    for (int row = 0; row < (echo_row ? 3 : 2); row++) {
        for (int word = 0; word < 4; word++) {
            put_le32(bytes + 0x208 + 16 * row + 4 * word, rows[row][word]);
        }
    }
    put_le32(bytes + CODE_OFFSET, 0x03004000);
    put_le32(bytes + CODE_OFFSET + 4, RESET_HANDLER);
    put_le32(bytes + CODE_OFFSET + CODE_SIZE, 0x03004000);
    put_le32(bytes + CODE_OFFSET + CODE_SIZE + 4, RESET_HANDLER);
    memcpy(bytes + fw_size, bytes, 512);
    put_le32(bytes + fw_end, image_crc_update(0, bytes, fw_end));
    return bytes;
}

static bool disk_read(void *context, uint32_t lba, uint32_t count, void *buffer)
{
    (void)context;
    if (lba + count > STORAGE_SECTORS) {
        return false;
    }
    memcpy(buffer, disk + (size_t)lba * 512, (size_t)count * 512);
    return true;
}

static bool disk_write(void *context, uint32_t lba, uint32_t count, const void *buffer)
{
    (void)context;
    if (lba + count > STORAGE_SECTORS) {
        return false;
    }
    memcpy(disk + (size_t)lba * 512, buffer, (size_t)count * 512);
    return true;
}

static bool file_read(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    (void)context;
    if (offset > image_size || length > image_size - offset) {
        return false;
    }
    memcpy(buffer, image + offset, length);
    return true;
}

static UpdateCheck check_image(uint8_t *bytes, uint32_t size)
{
    static uint32_t scratch[UPDATER_SCRATCH_WORDS];
    updater_use_scratch(scratch);
    free(disk);
    free(image);
    disk = calloc(STORAGE_SECTORS, 512);
    image = bytes;
    image_size = size;
    UpdateStorage storage = {disk_read,    disk_write,       NULL, SLOT_1, SLOT_2,
                             SLOT_SECTORS, 2 * SLOT_SECTORS, false};
    UpdateFile file = {file_read, size, NULL};
    return updater_check(&file, &storage);
}

static void a_neo_image_is_accepted_and_installed(void)
{
    CHECK_EQUAL(UPDATE_VALID,
                check_image(neo_image(IMAGE_SIZE, FW_SIZE, FW_END, false), IMAGE_SIZE));
    UpdateStorage storage = {disk_read,    disk_write,       NULL, SLOT_1, SLOT_2,
                             SLOT_SECTORS, 2 * SLOT_SECTORS, false};
    UpdateFile file = {file_read, image_size, NULL};
    CHECK(updater_install(&file, &storage, (UpdateProgress){NULL, NULL}));
    CHECK(memcmp(disk + (size_t)SLOT_1 * 512, image, FW_END) == 0);
    CHECK(memcmp(disk + (size_t)SLOT_2 * 512, image, FW_END) == 0);
    CHECK_EQUAL(UPDATE_ALREADY_INSTALLED, updater_check(&file, &storage));
}

static void an_echo_mini_image_is_refused(void)
{
    CHECK_EQUAL(UPDATE_INVALID,
                check_image(neo_image(0x500004, 0x44C000, 0x500000, true), 0x500004));
    CHECK_EQUAL(UPDATE_REFUSED_SIZE, updater_refusal());
}

static void a_stock_sized_image_is_refused(void)
{
    CHECK_EQUAL(UPDATE_INVALID, check_image(calloc(0x2000004, 1), 0x2000004));
}

static void a_neo_image_with_an_echo_mini_row_is_refused(void)
{
    CHECK_EQUAL(UPDATE_INVALID,
                check_image(neo_image(IMAGE_SIZE, FW_SIZE, FW_END, true), IMAGE_SIZE));
    CHECK_EQUAL(UPDATE_REFUSED_LAYOUT, updater_refusal());
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_neo_image_is_accepted_and_installed),
        TEST_CASE(an_echo_mini_image_is_refused),
        TEST_CASE(a_stock_sized_image_is_refused),
        TEST_CASE(a_neo_image_with_an_echo_mini_row_is_refused),
    };
    int result = test_run_all(cases, TEST_CASE_COUNT(cases));
    free(disk);
    free(image);
    return result;
}
