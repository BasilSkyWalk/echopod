add_library(echo_engine STATIC
    album_color_pick.c
    album_colors.c
    bluetooth_store.c
    card_files.c
    clock_store.c
    cover_cache.c
    equalizer_files.c
    equalizer_store.c
    favorites_store.c
    folders_store.c
    library_rescan.c
    library_store.c
    listen_history.c
    listen_stats.c
    music_check.c
    player.c
    $<$<NOT:$<BOOL:${CMAKE_CROSSCOMPILING}>>:scrobbler_log.c>
    settings_store.c
    spoken_store.c
    update_record.c
)
target_include_directories(echo_engine PUBLIC include)
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(echo_engine PRIVATE ECHO_RESIDENT_TABLES ECHO_STARTUP_SECTIONS)
endif()
target_link_libraries(echo_engine
    PUBLIC echo_core echo_gfx echo_ui echo_library echo_playback echo_settings echo_sound echo_hal
    PRIVATE echo_options echo_compact echo_lto
)
