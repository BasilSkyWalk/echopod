#include <string.h>

#include "check.h"
#include "engine/listen_history.h"
#include "engine/listen_stats.h"
#include "engine/player.h"
#include "fake_hal.h"
#include "fixture_library.h"
#include "hal/storage.h"

enum {
    BACK_IN_BLACK = 0,
    SEED = 7,
    RING_SLOTS = 16,
    SECOND_MS = 1000,
    SONG_MS = 60000,
    DAY = 86400,
    HOUR = 3600,
    ENTRIES = 8
};

static FixtureLibrary fixture;
static Library *library;
static Player player;
static ListenHistory history;
static uint8_t ring[RING_SLOTS * HISTORY_SLOT_BYTES];
static uint8_t memory[HISTORY_SLOT_BYTES + ENTRIES * sizeof(ListenStat)];
static uint32_t now_ms;

static void follow(void)
{
    PlayerStatus status = player_status(&player);
    listen_history_follow(&history, library, &status, now_ms);
}

static void wait(uint32_t milliseconds)
{
    now_ms += milliseconds;
    fake_hal_audio_set_position(player_status(&player).position_ms + milliseconds);
    player_update(&player, now_ms);
    follow();
}

static void a_played_song_is_found_by_its_key(void)
{
    fake_hal_reset();
    memset(ring, 0, sizeof ring);
    fake_hal_add_file(LISTEN_HISTORY_PATH, ring, sizeof ring);
    history = (ListenHistory){.open = false};
    library = fixture_library_open(&fixture);
    player_init(&player, library);
    now_ms = 5000;
    BrowseQuery album = {.kind = BROWSE_ALBUM_TRACKS,
                         .group = LIBRARY_ARTISTS,
                         .subject = BACK_IN_BLACK,
                         .artist = LIBRARY_NONE};
    CHECK(player_play_list(&player, album, 0, SEED));
    follow();
    uint16_t played = (uint16_t)player_status(&player).track;
    wait(5 * SECOND_MS);
    listen_history_close(&history, now_ms);
    ListenStats stats;
    CHECK(listen_stats_load(&stats, memory, sizeof memory, 0));
    CHECK_EQUAL(1, stats.count);
    CHECK_EQUAL(1, stats.plays);
    const ListenStat *stat = listen_stats_find(&stats, listen_stats_track_key(library, played));
    CHECK(stat != NULL);
    CHECK_EQUAL(1, stat->plays);
    CHECK_EQUAL(LISTEN_STATS_NO_DAY, stat->last_day);
    uint16_t other = played == 0 ? 1 : 0;
    CHECK(listen_stats_find(&stats, listen_stats_track_key(library, other)) == NULL);
}

static void plays_are_counted_by_day_and_hour(void)
{
    ListenStat entries[ENTRIES];
    ListenStats stats;
    listen_stats_begin(&stats, entries, ENTRIES);
    uint32_t key = listen_stats_key("Artist", "Album", "Song");
    listen_stats_add(&stats, key, true, 20000 * DAY + 23 * HOUR);
    listen_stats_add(&stats, key, true, 20010 * DAY + 2 * HOUR);
    listen_stats_add(&stats, key, true, 20005 * DAY + 14 * HOUR);
    const ListenStat *stat = listen_stats_find(&stats, key);
    CHECK(stat != NULL);
    CHECK_EQUAL(3, stat->plays);
    CHECK_EQUAL(2, stat->late);
    CHECK_EQUAL(20010, stat->last_day);
    CHECK(listen_stats_mostly_late(stat));
    CHECK_EQUAL(11, listen_stats_days_covered(&stats));
    listen_stats_add(&stats, key, true, 20011 * DAY + 12 * HOUR);
    CHECK(!listen_stats_mostly_late(listen_stats_find(&stats, key)));
}

static void keys_stay_sorted_and_the_table_stops_when_full(void)
{
    ListenStat entries[3];
    ListenStats stats;
    listen_stats_begin(&stats, entries, 3);
    listen_stats_add(&stats, 50, false, 0);
    listen_stats_add(&stats, 10, false, 0);
    listen_stats_add(&stats, 30, false, 0);
    listen_stats_add(&stats, 20, false, 0);
    listen_stats_add(&stats, 10, false, 0);
    CHECK_EQUAL(3, stats.count);
    CHECK_EQUAL(10, entries[0].key);
    CHECK_EQUAL(30, entries[1].key);
    CHECK_EQUAL(50, entries[2].key);
    CHECK_EQUAL(2, listen_stats_find(&stats, 10)->plays);
    CHECK(listen_stats_find(&stats, 20) == NULL);
    CHECK_EQUAL(0, listen_stats_days_covered(&stats));
}

static void names_decide_the_key(void)
{
    CHECK_EQUAL(listen_stats_key("A", "B", "C"), listen_stats_key("A", "B", "C"));
    CHECK(listen_stats_key("A", "B", "C") != listen_stats_key("A", "BC", ""));
    CHECK(listen_stats_key("A", "B", "C") != listen_stats_key("B", "A", "C"));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_played_song_is_found_by_its_key),
        TEST_CASE(plays_are_counted_by_day_and_hour),
        TEST_CASE(keys_stay_sorted_and_the_table_stops_when_full),
        TEST_CASE(names_decide_the_key),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
