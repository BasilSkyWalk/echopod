#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    APP_STARTUP_MAGIC = 0x50555453
};

struct EqualizerCurve;
struct EqualizerTextError;

typedef struct AppStartup {
    uint32_t magic;
    void (*start)(void);
    bool (*read_equalizer)(const char *name, struct EqualizerCurve *curve,
                           struct EqualizerTextError *error);
} AppStartup;

extern const AppStartup APP_STARTUP;

const AppStartup *app_startup_borrow(void);
void app_startup_return(void);
