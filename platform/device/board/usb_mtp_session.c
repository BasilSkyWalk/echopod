#include "usb_session.h"

#include "app/app.h"
#include "board.h"
#include "device/usb_fallback.h"
#include "device/vbus_debounce.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/input.h"
#include "hal/system.h"
#include "mtp_session.h"
#include "sd.h"
#include "usb.h"

enum {
    SERIAL_DIGITS = 8,
    HOST_TIMEOUT_MS = 3000,
    SCREEN_DARK_MS = 30000
};

static UsbPort port;
static MtpSession mtp;
static VbusDebounce vbus;
static UsbFallback fallback;
static bool screen_dark;
static uint32_t screen_used_ms;

static void dim_when_idle(void)
{
    HalKeyTransition transition;
    bool pressed = false;
    while (hal_input_next_transition(&transition)) {
        pressed = pressed || transition.pressed;
    }
    if (pressed) {
        screen_used_ms = hal_clock_milliseconds();
        if (screen_dark) {
            screen_dark = false;
            hal_display_set_power(true);
        }
    } else if (!screen_dark && hal_clock_milliseconds() - screen_used_ms >= SCREEN_DARK_MS) {
        screen_dark = true;
        hal_display_set_power(false);
    }
}

static void serial_text(uint32_t serial, char *text)
{
    static const char DIGITS[] = "0123456789ABCDEF";
    for (int index = 0; index < SERIAL_DIGITS; index++) {
        text[index] = DIGITS[(serial >> (28 - 4 * index)) & 0xFu];
    }
    text[SERIAL_DIGITS] = '\0';
}

static bool prepare_mtp(UsbShared *shared)
{
    BlockDevice card;
    if (!sd_prepare(&card)) {
        return false;
    }
    char serial[SERIAL_DIGITS + 1];
    serial_text(shared->internal.serial, serial);
    port = (UsbPort){.link = shared->link, .mtp = &mtp, .bulk_packet = USB_PACKET_SIZE};
    usb_device_init(&port.device, serial, 0);
    usb_device_set_mtp(&port.device, true);
    usb_device_allow_high_speed(&port.device, port.link.high_speed_allowed);
    uint64_t capacity =
        (uint64_t)shared->internal.layout.volume_sectors * 512 + (uint64_t)sd_sector_count() * 512;
    return mtp_session_open(&mtp, capacity);
}

UsbStorageOutcome usb_mtp_session(UsbShared *shared)
{
    app_show_notice("USB", "MTP music library");
    screen_dark = false;
    screen_used_ms = hal_clock_milliseconds();
    usb_silence_audio();
    vbus_debounce_start(&vbus);
    bool prepared = prepare_mtp(shared);
    bool host_seen = false;
    bool unplugged = false;
    fallback = (UsbFallback){0};
    if (prepared && usb_wait_for_host(&port, HOST_TIMEOUT_MS)) {
        host_seen = true;
        usb_fallback_start(&fallback, port.link.high_speed_allowed, hal_clock_milliseconds());
        app_show_notice("USB", "Music library connected");
        while (vbus_debounce_present(&vbus, usb_vbus_present(), hal_clock_milliseconds())) {
            usb_poll(&port);
            board_display_service();
            dim_when_idle();
            if (usb_fallback_due(&fallback, port.configured && mtp.command_count >= 2,
                                 hal_clock_milliseconds())) {
                shared->high_speed_failed = true;
                shared->link.high_speed_allowed = false;
                port.link.high_speed_allowed = false;
                port.configured = false;
                port.in_busy = false;
                usb_device_allow_high_speed(&port.device, false);
                mtp_session_reset(&mtp);
                (void)usb_port_connect(&port);
            }
        }
        unplugged = true;
    }
    usb_session_stop_listening();
    if (prepared) {
        mtp_session_close(&mtp);
    }
    shared->last_session = (HalUsbLast){
        .end = host_seen ? HAL_USB_END_UNPLUGGED : HAL_USB_END_NO_HOST,
        .host_resets = port.configured_resets,
        .vbus_dips = vbus.dips,
        .fell_back = fallback.fired,
        .full_speed = port.device.speed == USB_SPEED_FULL,
    };
    return (UsbStorageOutcome){.cable_back = unplugged && usb_vbus_present(),
                               .card_changed = false};
}
