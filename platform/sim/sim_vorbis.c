#include "sim_vorbis.h"

#include <stdlib.h>

enum {
    SAMPLE_SCALE = 32768
};

static bool read_file(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    SimVorbis *vorbis = context;
    if (offset > vorbis->file_size || length > vorbis->file_size - offset ||
        fseek(vorbis->file, (long)offset, SEEK_SET) != 0) {
        return false;
    }
    return fread(buffer, 1, length, vorbis->file) == length;
}

static FlacInput file_input(SimVorbis *vorbis)
{
    return (FlacInput){.read = read_file, .context = vorbis, .size = vorbis->file_size};
}

static void start_at(SimVorbis *vorbis, uint32_t sample)
{
    uint32_t last = vorbis->info.last_granule;
    uint32_t target = sample < last ? sample : last;
    uint32_t start = ogg_seek(file_input(vorbis), vorbis->info.serial, vorbis->info.audio_start,
                              target, OGG_VORBIS_SEEK_MARGIN);
    vorbis_decoder_restart(&vorbis->decoder, start == vorbis->info.audio_start);
    ogg_reader_start(&vorbis->reader, file_input(vorbis), start, vorbis->info.serial,
                     vorbis->packet, sizeof vorbis->packet);
    ogg_reader_raw(&vorbis->reader);
    vorbis->target = target;
    vorbis->buffered = 0;
    vorbis->used = 0;
    vorbis->ended = false;
}

bool sim_vorbis_open(SimVorbis *vorbis, const char *path)
{
    *vorbis = (SimVorbis){.file = fopen(path, "rb")};
    if (vorbis->file == NULL) {
        return false;
    }
    fseek(vorbis->file, 0, SEEK_END);
    long size = ftell(vorbis->file);
    vorbis->file_size = size > 0 ? (uint32_t)size : 0;
    bool opened = ogg_vorbis_probe(file_input(vorbis), &vorbis->info, NULL, 0);
    if (opened) {
        uint32_t setup_bytes = vorbis->info.setup_bytes;
        vorbis->setup = malloc(setup_bytes);
        opened = vorbis->setup != NULL &&
                 ogg_vorbis_probe(file_input(vorbis), &vorbis->info, vorbis->setup, setup_bytes) &&
                 vorbis_decoder_open(&vorbis->decoder, vorbis->info.identification,
                                     sizeof vorbis->info.identification, vorbis->setup,
                                     vorbis->info.setup_bytes);
    }
    if (!opened) {
        sim_vorbis_close(vorbis);
        return false;
    }
    start_at(vorbis, 0);
    return true;
}

static bool decode_next(SimVorbis *vorbis)
{
    for (;;) {
        uint32_t first = 0;
        uint32_t frames =
            vorbis_decoder_read(&vorbis->decoder, vorbis->output, SIM_VORBIS_BLOCK, &first);
        if (frames > 0) {
            vorbis->frame_first = first;
            vorbis->buffered = frames;
            vorbis->used = 0;
            return true;
        }
        OggPacket packet;
        if (vorbis->ended || ogg_reader_next(&vorbis->reader, &packet) != OGG_PACKET) {
            return false;
        }
        vorbis->ended = packet.end_of_stream;
        if (vorbis_decoder_feed(&vorbis->decoder, packet.data, packet.length, packet.granule,
                                packet.end_of_stream) == VORBIS_FAILED) {
            return false;
        }
    }
}

uint64_t sim_vorbis_read(SimVorbis *vorbis, float *frames, uint64_t count, uint32_t channels)
{
    uint64_t done = 0;
    uint32_t source_channels = vorbis->decoder.channels;
    while (done < count) {
        if (vorbis->used == vorbis->buffered) {
            if (!decode_next(vorbis)) {
                break;
            }
            continue;
        }
        uint32_t sample = vorbis->frame_first + vorbis->used;
        if (sample >= vorbis->info.last_granule) {
            break;
        }
        if (sample >= vorbis->target) {
            for (uint32_t channel = 0; channel < channels; channel++) {
                uint32_t source = channel < source_channels ? channel : 0;
                int16_t value = vorbis->output[vorbis->used * source_channels + source];
                frames[done * channels + channel] = (float)value / (float)SAMPLE_SCALE;
            }
            done++;
        }
        vorbis->used++;
    }
    return done;
}

bool sim_vorbis_seek(SimVorbis *vorbis, uint64_t frame)
{
    if (frame > UINT32_MAX) {
        return false;
    }
    start_at(vorbis, (uint32_t)frame);
    return true;
}

void sim_vorbis_close(SimVorbis *vorbis)
{
    if (vorbis->file != NULL) {
        fclose(vorbis->file);
    }
    if (vorbis->decoder.info != NULL) {
        vorbis_decoder_close(&vorbis->decoder);
    }
    free(vorbis->setup);
    *vorbis = (SimVorbis){0};
}
