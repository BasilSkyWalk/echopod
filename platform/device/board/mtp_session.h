#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "device/usb_device.h"
#include "hal/storage.h"
#include "library/library.h"

typedef struct MtpSession {
    Library library;
    HalFile library_file;
    HalFile object_file;
    bool session_open;
    bool data_pending;
    bool response_pending;
    bool handles_include_root;
    uint8_t data_kind;
    uint16_t operation;
    uint16_t response_code;
    uint32_t transaction;
    uint32_t command_count;
    uint32_t response_param;
    uint8_t response_param_count;
    uint32_t data_length;
    uint32_t data_offset;
    uint32_t data_track;
    uint32_t file_offset;
    uint8_t body[640];
    uint16_t body_length;
    uint8_t command[32];
    uint8_t command_length;
    uint64_t total_capacity;
} MtpSession;

bool mtp_session_open(MtpSession *mtp, uint64_t capacity);
void mtp_session_close(MtpSession *mtp);
void mtp_session_reset(MtpSession *mtp);
void mtp_session_receive(MtpSession *mtp, const uint8_t *bytes, uint32_t length);
bool mtp_session_next_in(MtpSession *mtp, uint8_t *bytes, uint32_t capacity, uint32_t *length);
UsbReply mtp_session_setup(MtpSession *mtp, UsbSetup setup);
UsbReply mtp_session_control_out(MtpSession *mtp, UsbSetup setup, const uint8_t *bytes,
                                 uint16_t length);
