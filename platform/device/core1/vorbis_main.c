#include <stddef.h>
#include <stdint.h>

#include "codec/ogg.h"
#include "core1_region.h"
#include "core1_ticks.h"
#include "device/core1_control.h"
#include "device/core1_vorbis.h"
#include "registers.h"
#include "vorbis/vorbis_decoder.h"
#include "vorbis_heap.h"

enum {
    PACKET_BYTES = 8192,
    BSS_HEAP_BYTES = 0x6000,
    HEADERS_ROOM = CORE1_VORBIS_HEADERS_BYTES - sizeof(Core1VorbisHeaders)
};

typedef struct Core1Vorbis {
    VorbisDecoder decoder;
    OggReader reader;
    const bool *starved;
    bool ready;
    bool ended;
} Core1Vorbis;

void core1_main(void);

extern uint8_t core1_heap_start[];
extern uint8_t core1_heap_end[];

static uint8_t packet[PACKET_BYTES] __attribute__((section(".core1_big"), aligned(4)));
static int16_t output[CORE1_VORBIS_BLOCK * FLAC_MAX_CHANNELS]
    __attribute__((section(".core1_big"), aligned(4)));
static uint8_t bss_heap[BSS_HEAP_BYTES] __attribute__((aligned(8)));
static Core1Vorbis vorbis;
static Core1Stream stream;

static void reset_heap(void)
{
    static bool arenas_added;
    if (!arenas_added) {
        vorbis_heap_add(core1_heap_start, (uint32_t)(core1_heap_end - core1_heap_start));
        vorbis_heap_add(bss_heap, sizeof bss_heap);
        vorbis_heap_add((void *)(uintptr_t)CORE1_VORBIS_HEAP, CORE1_VORBIS_HEAP_BYTES);
        arenas_added = true;
    }
    vorbis_heap_reset();
}

static void start_vorbis(void *context, FlacInput input, FlacInfo info, uint32_t first_sample,
                         const bool *starved)
{
    Core1Vorbis *state = context;
    const Core1VorbisHeaders *headers = (const Core1VorbisHeaders *)(uintptr_t)CORE1_VORBIS_HEADERS;
    (void)info;
    state->starved = starved;
    state->ended = false;
    state->decoder = (VorbisDecoder){0};
    reset_heap();
    state->ready = headers->magic == CORE1_VORBIS_MAGIC &&
                   headers->info.setup_bytes <= HEADERS_ROOM &&
                   vorbis_decoder_open(&state->decoder, headers->info.identification,
                                       OGG_VORBIS_IDENTIFICATION_BYTES, headers->setup,
                                       headers->info.setup_bytes);
    if (state->ready) {
        vorbis_decoder_restart(&state->decoder, first_sample == 0);
    }
    ogg_reader_start(&state->reader, input, 0, 0, packet, PACKET_BYTES);
    ogg_reader_follow_first(&state->reader);
    ogg_reader_raw(&state->reader);
}

static Core1DecodeResult fill_block(Core1Vorbis *state, Core1Block *block, uint32_t frames,
                                    uint32_t first)
{
    uint32_t channels = state->decoder.channels;
    for (uint32_t channel = 0; channel < FLAC_MAX_CHANNELS; channel++) {
        block->narrow[channel] = output + (channel < channels ? channel : 0);
        block->channels[channel] = NULL;
    }
    block->stride = channels;
    block->first_sample = first;
    block->samples = frames;
    block->position = state->reader.position;
    return CORE1_DECODED;
}

static Core1DecodeResult decode_vorbis(void *context, Core1Block *block)
{
    Core1Vorbis *state = context;
    if (!state->ready) {
        return CORE1_FAILED;
    }
    for (;;) {
        uint32_t first = 0;
        uint32_t frames = vorbis_decoder_read(&state->decoder, output, CORE1_VORBIS_BLOCK, &first);
        if (frames > 0) {
            return fill_block(state, block, frames, first);
        }
        if (state->ended) {
            return CORE1_FINISHED;
        }
        OggPacket next;
        switch (ogg_reader_next(&state->reader, &next)) {
        case OGG_PACKET:
            break;
        case OGG_END:
            return CORE1_FINISHED;
        case OGG_MISSING:
            return *state->starved ? CORE1_STARVED : CORE1_FAILED;
        case OGG_BAD:
            return CORE1_FAILED;
        }
        state->ended = next.end_of_stream;
        if (vorbis_decoder_feed(&state->decoder, next.data, next.length, next.granule,
                                next.end_of_stream) == VORBIS_FAILED) {
            return CORE1_FAILED;
        }
    }
}

void core1_main(void)
{
    register_write(CORE1_SHARED_READY, CORE1_READY_MAGIC);
    __asm__ volatile("dsb" ::: "memory");
    register_write(CORE1_MAILBOX_B2A_COMMAND, CORE1_READY_COMMAND);
    register_write(CORE1_MAILBOX_B2A_DATA, 0);
    if (register_read(CORE1_SHARED_COMMAND) != CORE1_COMMAND_STREAM) {
        return;
    }
    Core1Decoder decoder = {start_vorbis, decode_vorbis, &vorbis};
    core1_stream_init(&stream, core1_region(), decoder);
    core1_ticks_start();
    core1_ticks_measure(&stream);
    core1_stream_set_decoder(&stream, STREAM_CODEC_VORBIS, decoder);
    for (;;) {
        core1_stream_serve(&stream);
    }
}
