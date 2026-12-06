add_library(echo_ui STATIC
    backdrop.c
    box.c
    choice_screen.c
    cover_flow.c
    fade.c
    slide.c
    header.c
    icons.c
    label.c
    list_navigation.c
    list_view.c
    marquee.c
    menu_screen.c
    message_screen.c
    navigation.c
    screen.c
    screen_stack.c
    status_bar.c
    theme.c
    theme_package.c
    toast.c
)
target_include_directories(echo_ui PUBLIC include)
target_link_libraries(echo_ui
    PUBLIC echo_core echo_gfx
    PRIVATE echo_options echo_compact echo_lto
)
if(CMAKE_CROSSCOMPILING)
    set_source_files_properties(theme.c PROPERTIES COMPILE_DEFINITIONS ECHO_RESIDENT_TABLES)
    set_source_files_properties(theme_package.c PROPERTIES COMPILE_DEFINITIONS ECHO_STARTUP_SECTIONS)
endif()
