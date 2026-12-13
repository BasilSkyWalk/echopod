#include "engine/scrobbler_log.h"
#include "overlay.h"
#include "usb_session.h"

const UsbOverlayEntry USB_OVERLAY_ENTRY = {USB_OVERLAY_MAGIC, usb_storage_session, usb_dac_session,
                                           usb_mtp_session, scrobbler_log_write};
