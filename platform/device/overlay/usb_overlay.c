#include "overlay.h"
#include "scrobbler_log.h"
#include "usb_session.h"

const UsbOverlayEntry USB_OVERLAY_ENTRY = {USB_OVERLAY_MAGIC, usb_storage_session, usb_dac_session,
                                           scrobbler_log_write};
