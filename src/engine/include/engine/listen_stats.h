#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "library/library.h"

enum {
    LISTEN_STATS_LATE_FROM_HOUR = 22,
    LISTEN_STATS_LATE_UNTIL_HOUR = 4,
    LISTEN_STATS_TEXT_MOST = 140,
    LISTEN_STATS_NO_DAY = 0
};

typedef struct ListenStat {
    uint32_t key;
    uint16_t last_day;
    uint8_t plays;
    uint8_t late;
} ListenStat;

typedef struct ListenStats {
    ListenStat *entries;
    uint32_t count;
    uint32_t capacity;
    uint32_t plays;
    uint16_t first_day;
    uint16_t last_day;
} ListenStats;

uint32_t listen_stats_key(const char *artist, const char *album, const char *title);
uint32_t listen_stats_track_key(const Library *library, uint16_t track);
void listen_stats_begin(ListenStats *stats, ListenStat *entries, uint32_t capacity);
void listen_stats_add(ListenStats *stats, uint32_t key, bool timed, uint32_t local_seconds);
bool listen_stats_load(ListenStats *stats, void *memory, uint32_t bytes, uint8_t zone);
const ListenStat *listen_stats_find(const ListenStats *stats, uint32_t key);
uint32_t listen_stats_days_covered(const ListenStats *stats);
bool listen_stats_mostly_late(const ListenStat *stat);
