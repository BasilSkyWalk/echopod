set(ECHO_TREMOR_DIR ${PROJECT_SOURCE_DIR}/third_party/tremor)
add_library(echo_tremor STATIC
    ${ECHO_TREMOR_DIR}/bitwise.c
    ${ECHO_TREMOR_DIR}/codebook.c
    ${ECHO_TREMOR_DIR}/dsp.c
    ${ECHO_TREMOR_DIR}/floor1.c
    ${ECHO_TREMOR_DIR}/floor_lookup.c
    ${ECHO_TREMOR_DIR}/info.c
    ${ECHO_TREMOR_DIR}/mapping0.c
    ${ECHO_TREMOR_DIR}/mdct.c
    ${ECHO_TREMOR_DIR}/res012.c
)
target_include_directories(echo_tremor SYSTEM PUBLIC ${ECHO_TREMOR_DIR})
target_compile_definitions(echo_tremor PUBLIC ECHO_NO_FLOOR0 ECHO_NO_HWFFT ECHO_HEAP_ALLOCA)
target_compile_options(echo_tremor PRIVATE -w)
set_target_properties(echo_tremor PROPERTIES C_EXTENSIONS ON)
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(echo_tremor PUBLIC _ARM_ASSEM_ ECHO_SSAT)
    target_compile_definitions(echo_tremor PRIVATE alloca=__builtin_alloca abs=__builtin_abs)
    target_compile_options(echo_tremor PRIVATE -O2 -Wa,-mimplicit-it=thumb)
elseif(WIN32)
    target_compile_definitions(echo_tremor PRIVATE
        BYTE_ORDER=__BYTE_ORDER__
        LITTLE_ENDIAN=__ORDER_LITTLE_ENDIAN__
        BIG_ENDIAN=__ORDER_BIG_ENDIAN__)
else()
    target_compile_definitions(echo_tremor PRIVATE HAVE_ALLOCA_H)
endif()

add_library(echo_vorbis STATIC vorbis_decoder.c)
target_include_directories(echo_vorbis PUBLIC include)
target_link_libraries(echo_vorbis PUBLIC echo_tremor PRIVATE echo_options)
