set(ECHO_CORE_SOURCES
    deadline.c
    draw_profile.c
    format.c
    frame_stats.c
    hash.c
    i18n.c
    key_tracker.c
    low_battery.c
    permutation.c
    power_policy.c
    random.c
    string_builder.c
    utf8.c
    volume_path.c
    wall_clock.c
    wheel_speed.c
)
add_library(echo_core STATIC ${ECHO_CORE_SOURCES})
target_include_directories(echo_core PUBLIC include)
target_link_libraries(echo_core PRIVATE echo_options echo_lto)
if(NOT CMAKE_CROSSCOMPILING)
    target_compile_definitions(echo_core PRIVATE ECHO_BUILTIN_ENGLISH)
endif()
set_source_files_properties(i18n.c string_builder.c format.c key_tracker.c low_battery.c permutation.c power_policy.c wall_clock.c PROPERTIES COMPILE_OPTIONS "$<$<BOOL:${CMAKE_CROSSCOMPILING}>:-Os>")

if(CMAKE_CROSSCOMPILING)
    add_library(echo_core_plain STATIC ${ECHO_CORE_SOURCES})
    target_include_directories(echo_core_plain PUBLIC include)
    target_link_libraries(echo_core_plain PRIVATE echo_options)
endif()
