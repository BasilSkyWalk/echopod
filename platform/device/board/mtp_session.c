#include "mtp_session.h"

#include <stddef.h>
#include <string.h>

#include "core/utf8.h"
#include "hal/system.h"

enum {
    MTP_STORAGE_ID = 0x00010001,
    MTP_ROOT_HANDLE = 1,
    MTP_FIRST_TRACK_HANDLE = 2,
    MTP_CONTAINER_COMMAND = 1,
    MTP_CONTAINER_DATA = 2,
    MTP_CONTAINER_RESPONSE = 3,
    MTP_OK = 0x2001,
    MTP_GENERAL_ERROR = 0x2002,
    MTP_SESSION_NOT_OPEN = 0x2003,
    MTP_INVALID_STORAGE = 0x2008,
    MTP_INVALID_OBJECT = 0x2009,
    MTP_INVALID_PARAMETER = 0x201D,
    MTP_SESSION_ALREADY_OPEN = 0x201E,
    MTP_GET_DEVICE_INFO = 0x1001,
    MTP_OPEN_SESSION = 0x1002,
    MTP_CLOSE_SESSION = 0x1003,
    MTP_GET_STORAGE_IDS = 0x1004,
    MTP_GET_STORAGE_INFO = 0x1005,
    MTP_GET_NUM_OBJECTS = 0x1006,
    MTP_GET_OBJECT_HANDLES = 0x1007,
    MTP_GET_OBJECT_INFO = 0x1008,
    MTP_GET_OBJECT = 0x1009,
    MTP_GET_PARTIAL_OBJECT = 0x101B,
    MTP_FORMAT_WAV = 0x3008,
    MTP_FORMAT_MP3 = 0x3009,
    MTP_FORMAT_UNDEFINED_AUDIO = 0xB900,
    MTP_FORMAT_WMA = 0xB901,
    MTP_FORMAT_OGG = 0xB902,
    MTP_FORMAT_AAC = 0xB903,
    MTP_FORMAT_FLAC = 0xB906,
    MTP_FORMAT_ASSOCIATION = 0x3001,
    MTP_REQUEST_CANCEL = 0x64,
    MTP_REQUEST_RESET = 0x66,
    MTP_REQUEST_GET_DEVICE_STATUS = 0x67,
    MTP_INTERFACE_IN = 0xA1,
    MTP_INTERFACE_OUT = 0x21,
    MTP_TRACK_PATH_CAPACITY = HAL_NAME_CAPACITY,
    MTP_COMMAND_CAPACITY = 32,
    MTP_DATA_BUFFER = 0,
    MTP_DATA_HANDLES = 1,
    MTP_ALL_OBJECTS = 0
};

static const char LIBRARY_PATH[] = "/.echo/library.db";

static void put_u16(uint8_t *bytes, uint16_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *bytes, uint32_t value)
{
    put_u16(bytes, (uint16_t)value);
    put_u16(bytes + 2, (uint16_t)(value >> 16));
}

static void put_u64(uint8_t *bytes, uint64_t value)
{
    put_u32(bytes, (uint32_t)value);
    put_u32(bytes + 4, (uint32_t)(value >> 32));
}

static uint16_t get_u16(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | (uint16_t)bytes[1] << 8);
}

static uint32_t get_u32(const uint8_t *bytes)
{
    return (uint32_t)get_u16(bytes) | (uint32_t)get_u16(bytes + 2) << 16;
}

static bool library_read(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    MtpSession *mtp = context;
    return hal_file_read(mtp->library_file, offset, buffer, length);
}

static uint32_t track_count(const MtpSession *mtp)
{
    return library_count(&mtp->library, LIBRARY_TRACKS);
}

static bool track_path(const MtpSession *mtp, uint32_t index, char *path)
{
    LibraryTrack track;
    return library_read_track(&mtp->library, index, &track) &&
           library_read_string(&mtp->library, track.path, path, MTP_TRACK_PATH_CAPACITY);
}

static const char *base_name(const char *path)
{
    const char *name = path;
    for (const char *cursor = path; *cursor != '\0'; cursor++) {
        if (*cursor == '/' || *cursor == '\\') {
            name = cursor + 1;
        }
    }
    return name;
}

static uint16_t format_for_path(const char *path)
{
    const char *extension = path;
    for (const char *cursor = path; *cursor != '\0'; cursor++) {
        if (*cursor == '.') {
            extension = cursor + 1;
        }
    }
    size_t length = strlen(extension);
    if (length == 3 && (extension[0] == 'm' || extension[0] == 'M') &&
        (extension[1] == 'p' || extension[1] == 'P') && (extension[2] == '3')) {
        return MTP_FORMAT_MP3;
    }
    if (length == 3 && (extension[0] == 'w' || extension[0] == 'W') &&
        (extension[1] == 'a' || extension[1] == 'A') &&
        (extension[2] == 'v' || extension[2] == 'V')) {
        return MTP_FORMAT_WAV;
    }
    if (length == 3 && (extension[0] == 'o' || extension[0] == 'O') &&
        (extension[1] == 'g' || extension[1] == 'G') &&
        (extension[2] == 'g' || extension[2] == 'G')) {
        return MTP_FORMAT_OGG;
    }
    if (length == 4 && (extension[0] == 'f' || extension[0] == 'F') &&
        (extension[1] == 'l' || extension[1] == 'L') &&
        (extension[2] == 'a' || extension[2] == 'A') &&
        (extension[3] == 'c' || extension[3] == 'C')) {
        return MTP_FORMAT_FLAC;
    }
    if ((length == 3 && (extension[0] == 'm' || extension[0] == 'M') && (extension[1] == '4') &&
         (extension[2] == 'a' || extension[2] == 'A')) ||
        (length == 3 && (extension[0] == 'a' || extension[0] == 'A') &&
         (extension[1] == 'a' || extension[1] == 'A') &&
         (extension[2] == 'c' || extension[2] == 'C'))) {
        return MTP_FORMAT_AAC;
    }
    if (length == 3 && (extension[0] == 'w' || extension[0] == 'W') &&
        (extension[1] == 'm' || extension[1] == 'M') &&
        (extension[2] == 'a' || extension[2] == 'A')) {
        return MTP_FORMAT_WMA;
    }
    return MTP_FORMAT_UNDEFINED_AUDIO;
}

static void body_u16(MtpSession *mtp, uint16_t value)
{
    if (mtp->body_length + 2 <= sizeof mtp->body) {
        put_u16(mtp->body + mtp->body_length, value);
        mtp->body_length += 2;
    }
}

static void body_u32(MtpSession *mtp, uint32_t value)
{
    if (mtp->body_length + 4 <= sizeof mtp->body) {
        put_u32(mtp->body + mtp->body_length, value);
        mtp->body_length += 4;
    }
}

static void body_u64(MtpSession *mtp, uint64_t value)
{
    if (mtp->body_length + 8 <= sizeof mtp->body) {
        put_u64(mtp->body + mtp->body_length, value);
        mtp->body_length += 8;
    }
}

static void body_string(MtpSession *mtp, const char *text)
{
    uint8_t *count_byte;
    uint8_t count = 1;
    if (mtp->body_length + 1 > sizeof mtp->body) {
        return;
    }
    count_byte = mtp->body + mtp->body_length++;
    const char *cursor = text;
    while (*cursor != '\0' && count < 127) {
        uint32_t point = utf8_next(&cursor);
        if (point <= 0xFFFF) {
            body_u16(mtp, (uint16_t)point);
            count++;
        } else if (count < 126) {
            point -= 0x10000;
            body_u16(mtp, (uint16_t)(0xD800 | (point >> 10)));
            body_u16(mtp, (uint16_t)(0xDC00 | (point & 0x3FF)));
            count += 2;
        }
    }
    body_u16(mtp, 0);
    *count_byte = count;
}

static void begin_response(MtpSession *mtp, uint16_t code)
{
    mtp->response_code = code;
    mtp->response_param = 0;
    mtp->response_param_count = 0;
    mtp->response_pending = true;
    mtp->data_pending = false;
    mtp->data_kind = MTP_DATA_BUFFER;
    mtp->data_offset = 0;
    mtp->body_length = 0;
}

static void begin_data(MtpSession *mtp, uint16_t operation, uint32_t length)
{
    mtp->operation = operation;
    mtp->data_length = length;
    mtp->data_offset = 0;
    mtp->data_pending = true;
    mtp->data_kind = MTP_DATA_BUFFER;
    mtp->response_pending = true;
    mtp->response_code = MTP_OK;
    mtp->response_param = 0;
    mtp->response_param_count = 0;
}

static void make_device_info(MtpSession *mtp)
{
    static const uint16_t OPERATIONS[] = {
        MTP_GET_DEVICE_INFO,  MTP_OPEN_SESSION,      MTP_CLOSE_SESSION,      MTP_GET_STORAGE_IDS,
        MTP_GET_STORAGE_INFO, MTP_GET_NUM_OBJECTS,   MTP_GET_OBJECT_HANDLES, MTP_GET_OBJECT_INFO,
        MTP_GET_OBJECT,       MTP_GET_PARTIAL_OBJECT};
    body_u16(mtp, 100); /* StandardVersion */
    body_u32(mtp, 6);   /* MTP vendor extension */
    body_u16(mtp, 100);
    body_string(mtp, "microsoft.com: 1.0; android.com: 1.0");
    body_u16(mtp, 0); /* FunctionalMode */
    body_u32(mtp, sizeof OPERATIONS / sizeof OPERATIONS[0]);
    for (size_t index = 0; index < sizeof OPERATIONS / sizeof OPERATIONS[0]; index++) {
        body_u16(mtp, OPERATIONS[index]);
    }
    body_u32(mtp, 0); /* Events */
    body_u32(mtp, 0); /* Device properties */
    body_u32(mtp, 0); /* Capture formats */
    body_u32(mtp, 7); /* Playback formats */
    body_u16(mtp, MTP_FORMAT_MP3);
    body_u16(mtp, MTP_FORMAT_WAV);
    body_u16(mtp, MTP_FORMAT_WMA);
    body_u16(mtp, MTP_FORMAT_OGG);
    body_u16(mtp, MTP_FORMAT_AAC);
    body_u16(mtp, MTP_FORMAT_FLAC);
    body_u16(mtp, MTP_FORMAT_UNDEFINED_AUDIO);
    body_string(mtp, "EchoPod");
    body_string(mtp, "Echo Mini");
    body_string(mtp, "0.16.0");
    body_string(mtp, "ECHO-MINI");
    begin_data(mtp, MTP_GET_DEVICE_INFO, mtp->body_length);
}

static void make_storage_ids(MtpSession *mtp)
{
    body_u32(mtp, 1);
    body_u32(mtp, MTP_STORAGE_ID);
    begin_data(mtp, MTP_GET_STORAGE_IDS, mtp->body_length);
}

static void make_storage_info(MtpSession *mtp)
{
    body_u16(mtp, 3); /* Fixed RAM */
    body_u16(mtp, 2); /* Hierarchical filesystem */
    body_u16(mtp, 1); /* Read only */
    body_u64(mtp, mtp->total_capacity);
    body_u64(mtp, 0);
    body_u32(mtp, 0);
    body_string(mtp, "Music library");
    body_string(mtp, "ECHO MUSIC");
    begin_data(mtp, MTP_GET_STORAGE_INFO, mtp->body_length);
}

static void make_object_info(MtpSession *mtp, uint32_t handle)
{
    uint32_t size = 0;
    uint16_t format = MTP_FORMAT_ASSOCIATION;
    uint32_t parent = 0xFFFFFFFF;
    char path[MTP_TRACK_PATH_CAPACITY] = "Music";
    if (handle != MTP_ROOT_HANDLE) {
        if (handle < MTP_FIRST_TRACK_HANDLE ||
            !track_path(mtp, handle - MTP_FIRST_TRACK_HANDLE, path)) {
            begin_response(mtp, MTP_INVALID_OBJECT);
            return;
        }
        HalFile file;
        if (!hal_file_open(&file, path)) {
            begin_response(mtp, MTP_INVALID_OBJECT);
            return;
        }
        size = file.size;
        hal_file_close(&file);
        format = format_for_path(path);
        parent = MTP_ROOT_HANDLE;
    }
    body_u32(mtp, MTP_STORAGE_ID);
    body_u16(mtp, format);
    body_u16(mtp, 0); /* Not protected */
    body_u32(mtp, size);
    body_u16(mtp, 0); /* Thumbnail format */
    body_u32(mtp, 0); /* Thumbnail size */
    body_u32(mtp, 0); /* Thumbnail width */
    body_u32(mtp, 0); /* Thumbnail height */
    body_u32(mtp, 0); /* Image bit depth */
    body_u32(mtp, handle == MTP_ROOT_HANDLE ? 0 : parent);
    body_u16(mtp, handle == MTP_ROOT_HANDLE ? 1 : 0);
    body_u32(mtp, 0);
    body_u32(mtp, 0);
    body_string(mtp, handle == MTP_ROOT_HANDLE ? "Music" : base_name(path));
    body_string(mtp, ""); /* Created */
    body_string(mtp, ""); /* Modified */
    body_string(mtp, ""); /* Keywords */
    begin_data(mtp, MTP_GET_OBJECT_INFO, mtp->body_length);
}

static void begin_object_handles(MtpSession *mtp, uint16_t operation, bool include_root)
{
    uint32_t count = track_count(mtp);
    mtp->body_length = 0;
    mtp->data_length = 4 + (count + (include_root ? 1 : 0)) * 4;
    mtp->data_track = count;
    mtp->handles_include_root = include_root;
    mtp->data_kind = MTP_DATA_HANDLES;
    mtp->operation = operation;
    mtp->data_offset = 0;
    mtp->data_pending = true;
    mtp->response_pending = true;
    mtp->response_code = MTP_OK;
    mtp->response_param = 0;
}

static void command(MtpSession *mtp)
{
    const uint8_t *bytes = mtp->command;
    uint32_t length = mtp->command_length;
    mtp->command_length = 0;
    if (length >= 12) {
        mtp->transaction = get_u32(bytes + 8);
        mtp->command_count++;
    }
    if (length < 12 || get_u32(bytes) != length || get_u16(bytes + 4) != MTP_CONTAINER_COMMAND) {
        begin_response(mtp, MTP_GENERAL_ERROR);
        return;
    }
    uint16_t operation = get_u16(bytes + 6);
    uint32_t transaction = get_u32(bytes + 8);
    uint32_t first = length >= 16 ? get_u32(bytes + 12) : 0;
    mtp->transaction = transaction;
    mtp->operation = operation;
    if (operation == MTP_GET_DEVICE_INFO) {
        make_device_info(mtp);
    } else if (operation == MTP_OPEN_SESSION) {
        if (mtp->session_open) {
            begin_response(mtp, MTP_SESSION_ALREADY_OPEN);
        } else if (first == 0) {
            begin_response(mtp, MTP_INVALID_PARAMETER);
        } else {
            mtp->session_open = true;
            begin_response(mtp, MTP_OK);
        }
    } else if (operation == MTP_CLOSE_SESSION) {
        mtp->session_open = false;
        begin_response(mtp, MTP_OK);
    } else if (!mtp->session_open) {
        begin_response(mtp, MTP_SESSION_NOT_OPEN);
    } else if (operation == MTP_GET_STORAGE_IDS) {
        make_storage_ids(mtp);
    } else if (operation == MTP_GET_STORAGE_INFO) {
        if (first != MTP_STORAGE_ID) {
            begin_response(mtp, MTP_INVALID_STORAGE);
        } else {
            make_storage_info(mtp);
        }
    } else if (operation == MTP_GET_NUM_OBJECTS) {
        uint32_t parent = length >= 24 ? get_u32(bytes + 20) : 0xFFFFFFFF;
        if (first != MTP_STORAGE_ID) {
            begin_response(mtp, MTP_INVALID_STORAGE);
        } else {
            begin_response(mtp, MTP_OK);
            mtp->response_param = parent == 0xFFFFFFFF        ? 1
                                  : parent == MTP_ROOT_HANDLE ? track_count(mtp)
                                  : parent == MTP_ALL_OBJECTS ? track_count(mtp) + 1
                                                              : 0;
            mtp->response_param_count = 1;
        }
    } else if (operation == MTP_GET_OBJECT_HANDLES) {
        uint32_t parent = length >= 24 ? get_u32(bytes + 20) : 0xFFFFFFFF;
        if (first != MTP_STORAGE_ID) {
            begin_response(mtp, MTP_INVALID_STORAGE);
        } else if (parent == 0xFFFFFFFF) {
            mtp->body_length = 0;
            body_u32(mtp, 1);
            body_u32(mtp, MTP_ROOT_HANDLE);
            begin_data(mtp, operation, mtp->body_length);
        } else if (parent == MTP_ROOT_HANDLE || parent == MTP_ALL_OBJECTS) {
            begin_object_handles(mtp, operation, parent == MTP_ALL_OBJECTS);
        } else {
            begin_response(mtp, MTP_INVALID_OBJECT);
        }
    } else if (operation == MTP_GET_OBJECT_INFO) {
        make_object_info(mtp, first);
    } else if (operation == MTP_GET_OBJECT) {
        char path[MTP_TRACK_PATH_CAPACITY];
        if (first < MTP_FIRST_TRACK_HANDLE ||
            !track_path(mtp, first - MTP_FIRST_TRACK_HANDLE, path) ||
            !hal_file_open(&mtp->object_file, path)) {
            begin_response(mtp, MTP_INVALID_OBJECT);
        } else {
            mtp->data_track = first;
            mtp->file_offset = 0;
            begin_data(mtp, operation, mtp->object_file.size);
        }
    } else if (operation == MTP_GET_PARTIAL_OBJECT) {
        uint32_t offset = length >= 24 ? get_u32(bytes + 16) : 0;
        uint32_t requested = length >= 24 ? get_u32(bytes + 20) : 0;
        char path[MTP_TRACK_PATH_CAPACITY];
        if (length < 24) {
            begin_response(mtp, MTP_INVALID_PARAMETER);
        } else if (first < MTP_FIRST_TRACK_HANDLE ||
                   !track_path(mtp, first - MTP_FIRST_TRACK_HANDLE, path) ||
                   !hal_file_open(&mtp->object_file, path)) {
            begin_response(mtp, MTP_INVALID_OBJECT);
        } else if (offset > mtp->object_file.size) {
            hal_file_close(&mtp->object_file);
            mtp->object_file.handle = -1;
            begin_response(mtp, MTP_INVALID_PARAMETER);
        } else {
            uint32_t available = mtp->object_file.size - offset;
            uint32_t count = requested < available ? requested : available;
            mtp->data_track = first;
            mtp->file_offset = offset;
            begin_data(mtp, operation, count);
            mtp->response_param = count;
            mtp->response_param_count = 1;
        }
    } else {
        begin_response(mtp, MTP_GENERAL_ERROR);
    }
}

bool mtp_session_open(MtpSession *mtp, uint64_t capacity)
{
    *mtp = (MtpSession){0};
    mtp->library_file.handle = -1;
    mtp->object_file.handle = -1;
    mtp->total_capacity = capacity;
    if (!hal_file_open(&mtp->library_file, LIBRARY_PATH)) {
        return false;
    }
    ByteSource source = {.read = library_read, .context = mtp};
    if (library_open(&mtp->library, source, mtp->library_file.size) != LIBRARY_OK) {
        hal_file_close(&mtp->library_file);
        return false;
    }
    return true;
}

void mtp_session_close(MtpSession *mtp)
{
    if (mtp->object_file.handle >= 0) {
        hal_file_close(&mtp->object_file);
    }
    if (mtp->library_file.handle >= 0) {
        hal_file_close(&mtp->library_file);
    }
    *mtp = (MtpSession){.object_file.handle = -1, .library_file.handle = -1};
}

void mtp_session_reset(MtpSession *mtp)
{
    if (mtp->object_file.handle >= 0) {
        hal_file_close(&mtp->object_file);
        mtp->object_file.handle = -1;
    }
    mtp->session_open = false;
    mtp->data_pending = false;
    mtp->response_pending = false;
    mtp->command_length = 0;
}

void mtp_session_receive(MtpSession *mtp, const uint8_t *bytes, uint32_t length)
{
    if (mtp->command_length != 0 || length < 12 || length > MTP_COMMAND_CAPACITY) {
        mtp->command_length = 0;
        begin_response(mtp, MTP_GENERAL_ERROR);
        return;
    }
    for (uint32_t index = 0; index < length; index++) {
        mtp->command[index] = bytes[index];
    }
    mtp->command_length = (uint8_t)length;
    command(mtp);
}

static uint8_t response_byte(const MtpSession *mtp, uint32_t offset)
{
    if (offset < 4) {
        uint32_t size = 12 + 4 * mtp->response_param_count;
        return (uint8_t)(size >> (offset * 8));
    }
    if (offset < 6) {
        return (uint8_t)(MTP_CONTAINER_RESPONSE >> ((offset - 4) * 8));
    }
    if (offset < 8) {
        return (uint8_t)(mtp->response_code >> ((offset - 6) * 8));
    }
    if (offset < 12) {
        return (uint8_t)(mtp->transaction >> ((offset - 8) * 8));
    }
    return (uint8_t)(mtp->response_param >> ((offset - 12) * 8));
}

static uint8_t data_byte(const MtpSession *mtp, uint32_t offset)
{
    if (offset < 4) {
        uint32_t total = mtp->data_length + 12;
        return (uint8_t)(total >> (offset * 8));
    }
    if (offset < 6) {
        return (uint8_t)(MTP_CONTAINER_DATA >> ((offset - 4) * 8));
    }
    if (offset < 8) {
        return (uint8_t)(mtp->operation >> ((offset - 6) * 8));
    }
    if (offset < 12) {
        return (uint8_t)(mtp->transaction >> ((offset - 8) * 8));
    }
    uint32_t body_offset = offset - 12;
    if (mtp->data_kind == MTP_DATA_HANDLES) {
        if (body_offset < 4) {
            uint32_t count = mtp->data_track + (mtp->handles_include_root ? 1 : 0);
            return (uint8_t)(count >> (body_offset * 8));
        }
        uint32_t ordinal = (body_offset - 4) / 4;
        uint32_t handle =
            mtp->handles_include_root && ordinal == 0
                ? MTP_ROOT_HANDLE
                : MTP_FIRST_TRACK_HANDLE + ordinal - (mtp->handles_include_root ? 1 : 0);
        return (uint8_t)(handle >> (((body_offset - 4) % 4) * 8));
    }
    return body_offset < mtp->body_length ? mtp->body[body_offset] : 0;
}

bool mtp_session_next_in(MtpSession *mtp, uint8_t *bytes, uint32_t capacity, uint32_t *length)
{
    *length = 0;
    if (mtp->data_pending) {
        uint32_t total = mtp->data_length + 12;
        uint32_t left = total - mtp->data_offset;
        uint32_t chunk = left < capacity ? left : capacity;
        bool file_data =
            mtp->operation == MTP_GET_OBJECT || mtp->operation == MTP_GET_PARTIAL_OBJECT;
        if (file_data && mtp->data_offset + chunk > 12) {
            uint32_t header_left = mtp->data_offset < 12 ? 12 - mtp->data_offset : 0;
            for (uint32_t index = 0; index < header_left; index++) {
                bytes[index] = data_byte(mtp, mtp->data_offset + index);
            }
            uint32_t file_offset =
                mtp->file_offset +
                (mtp->data_offset + header_left > 12 ? mtp->data_offset + header_left - 12 : 0);
            uint32_t file_bytes = chunk - header_left;
            if (file_bytes > 0 &&
                !hal_file_read(mtp->object_file, file_offset, bytes + header_left, file_bytes)) {
                mtp_session_reset(mtp);
                begin_response(mtp, MTP_GENERAL_ERROR);
                return false;
            }
        } else {
            for (uint32_t index = 0; index < chunk; index++) {
                bytes[index] = data_byte(mtp, mtp->data_offset + index);
            }
        }
        mtp->data_offset += chunk;
        *length = chunk;
        if (mtp->data_offset == total) {
            mtp->data_pending = false;
            if (file_data && mtp->object_file.handle >= 0) {
                hal_file_close(&mtp->object_file);
                mtp->object_file.handle = -1;
            }
        }
        return chunk != 0;
    }
    if (mtp->response_pending) {
        uint32_t size = 12 + 4 * mtp->response_param_count;
        for (uint32_t index = 0; index < size; index++) {
            bytes[index] = response_byte(mtp, index);
        }
        mtp->response_pending = false;
        *length = size;
        return true;
    }
    return false;
}

UsbReply mtp_session_setup(MtpSession *mtp, UsbSetup setup)
{
    static uint8_t device_status[4] = {4, 0, (uint8_t)MTP_OK, (uint8_t)(MTP_OK >> 8)};
    if (setup.request_type == MTP_INTERFACE_IN && setup.request == MTP_REQUEST_GET_DEVICE_STATUS) {
        uint16_t length = setup.length < sizeof device_status ? setup.length : sizeof device_status;
        return (UsbReply){USB_REPLY_DATA, device_status, length, USB_ACTION_NONE, 0};
    }
    if (setup.request_type == MTP_INTERFACE_OUT && setup.request == MTP_REQUEST_RESET) {
        mtp_session_reset(mtp);
        return (UsbReply){USB_REPLY_STATUS, NULL, 0, USB_ACTION_NONE, 0};
    }
    if (setup.request_type == MTP_INTERFACE_OUT && setup.request == MTP_REQUEST_CANCEL &&
        setup.length == 6) {
        return (UsbReply){USB_REPLY_RECEIVE, NULL, 0, USB_ACTION_NONE, 0};
    }
    return (UsbReply){USB_REPLY_STALL, NULL, 0, USB_ACTION_NONE, 0};
}

UsbReply mtp_session_control_out(MtpSession *mtp, UsbSetup setup, const uint8_t *bytes,
                                 uint16_t length)
{
    (void)bytes;
    if (setup.request == MTP_REQUEST_CANCEL && length == 6) {
        mtp_session_reset(mtp);
        return (UsbReply){USB_REPLY_STATUS, NULL, 0, USB_ACTION_NONE, 0};
    }
    return (UsbReply){USB_REPLY_STALL, NULL, 0, USB_ACTION_NONE, 0};
}
