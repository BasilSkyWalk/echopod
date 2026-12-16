add_library(echo_app STATIC
    app.c
    app_screens.c
    bluetooth_link.c
    browse_screen.c
    default_theme.c
    diagnostics_values.c
    diagnostics_rows.c
    $<IF:$<BOOL:${ECHO_RELEASE}>,diagnostics_menu_release.c,diagnostics_menu.c>
    frame_overlay.c
    interface_files.c
    home_art.c
    settings_screens.c
    theme_assets.c
    theme_store.c
    screens/bluetooth_screen.c
    screens/charge_screen.c
    screens/cover_flow_screen.c
    screens/date_time_screen.c
    screens/equalizer_screen.c
    screens/folders_screen.c
    screens/ipod_games.c
    screens/font_sample_screen.c
    screens/now_playing_screen.c
    screens/up_next_screen.c
    screens/stopwatch_screen.c
    screens/test_pattern_screen.c
)
target_include_directories(echo_app PRIVATE .)
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(echo_app PRIVATE ECHO_RESIDENT_TABLES ECHO_STARTUP_SECTIONS)
endif()
target_link_libraries(echo_app
    PUBLIC echo_engine echo_core echo_gfx echo_ui echo_fonts echo_library echo_playback echo_np_faces echo_settings echo_sound echo_hal
    PRIVATE echo_options echo_compact echo_lto
)
