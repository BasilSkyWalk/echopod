#include "codec/vorbis.h"

#include <stddef.h>
#include <stdlib.h>

#include "codec_internal.h"
#include "ivorbiscodec.h"

enum {
    HEADER_PACKETS = 3,
    NO_GRANULE = -1
};

static unsigned char empty_comment[] = {3, 'v', 'o', 'r', 'b', 'i', 's', 0, 0, 0, 0, 0, 0, 0, 0, 1};

typedef struct PacketView {
    ogg_buffer buffer;
    ogg_reference reference;
    ogg_packet packet;
} PacketView;

static void view_packet(PacketView *view, const uint8_t *data, uint32_t length, int64_t number)
{
    *view = (PacketView){0};
    view->buffer.data = (unsigned char *)(uintptr_t)data;
    view->buffer.size = (long)length;
    view->buffer.refcount = 1;
    view->reference.buffer = &view->buffer;
    view->reference.length = (long)length;
    view->packet.packet = &view->reference;
    view->packet.bytes = (long)length;
    view->packet.granulepos = NO_GRANULE;
    view->packet.packetno = number;
}

static bool header_in(VorbisDecoder *decoder, vorbis_comment *comment, const uint8_t *data,
                      uint32_t length)
{
    PacketView view;
    view_packet(&view, data, length, decoder->packet_number);
    view.packet.b_o_s = decoder->packet_number == 0;
    decoder->packet_number++;
    return vorbis_dsp_headerin(decoder->info, comment, &view.packet) == 0;
}

bool vorbis_decoder_open(VorbisDecoder *decoder, const uint8_t *identification,
                         uint32_t identification_bytes, const uint8_t *setup,
                         uint32_t setup_bytes)
{
    *decoder = (VorbisDecoder){.info = malloc(sizeof(vorbis_info))};
    if (decoder->info == NULL) {
        return false;
    }
    vorbis_comment comment;
    vorbis_info_init(decoder->info);
    vorbis_comment_init(&comment);
    bool parsed = header_in(decoder, &comment, identification, identification_bytes) &&
                  header_in(decoder, &comment, empty_comment, sizeof empty_comment) &&
                  header_in(decoder, &comment, setup, setup_bytes);
    vorbis_comment_clear(&comment);
    if (parsed && decoder->info->channels >= 1 && decoder->info->channels <= 2) {
        decoder->dsp = vorbis_dsp_create(decoder->info);
    }
    if (decoder->dsp == NULL) {
        vorbis_decoder_close(decoder);
        return false;
    }
    decoder->channels = (uint32_t)decoder->info->channels;
    decoder->sample_rate = (uint32_t)decoder->info->rate;
    decoder->known = true;
    return true;
}

void vorbis_decoder_restart(VorbisDecoder *decoder, bool at_start)
{
    vorbis_dsp_restart(decoder->dsp);
    decoder->packet_number = at_start ? HEADER_PACKETS : decoder->packet_number + 2;
    decoder->position = 0;
    decoder->errors = 0;
    decoder->known = at_start;
}

static void adopt_granule(VorbisDecoder *decoder, uint32_t granule)
{
    int pending = vorbis_dsp_pcmout(decoder->dsp, NULL, 0);
    uint32_t ready = pending > 0 ? (uint32_t)pending : 0;
    if (granule < ready) {
        vorbis_dsp_read(decoder->dsp, (int)(ready - granule));
        ready = granule;
    }
    decoder->position = granule - ready;
    decoder->known = true;
}

VorbisResult vorbis_decoder_feed(VorbisDecoder *decoder, const uint8_t *packet, uint32_t length,
                                 uint32_t granule, bool end_of_stream)
{
    PacketView view;
    view_packet(&view, packet, length, decoder->packet_number++);
    bool timed = granule != UINT32_MAX;
    if (timed) {
        view.packet.granulepos = (ogg_int64_t)granule;
        view.packet.e_o_s = end_of_stream;
    }
    if (length == 0 || vorbis_dsp_synthesis(decoder->dsp, &view.packet, 1) != 0) {
        decoder->errors++;
        return decoder->errors > VORBIS_MAX_ERRORS ? VORBIS_FAILED : VORBIS_SKIPPED;
    }
    decoder->errors = 0;
    if (!decoder->known && timed) {
        adopt_granule(decoder, granule);
    }
    return VORBIS_OK;
}

uint32_t vorbis_decoder_read(VorbisDecoder *decoder, int16_t *pcm, uint32_t frames,
                             uint32_t *first_sample)
{
    int pending = vorbis_dsp_pcmout(decoder->dsp, NULL, 0);
    if (pending <= 0) {
        return 0;
    }
    if (!decoder->known) {
        vorbis_dsp_read(decoder->dsp, pending);
        return 0;
    }
    int count = (uint32_t)pending < frames ? pending : (int)frames;
    count = vorbis_dsp_pcmout(decoder->dsp, pcm, count);
    vorbis_dsp_read(decoder->dsp, count);
    *first_sample = decoder->position;
    decoder->position += (uint32_t)count;
    return (uint32_t)count;
}

void vorbis_decoder_close(VorbisDecoder *decoder)
{
    if (decoder->dsp != NULL) {
        vorbis_dsp_destroy(decoder->dsp);
    }
    if (decoder->info != NULL) {
        vorbis_info_clear(decoder->info);
        free(decoder->info);
    }
    *decoder = (VorbisDecoder){0};
}
