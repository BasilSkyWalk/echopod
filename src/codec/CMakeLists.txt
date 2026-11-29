set(ECHO_QOA_DIR ${PROJECT_SOURCE_DIR}/third_party/qoa)
add_library(echo_qoa STATIC ${ECHO_QOA_DIR}/qoa_impl.c)
target_include_directories(echo_qoa SYSTEM PUBLIC ${ECHO_QOA_DIR})
target_compile_options(echo_qoa PRIVATE -w -fwrapv)
if(CMAKE_CROSSCOMPILING)
    target_compile_options(echo_qoa PRIVATE -O2)
    target_include_directories(echo_qoa SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/libmad_libc)
endif()

set(ECHO_CODEC_SOURCES
    alac.c
    flac.c
    flac_bits.c
    mp4.c
    ogg.c
    qoa.c
)
add_library(echo_codec STATIC ${ECHO_CODEC_SOURCES})
if(CMAKE_CROSSCOMPILING)
    set_source_files_properties(mp4.c ogg.c PROPERTIES COMPILE_OPTIONS -Os)
    target_compile_definitions(echo_codec PRIVATE ECHO_RESIDENT_TABLES)
endif()
target_include_directories(echo_codec PUBLIC include)
target_link_libraries(echo_codec
    PUBLIC echo_core
    PRIVATE echo_options echo_lto echo_qoa
)

if(CMAKE_CROSSCOMPILING)
    add_library(echo_codec_plain STATIC ${ECHO_CODEC_SOURCES})
    target_include_directories(echo_codec_plain PUBLIC include)
    target_link_libraries(echo_codec_plain
        PUBLIC echo_core_plain
        PRIVATE echo_options echo_qoa
    )
endif()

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
    ${ECHO_TREMOR_DIR}/misc.c
    ${ECHO_TREMOR_DIR}/res012.c
)
target_include_directories(echo_tremor SYSTEM PUBLIC ${ECHO_TREMOR_DIR})
target_compile_definitions(echo_tremor PUBLIC ECHO_NO_FLOOR0 ECHO_NO_HWFFT ECHO_HEAP_ALLOCA)
target_compile_options(echo_tremor PRIVATE -w)
set_target_properties(echo_tremor PROPERTIES C_EXTENSIONS ON)
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(echo_tremor PUBLIC _ARM_ASSEM_ ECHO_SSAT)
    target_compile_definitions(echo_tremor PRIVATE alloca=__builtin_alloca)
    target_compile_options(echo_tremor PRIVATE -O2 -Wa,-mimplicit-it=thumb)
    target_include_directories(echo_tremor SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/libmad_libc)
else()
    target_compile_definitions(echo_tremor PRIVATE HAVE_ALLOCA_H)
endif()

add_library(echo_vorbis STATIC vorbis.c)
target_include_directories(echo_vorbis PUBLIC include)
target_link_libraries(echo_vorbis PUBLIC echo_tremor PRIVATE echo_options)
if(CMAKE_CROSSCOMPILING)
    target_include_directories(echo_vorbis SYSTEM PRIVATE ${PROJECT_SOURCE_DIR}/third_party/libmad_libc)
endif()
