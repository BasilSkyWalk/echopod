#include "engine/listen_stats.h"

#include "core/hash.h"
#include "core/wall_clock.h"
#include "engine/listen_history.h"
#include "hal/storage.h"

enum {
    SECONDS_PER_DAY = 86400,
    SECONDS_PER_HOUR = 3600,
    COUNT_MOST = 255,
    TEXTS = 3
};

static uint32_t hash_text(uint32_t hash, const char *text)
{
    uint32_t length = 0;
    while (length < LISTEN_STATS_TEXT_MOST && text[length] != '\0') {
        length++;
    }
    uint8_t end = 0;
    return hash_update(hash_update(hash, text, length), &end, 1);
}

uint32_t listen_stats_key(const char *artist, const char *album, const char *title)
{
    uint32_t hash = hash_text(hash_text(hash_text(HASH_START, artist), album), title);
    return hash != 0 ? hash : 1;
}

static void read_text(const Library *library, bool known, uint32_t offset, char *text)
{
    if (!known || !library_read_string(library, offset, text, HISTORY_NAME_BYTES)) {
        text[0] = '\0';
    }
}

uint32_t listen_stats_track_key(const Library *library, uint16_t track)
{
    LibraryTrack record;
    LibraryGroup group;
    LibraryAlbum album;
    char artist[HISTORY_NAME_BYTES];
    char album_title[HISTORY_NAME_BYTES];
    char title[HISTORY_NAME_BYTES];
    if (!library_read_track(library, track, &record)) {
        return 0;
    }
    read_text(library, library_read_group(library, LIBRARY_ARTISTS, record.artist, &group),
              group.name, artist);
    read_text(library, library_read_album(library, record.album, &album), album.title, album_title);
    read_text(library, true, record.title, title);
    return listen_stats_key(artist, album_title, title);
}

void listen_stats_begin(ListenStats *stats, ListenStat *entries, uint32_t capacity)
{
    *stats = (ListenStats){.entries = entries, .capacity = capacity};
}

static uint32_t position_of(const ListenStats *stats, uint32_t key)
{
    uint32_t low = 0;
    uint32_t high = stats->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (stats->entries[middle].key < key) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    return low;
}

static uint8_t one_more(uint8_t count)
{
    return count < COUNT_MOST ? (uint8_t)(count + 1) : count;
}

void listen_stats_add(ListenStats *stats, uint32_t key, bool timed, uint32_t local_seconds)
{
    uint32_t at = position_of(stats, key);
    bool found = at < stats->count && stats->entries[at].key == key;
    if (!found) {
        if (stats->count >= stats->capacity) {
            return;
        }
        __builtin_memmove(&stats->entries[at + 1], &stats->entries[at],
                          (stats->count - at) * sizeof stats->entries[0]);
        stats->entries[at] = (ListenStat){.key = key, .last_day = LISTEN_STATS_NO_DAY};
        stats->count++;
    }
    ListenStat *stat = &stats->entries[at];
    stat->plays = one_more(stat->plays);
    stats->plays++;
    if (!timed) {
        return;
    }
    uint16_t day = (uint16_t)(local_seconds / SECONDS_PER_DAY);
    uint32_t hour = local_seconds % SECONDS_PER_DAY / SECONDS_PER_HOUR;
    if (hour >= LISTEN_STATS_LATE_FROM_HOUR || hour < LISTEN_STATS_LATE_UNTIL_HOUR) {
        stat->late = one_more(stat->late);
    }
    stat->last_day = day > stat->last_day ? day : stat->last_day;
    stats->first_day =
        stats->first_day == LISTEN_STATS_NO_DAY || day < stats->first_day ? day : stats->first_day;
    stats->last_day = day > stats->last_day ? day : stats->last_day;
}

static bool slot_texts(const uint8_t *slot, const char **texts)
{
    uint32_t at = HISTORY_TEXT_AT;
    for (int index = 0; index < TEXTS; index++) {
        texts[index] = (const char *)slot + at;
        while (at < HISTORY_CHECK_AT && slot[at] != 0) {
            at++;
        }
        if (at >= HISTORY_CHECK_AT) {
            return false;
        }
        at++;
    }
    return true;
}

bool listen_stats_load(ListenStats *stats, void *memory, uint32_t bytes, uint8_t zone)
{
    uint8_t *slot = memory;
    uint32_t room = bytes > HISTORY_SLOT_BYTES ? bytes - HISTORY_SLOT_BYTES : 0;
    listen_stats_begin(stats, (ListenStat *)(void *)(slot + HISTORY_SLOT_BYTES),
                       room / (uint32_t)sizeof(ListenStat));
    HalFile file;
    if (memory == NULL || !hal_file_open(&file, LISTEN_HISTORY_PATH)) {
        return false;
    }
    uint32_t slots = file.size / HISTORY_SLOT_BYTES;
    for (uint32_t index = 0; index < slots; index++) {
        HistoryRecord record;
        const char *texts[TEXTS];
        if (!hal_file_read(file, index * HISTORY_SLOT_BYTES, slot, HISTORY_SLOT_BYTES) ||
            !listen_history_decode(slot, &record) || record.kind != HISTORY_PLAY ||
            !slot_texts(slot, texts)) {
            continue;
        }
        bool timed = record.unix_time != 0 && zone != WALL_CLOCK_ZONE_UNSET;
        uint32_t local = timed ? wall_clock_local_of_unix(record.unix_time, zone) : 0;
        listen_stats_add(stats, listen_stats_key(texts[0], texts[1], texts[2]), timed, local);
    }
    hal_file_close(&file);
    return true;
}

const ListenStat *listen_stats_find(const ListenStats *stats, uint32_t key)
{
    uint32_t at = position_of(stats, key);
    return at < stats->count && stats->entries[at].key == key ? &stats->entries[at] : NULL;
}

uint32_t listen_stats_days_covered(const ListenStats *stats)
{
    return stats->first_day == LISTEN_STATS_NO_DAY
               ? 0
               : (uint32_t)(stats->last_day - stats->first_day) + 1;
}

bool listen_stats_mostly_late(const ListenStat *stat)
{
    return stat != NULL && stat->plays > 0 && stat->late * 2 > stat->plays;
}
