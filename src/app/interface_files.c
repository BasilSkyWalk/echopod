#include "engine/card_files.h"
#include "theme_store.h"

const char THEME_STORE_PATH[] = "/.echo/theme.bin";

const CardFile INTERFACE_CARD_FILES[] = {
    {THEME_STORE_PATH, CARD_FILE_SMALL_BYTES},
};

const uint32_t INTERFACE_CARD_FILE_COUNT =
    sizeof INTERFACE_CARD_FILES / sizeof INTERFACE_CARD_FILES[0];
