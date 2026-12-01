#include "device/core1_stream.h"

#include <stddef.h>

#include "codec/ogg.h"
#include "codec/qoa.h"
#include "device/core1_control.h"
#include "device/core1_vorbis.h"
#include "device/mp3_probe.h"

enum {
    MP3_OUTPUT_BITS = 24,
    OGG_OUTPUT_BITS = 16,
    OPUS_FRAME_SAMPLES = 960,
    EQUALIZED_BITS = 24,
    MILLISECONDS_PER_SECOND = 1000
};

static void publish(void)
{
    __atomic_thread_fence(__ATOMIC_RELEASE);
}

static void observe(void)
{
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
}

static uint32_t smaller(uint32_t a, uint32_t b)
{
    return a < b ? a : b;
}

static void use_banks(Core1Flac *flac, uint32_t max_block)
{
    uint32_t half = FLAC_MAX_BLOCK / 2;
    if (max_block > 0 && max_block <= half) {
        flac_set_buffers(flac->decoder, flac->banks.second, flac->banks.second + half, half);
    } else {
        flac_set_buffers(flac->decoder, flac->banks.first, flac->banks.second, FLAC_MAX_BLOCK);
    }
}

static void start_flac(void *context, FlacInput input, FlacInfo info, uint32_t first_sample,
                       const bool *starved)
{
    Core1Flac *flac = context;
    (void)first_sample;
    flac->starved = starved;
    use_banks(flac, info.max_block);
    flac_start(flac->decoder, input, info);
}

static Core1DecodeResult decode_flac(void *context, Core1Block *block)
{
    Core1Flac *flac = context;
    FlacDecoder *decoder = flac->decoder;
    uint32_t frame_start = flac_position(decoder);
    FlacResult result = flac_decode_frame(decoder);
    if (*flac->starved) {
        flac_rewind(decoder, frame_start);
        return CORE1_STARVED;
    }
    if (result == FLAC_END) {
        return CORE1_FINISHED;
    }
    if (result != FLAC_OK) {
        return CORE1_FAILED;
    }
    for (int channel = 0; channel < FLAC_MAX_CHANNELS; channel++) {
        block->channels[channel] =
            flac_channel(decoder, channel < decoder->info.channels ? channel : 0);
    }
    block->first_sample = decoder->frame_first_sample;
    block->samples = decoder->block_samples;
    block->position = flac_position(decoder);
    return CORE1_DECODED;
}

Core1Decoder core1_flac_decoder(Core1Flac *flac, FlacDecoder *decoder, Core1FlacBanks banks)
{
    *flac = (Core1Flac){.decoder = decoder, .banks = banks, .starved = NULL};
    return (Core1Decoder){start_flac, decode_flac, flac};
}

void core1_stream_init(Core1Stream *stream, StreamRegion region, Core1Decoder decoder)
{
    *stream = (Core1Stream){.region = region,
                            .ring_capacity = region.ring_bytes,
                            .decoder = decoder,
                            .slot_samples = STREAM_SLOT_SAMPLES};
    stream->decoders[STREAM_CODEC_NATIVE] = decoder;
}

void core1_stream_set_slots(Core1Stream *stream, uint32_t offset, uint32_t samples)
{
    stream->slot_offset = offset;
    stream->slot_samples = samples;
}

static int32_t *slot_row(int32_t *samples, uint32_t offset, uint32_t stride, uint32_t slot,
                         uint32_t channel)
{
    return samples + offset + (slot * FLAC_MAX_CHANNELS + channel) * stride;
}

static int32_t *stream_row(const Core1Stream *stream, uint32_t slot, uint32_t channel)
{
    return slot_row(stream->region.samples, stream->slot_offset, stream->slot_samples, slot,
                    channel);
}

void core1_stream_set_clock(Core1Stream *stream, uint32_t (*ticks)(void), uint32_t mask,
                            uint32_t window)
{
    stream->ticks = ticks;
    stream->tick_mask = mask;
    stream->load_window = window;
    stream->last_tick = ticks();
    stream->busy_ticks = 0;
    stream->wall_ticks = 0;
}

static uint32_t tick_now(const Core1Stream *stream)
{
    return stream->ticks != NULL ? stream->ticks() : 0;
}

static void count_wall(Core1Stream *stream)
{
    if (stream->ticks == NULL) {
        return;
    }
    uint32_t now = stream->ticks();
    stream->wall_ticks += (now - stream->last_tick) & stream->tick_mask;
    stream->last_tick = now;
    if (stream->wall_ticks >= stream->load_window) {
        uint64_t share = (uint64_t)stream->busy_ticks * 100u / stream->wall_ticks;
        stream->region.control->load_percent = (uint32_t)share;
        stream->busy_ticks = 0;
        stream->wall_ticks = 0;
    }
}

void core1_stream_set_equalizer(Core1Stream *stream, Equalizer *equalizer,
                                volatile Core1EqualizerShare *share)
{
    equalizer_init(equalizer);
    stream->equalizer = equalizer;
    stream->share = share;
    stream->share_version = 0;
}

static void follow_share(Core1Stream *stream)
{
    uint32_t version = stream->share->version;
    if (version == stream->share_version) {
        return;
    }
    observe();
    EqualizerCurve curve = stream->share->curve;
    stream->share_version = version;
    equalizer_set_curve(stream->equalizer, &curve);
}

static void widen(int32_t *samples, uint32_t count, uint32_t shift)
{
    for (uint32_t index = 0; index < count; index++) {
        samples[index] = samples[index] * (1 << shift);
    }
}

static uint32_t equalize_slot(Core1Stream *stream, uint32_t slot, uint32_t samples)
{
    if (stream->equalizer == NULL || stream->share->enabled == 0) {
        return 0;
    }
    follow_share(stream);
    uint32_t bits = stream->region.control->bits_per_sample;
    if (!equalizer_active(stream->equalizer) || bits == 0 || bits > EQUALIZED_BITS) {
        return 0;
    }
    int32_t *left = stream_row(stream, slot, 0);
    int32_t *right = stream->channels > 1 ? stream_row(stream, slot, 1) : NULL;
    widen(left, samples, EQUALIZED_BITS - bits);
    if (right != NULL) {
        widen(right, samples, EQUALIZED_BITS - bits);
    }
    bool split = right != NULL && stream->region.control->sample_rate > STREAM_SPLIT_RATE;
    equalizer_process_block(stream->equalizer,
                            (EqualizerBlock){left, split ? NULL : right, samples, 1});
    return split ? STREAM_LEFT_EQUALIZED : STREAM_LEFT_EQUALIZED | STREAM_RIGHT_EQUALIZED;
}

void core1_stream_set_decoder(Core1Stream *stream, uint32_t codec, Core1Decoder decoder)
{
    if (codec < STREAM_CODECS) {
        stream->decoders[codec] = decoder;
    }
}

static void copy_from_ring(const StreamRegion *region, uint32_t position, uint8_t *out,
                           uint32_t length)
{
    uint32_t first = position % region->ring_bytes;
    uint32_t part = smaller(length, region->ring_bytes - first);
    for (uint32_t index = 0; index < part; index++) {
        out[index] = region->ring[first + index];
    }
    for (uint32_t index = part; index < length; index++) {
        out[index] = region->ring[index - part];
    }
}

static bool read_ring(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    Core1Stream *stream = context;
    volatile StreamControl *control = stream->region.control;
    if (control->generation != stream->generation) {
        return false;
    }
    uint32_t position = stream->start_offset + offset;
    if (position + length > control->written) {
        stream->starved = true;
        return false;
    }
    observe();
    copy_from_ring(&stream->region, position, buffer, length);
    return true;
}

static void adopt(Core1Stream *stream, uint32_t generation)
{
    volatile StreamControl *control = stream->region.control;
    observe();
    FlacInfo info = {
        .sample_rate = control->sample_rate,
        .channels = (uint8_t)control->channels,
        .bits_per_sample = (uint8_t)control->bits_per_sample,
        .min_block = (uint16_t)control->min_block,
        .max_block = (uint16_t)control->max_block,
        .total_samples = control->total_samples,
    };
    uint32_t ring = control->ring_bytes;
    stream->region.ring_bytes =
        ring > 0 && ring <= stream->ring_capacity ? ring : stream->ring_capacity;
    stream->generation = generation;
    stream->start_offset = control->start_offset;
    stream->end_offset = control->end_offset;
    stream->channels =
        control->channels < FLAC_MAX_CHANNELS ? control->channels : FLAC_MAX_CHANNELS;
    stream->slot = 0;
    stream->pending = (Core1Block){0};
    stream->emitted = 0;
    stream->handing = false;
    stream->holding = false;
    stream->finished = false;
    stream->starved = false;
    control->slot_offset = stream->slot_offset;
    control->slot_samples = stream->slot_samples;
    if (stream->equalizer != NULL) {
        equalizer_set_rate(stream->equalizer, info.sample_rate);
    }
    FlacInput input = {
        .read = read_ring, .context = stream, .size = stream->end_offset - stream->start_offset};
    uint32_t codec = control->codec;
    stream->decoder = codec < STREAM_CODECS ? stream->decoders[codec] : (Core1Decoder){0};
    if (stream->decoder.start != NULL) {
        stream->decoder.start(stream->decoder.context, input, info, control->first_sample,
                              &stream->starved);
    }
    control->released = stream->start_offset;
    publish();
    control->acked_generation = generation;
}

static void copy_channels(Core1Stream *stream, uint32_t slot, uint32_t samples)
{
    const Core1Block *block = &stream->pending;
    uint32_t stride = block->stride > 0 ? block->stride : 1;
    uint32_t first = stream->emitted * stride;
    for (uint32_t channel = 0; channel < stream->channels; channel++) {
        const int32_t *from = block->channels[channel];
        const int16_t *narrow = block->narrow[channel];
        int32_t *to = stream_row(stream, slot, channel);
        for (uint32_t index = 0; index < samples; index++) {
            uint32_t at = first + index * stride;
            to[index] = narrow != NULL ? narrow[at] : from[at];
        }
    }
}

static void hand_over(Core1Stream *stream, uint32_t outcome)
{
    volatile StreamSlot *slot = &stream->region.control->slots[stream->slot];
    slot->generation = stream->generation;
    slot->result = outcome;
    publish();
    slot->state = STREAM_SLOT_FULL;
    stream->slot = (stream->slot + 1) % STREAM_SLOTS;
}

static void emit_piece(Core1Stream *stream)
{
    volatile StreamSlot *slot = &stream->region.control->slots[stream->slot];
    uint32_t samples = smaller(stream->pending.samples - stream->emitted, stream->slot_samples);
    copy_channels(stream, stream->slot, samples);
    slot->equalized = equalize_slot(stream, stream->slot, samples);
    slot->first_sample = stream->pending.first_sample + stream->emitted;
    slot->samples = samples;
    stream->emitted += samples;
    stream->handing = stream->emitted < stream->pending.samples;
    hand_over(stream, AUDIO_FRAME_READY);
}

static void end_stream(Core1Stream *stream, Core1DecodeResult result)
{
    volatile StreamSlot *slot = &stream->region.control->slots[stream->slot];
    slot->first_sample = 0;
    slot->samples = 0;
    slot->equalized = 0;
    stream->finished = true;
    hand_over(stream, result == CORE1_FINISHED ? AUDIO_FRAME_END : AUDIO_FRAME_ERROR);
}

static void take_result(Core1Stream *stream, Core1DecodeResult result, const Core1Block *block)
{
    if (result == CORE1_DECODED) {
        stream->pending = *block;
        stream->emitted = 0;
        stream->handing = true;
        stream->region.control->released = stream->start_offset + block->position;
        return;
    }
    stream->held = result;
    stream->holding = true;
}

static bool slot_empty(const Core1Stream *stream)
{
    return stream->region.control->slots[stream->slot].state == STREAM_SLOT_EMPTY;
}

static bool hand_over_when_free(Core1Stream *stream)
{
    if (!slot_empty(stream)) {
        return false;
    }
    uint32_t began = tick_now(stream);
    if (stream->handing) {
        emit_piece(stream);
    } else {
        stream->holding = false;
        end_stream(stream, stream->held);
    }
    stream->busy_ticks += (tick_now(stream) - began) & stream->tick_mask;
    return true;
}

bool core1_stream_step(Core1Stream *stream)
{
    count_wall(stream);
    volatile StreamControl *control = stream->region.control;
    uint32_t generation = control->generation;
    if (generation != stream->generation) {
        if (generation == 0) {
            stream->generation = 0;
            return false;
        }
        adopt(stream, generation);
        return true;
    }
    if (generation == 0 || stream->finished) {
        return false;
    }
    if (stream->handing || stream->holding) {
        return hand_over_when_free(stream);
    }
    stream->starved = false;
    Core1Block block = {0};
    if (stream->decoder.decode == NULL) {
        take_result(stream, CORE1_FAILED, &block);
        (void)hand_over_when_free(stream);
        return true;
    }
    uint32_t started = tick_now(stream);
    Core1DecodeResult result = stream->decoder.decode(stream->decoder.context, &block);
    stream->busy_ticks += (tick_now(stream) - started) & stream->tick_mask;
    if (control->generation != stream->generation) {
        return true;
    }
    if (result == CORE1_STARVED) {
        stream->starved = false;
        return false;
    }
    take_result(stream, result, &block);
    (void)hand_over_when_free(stream);
    return true;
}

void core1_stream_set_wait(Core1Stream *stream, void (*wait)(void))
{
    stream->wait = wait;
}

void core1_stream_serve(Core1Stream *stream)
{
    if (!core1_stream_step(stream) && stream->wait != NULL &&
        stream->region.control->sleep_allowed != 0) {
        stream->wait();
    }
}

void core1_source_init(Core1Source *source, StreamRegion region, FlacFileOpener files,
                       FlacDecoder *decoder, uint32_t fill_budget)
{
    *source = (Core1Source){
        .region = region, .ring_capacity = region.ring_bytes, .fill_budget = fill_budget};
    flac_source_init(&source->flac, files, decoder);
}

void core1_source_set_wake(Core1Source *source, void (*wake)(void))
{
    source->wake = wake;
}

static void wake_core1(const Core1Source *source)
{
    if (source->wake != NULL) {
        source->wake();
    }
}

static void use_ring(Core1Source *source, uint32_t bytes)
{
    source->region.ring_bytes = bytes;
    source->region.control->ring_bytes = bytes;
}

static void stop_streaming(Core1Source *source)
{
    if (source->streaming) {
        source->region.control->generation = 0;
        source->streaming = false;
        wake_core1(source);
    }
    flac_source_close(&source->flac);
    if (source->file_open) {
        source->flac.files.close(source->flac.files.context);
        source->file_open = false;
    }
}

static uint32_t next_generation(Core1Source *source)
{
    source->generation++;
    if (source->generation == 0) {
        source->generation = 1;
    }
    return source->generation;
}

static bool open_stream(void *context, const char *path, uint32_t start_ms, AudioTrackInfo *track)
{
    Core1Source *source = context;
    stop_streaming(source);
    if (!flac_source_open_at(&source->flac, path, start_ms, track)) {
        return false;
    }
    const FlacInfo *info = &track->stream;
    FlacDecoder *decoder = source->flac.decoder;
    source->input = decoder->bits.input;
    source->start_offset = flac_position(decoder);
    source->end_offset = source->input.size;
    source->written = source->start_offset;
    source->lead_trim = 0;
    source->play_from = 0;
    source->play_end = UINT32_MAX;
    source->slot = 0;
    source->read_failed = false;
    source->bits_per_sample = info->bits_per_sample;
    source->channels = info->channels;
    volatile StreamControl *control = source->region.control;
    control->sample_rate = info->sample_rate;
    control->channels = info->channels;
    control->bits_per_sample = info->bits_per_sample;
    control->min_block = info->min_block;
    control->max_block = info->max_block;
    control->total_samples = info->total_samples;
    control->first_sample = 0;
    control->start_offset = source->start_offset;
    control->end_offset = source->end_offset;
    control->written = source->written;
    control->codec = STREAM_CODEC_NATIVE;
    use_ring(source, source->ring_capacity);
    publish();
    control->generation = next_generation(source);
    source->streaming = true;
    wake_core1(source);
    return true;
}

void core1_source_fill(Core1Source *source)
{
    if (!source->streaming || source->read_failed) {
        return;
    }
    volatile StreamControl *control = source->region.control;
    uint32_t released =
        control->acked_generation == source->generation ? control->released : source->start_offset;
    observe();
    uint32_t target = smaller(released + source->region.ring_bytes, source->end_offset);
    uint32_t budget = source->fill_budget;
    while (source->written < target && budget > 0) {
        uint32_t position = source->written % source->region.ring_bytes;
        uint32_t length = smaller(smaller(target - source->written, budget),
                                  source->region.ring_bytes - position);
        void *destination = (void *)(uintptr_t)&source->region.ring[position];
        if (!source->input.read(source->input.context, source->written, destination, length)) {
            source->read_failed = true;
            return;
        }
        source->written += length;
        budget -= length;
        publish();
        control->written = source->written;
        wake_core1(source);
    }
}

static void drop_stale_slots(Core1Source *source)
{
    volatile StreamControl *control = source->region.control;
    for (uint32_t index = 0; index < STREAM_SLOTS; index++) {
        volatile StreamSlot *slot = &control->slots[index];
        if (slot->state == STREAM_SLOT_FULL && slot->generation != source->generation) {
            slot->state = STREAM_SLOT_EMPTY;
            wake_core1(source);
        }
    }
}

static void advance_slot(Core1Source *source)
{
    source->region.control->slots[source->slot].state = STREAM_SLOT_EMPTY;
    source->slot = (source->slot + 1) % STREAM_SLOTS;
    wake_core1(source);
}

static int32_t *source_row(const Core1Source *source, uint32_t samples, uint32_t channel)
{
    volatile StreamControl *control = source->region.control;
    uint32_t offset = control->slot_offset;
    uint32_t stride = control->slot_samples;
    if (stride == 0 || samples > stride || offset > STREAM_SAMPLE_WORDS ||
        stride > (STREAM_SAMPLE_WORDS - offset) / (STREAM_SLOTS * FLAC_MAX_CHANNELS)) {
        return NULL;
    }
    return slot_row(source->region.samples, offset, stride, source->slot, channel);
}

static uint8_t filtered_channels(uint32_t done, uint32_t channels)
{
    uint8_t filtered = (done & STREAM_LEFT_EQUALIZED) != 0 ? AUDIO_FILTERED_LEFT : 0;
    if ((done & STREAM_RIGHT_EQUALIZED) != 0 || (channels < 2 && filtered != 0)) {
        filtered |= AUDIO_FILTERED_RIGHT;
    }
    return filtered;
}

static AudioFrameResult next_frame(void *context, AudioFrame *frame)
{
    Core1Source *source = context;
    core1_source_fill(source);
    if (!source->streaming || source->read_failed) {
        return AUDIO_FRAME_ERROR;
    }
    for (;;) {
        drop_stale_slots(source);
        volatile StreamSlot *slot = &source->region.control->slots[source->slot];
        if (slot->state != STREAM_SLOT_FULL) {
            return AUDIO_FRAME_WAIT;
        }
        observe();
        if (slot->generation != source->generation) {
            return AUDIO_FRAME_WAIT;
        }
        if (slot->result != AUDIO_FRAME_READY) {
            return slot->result == AUDIO_FRAME_END ? AUDIO_FRAME_END : AUDIO_FRAME_ERROR;
        }
        uint32_t first = slot->first_sample;
        if (first >= source->play_end) {
            return AUDIO_FRAME_END;
        }
        uint32_t end = smaller(first + slot->samples, source->play_end);
        uint32_t from = first > source->lead_trim ? first : source->lead_trim;
        from = from > source->play_from ? from : source->play_from;
        if (from >= end) {
            advance_slot(source);
            continue;
        }
        uint32_t skip = from - first;
        int32_t *left = source_row(source, slot->samples, 0);
        int32_t *right = source->channels > 1 ? source_row(source, slot->samples, 1) : left;
        if (left == NULL || right == NULL) {
            return AUDIO_FRAME_ERROR;
        }
        *frame = (AudioFrame){
            .left = left + skip,
            .right = right + skip,
            .first_sample = from - source->lead_trim,
            .samples = end - from,
            .bits = slot->equalized != 0 ? EQUALIZED_BITS : source->bits_per_sample,
            .equalized = slot->equalized != 0,
            .filtered = filtered_channels(slot->equalized, source->channels),
        };
        return AUDIO_FRAME_READY;
    }
}

static void release_frame(void *context)
{
    advance_slot(context);
}

static void close_stream(void *context)
{
    stop_streaming(context);
}

AudioSource core1_source_interface(Core1Source *source)
{
    return (AudioSource){open_stream, next_frame, release_frame, close_stream, source};
}

static uint32_t target_sample(uint32_t start_ms, uint32_t rate, uint32_t limit)
{
    return smaller((uint32_t)((uint64_t)start_ms * rate / MILLISECONDS_PER_SECOND), limit);
}

static bool open_file(Core1Source *source, const char *path)
{
    stop_streaming(source);
    FlacFileOpener files = source->flac.files;
    source->file_open = files.open(files.context, path, &source->input);
    return source->file_open;
}

static bool open_mp3(void *context, const char *path, uint32_t start_ms, AudioTrackInfo *track)
{
    Core1Source *source = context;
    if (!open_file(source, path)) {
        return false;
    }
    Mp3Stream mp3;
    if (!mp3_probe(source->input, &mp3)) {
        stop_streaming(source);
        return false;
    }
    uint32_t playable = mp3_playable_samples(&mp3);
    uint32_t target = target_sample(start_ms, mp3.sample_rate, playable);
    source->start_offset =
        target == 0 ? mp3.audio_start : mp3_seek_offset(&mp3, target + mp3.lead_trim);
    target += mp3.lead_trim;
    bool from_start = source->start_offset == mp3.audio_start;
    source->end_offset = mp3.audio_end;
    source->written = source->start_offset;
    source->lead_trim = mp3.lead_trim;
    source->play_from = 0;
    source->play_end = from_start ? mp3.total_samples - mp3.tail_trim : UINT32_MAX;
    source->slot = 0;
    source->read_failed = false;
    source->bits_per_sample = MP3_OUTPUT_BITS;
    source->channels = mp3.channels;
    *track = (AudioTrackInfo){.stream = {.sample_rate = mp3.sample_rate,
                                         .channels = mp3.channels,
                                         .bits_per_sample = 0,
                                         .min_block = mp3.samples_per_frame,
                                         .max_block = mp3.samples_per_frame,
                                         .total_samples = playable},
                              .audio_bytes = mp3.audio_end - mp3.audio_start,
                              .codec = AUDIO_CODEC_MP3};
    volatile StreamControl *control = source->region.control;
    control->sample_rate = mp3.sample_rate;
    control->channels = mp3.channels;
    control->bits_per_sample = MP3_OUTPUT_BITS;
    control->min_block = mp3.samples_per_frame;
    control->max_block = mp3.samples_per_frame;
    control->total_samples = playable;
    control->first_sample = from_start ? 0 : target;
    control->start_offset = source->start_offset;
    control->end_offset = source->end_offset;
    control->written = source->written;
    control->codec = STREAM_CODEC_NATIVE;
    use_ring(source, source->ring_capacity);
    publish();
    control->generation = next_generation(source);
    source->streaming = true;
    wake_core1(source);
    return true;
}

AudioSource core1_source_mp3_interface(Core1Source *source)
{
    return (AudioSource){open_mp3, next_frame, release_frame, close_stream, source};
}

static AudioCodec audio_codec_of(Mp4Codec codec)
{
    return codec == MP4_CODEC_AAC ? AUDIO_CODEC_AAC : AUDIO_CODEC_ALAC;
}

static uint32_t stream_codec_of(Mp4Codec codec)
{
    return codec == MP4_CODEC_AAC ? STREAM_CODEC_AAC : STREAM_CODEC_ALAC;
}

static bool open_mp4(void *context, const char *path, uint32_t start_ms, AudioTrackInfo *track)
{
    Core1Source *source = context;
    if (!open_file(source, path)) {
        return false;
    }
    Mp4Track probed;
    uint32_t first = 0;
    if (!mp4_probe(source->input, &probed)) {
        stop_streaming(source);
        return false;
    }
    uint32_t playable = probed.total_samples - probed.lead_trim;
    uint32_t target = target_sample(start_ms, probed.sample_rate, playable) + probed.lead_trim;
    uint32_t preroll = probed.codec == MP4_CODEC_AAC ? probed.frame_samples : 0;
    uint32_t from = target > preroll ? target - preroll : 0;
    if (!mp4_stream_open(&source->mp4, source->input, &probed, from, &first)) {
        stop_streaming(source);
        return false;
    }
    source->input = mp4_stream_input(&source->mp4);
    source->start_offset = 0;
    source->end_offset = source->input.size;
    source->written = 0;
    source->lead_trim = probed.lead_trim;
    source->play_from = 0;
    source->play_end = probed.total_samples;
    source->slot = 0;
    source->read_failed = false;
    source->bits_per_sample =
        probed.codec == MP4_CODEC_AAC ? MP3_OUTPUT_BITS : probed.bits_per_sample;
    source->channels = probed.channels;
    *track = (AudioTrackInfo){.stream = {.sample_rate = probed.sample_rate,
                                         .channels = probed.channels,
                                         .bits_per_sample = probed.bits_per_sample,
                                         .min_block = (uint16_t)probed.frame_samples,
                                         .max_block = (uint16_t)probed.frame_samples,
                                         .total_samples = playable},
                              .audio_bytes = source->mp4.data_bytes,
                              .codec = audio_codec_of(probed.codec)};
    volatile StreamControl *control = source->region.control;
    control->sample_rate = probed.sample_rate;
    control->channels = probed.channels;
    control->bits_per_sample = source->bits_per_sample;
    control->min_block = probed.frame_samples;
    control->max_block = probed.frame_samples;
    control->total_samples = probed.total_samples;
    control->first_sample = first;
    control->start_offset = 0;
    control->end_offset = source->end_offset;
    control->written = 0;
    control->codec = stream_codec_of(probed.codec);
    use_ring(source, source->ring_capacity);
    publish();
    control->generation = next_generation(source);
    source->streaming = true;
    wake_core1(source);
    return true;
}

AudioSource core1_source_mp4_interface(Core1Source *source)
{
    return (AudioSource){open_mp4, next_frame, release_frame, close_stream, source};
}

typedef struct OggStart {
    uint32_t sample_rate;
    uint32_t block;
    uint32_t lead_trim;
    uint32_t target;
    uint32_t last_granule;
    uint32_t audio_start;
    uint32_t first_sample;
    uint32_t codec;
    uint32_t ring_bytes;
    AudioCodec audio_codec;
    uint8_t channels;
} OggStart;

static bool start_ogg(Core1Source *source, const OggStart *start, AudioTrackInfo *track)
{
    source->end_offset = source->input.size;
    source->written = source->start_offset;
    source->lead_trim = start->lead_trim;
    source->play_from = start->target;
    source->play_end = start->last_granule;
    source->slot = 0;
    source->read_failed = false;
    source->bits_per_sample = OGG_OUTPUT_BITS;
    source->channels = start->channels;
    *track = (AudioTrackInfo){.stream = {.sample_rate = start->sample_rate,
                                         .channels = start->channels,
                                         .bits_per_sample = 0,
                                         .min_block = (uint16_t)start->block,
                                         .max_block = (uint16_t)start->block,
                                         .total_samples = start->last_granule - start->lead_trim},
                              .audio_bytes = source->input.size - start->audio_start,
                              .codec = start->audio_codec};
    volatile StreamControl *control = source->region.control;
    control->sample_rate = start->sample_rate;
    control->channels = start->channels;
    control->bits_per_sample = OGG_OUTPUT_BITS;
    control->min_block = start->block;
    control->max_block = start->block;
    control->total_samples = start->last_granule;
    control->first_sample = start->first_sample;
    control->start_offset = source->start_offset;
    control->end_offset = source->end_offset;
    control->written = source->written;
    control->codec = start->codec;
    use_ring(source, smaller(source->ring_capacity, start->ring_bytes));
    publish();
    control->generation = next_generation(source);
    source->streaming = true;
    wake_core1(source);
    return true;
}

static bool open_vorbis(Core1Source *source, uint32_t start_ms, AudioTrackInfo *track)
{
    Core1VorbisHeaders *headers = (Core1VorbisHeaders *)(uintptr_t)CORE1_VORBIS_HEADERS;
    const OggVorbisInfo *info = &headers->info;
    headers->magic = 0;
    if (!ogg_vorbis_probe(source->input, &headers->info, headers->setup,
                          CORE1_VORBIS_HEADERS_BYTES - (uint32_t)sizeof(Core1VorbisHeaders))) {
        stop_streaming(source);
        return false;
    }
    headers->magic = CORE1_VORBIS_MAGIC;
    uint32_t target = target_sample(start_ms, info->sample_rate, info->last_granule);
    source->start_offset =
        ogg_seek(source->input, info->serial, info->audio_start, target, OGG_VORBIS_SEEK_MARGIN);
    OggStart start = {.sample_rate = info->sample_rate,
                      .block = CORE1_VORBIS_BLOCK,
                      .target = target,
                      .last_granule = info->last_granule,
                      .audio_start = info->audio_start,
                      .first_sample = source->start_offset == info->audio_start ? 0 : 1,
                      .codec = STREAM_CODEC_VORBIS,
                      .ring_bytes = CORE1_VORBIS_RING_BYTES,
                      .audio_codec = AUDIO_CODEC_VORBIS,
                      .channels = info->channels};
    return start_ogg(source, &start, track);
}

static bool open_ogg(void *context, const char *path, uint32_t start_ms, AudioTrackInfo *track)
{
    Core1Source *source = context;
    OggOpusInfo info;
    if (!open_file(source, path)) {
        return false;
    }
    if (!ogg_opus_probe(source->input, &info)) {
        return open_vorbis(source, start_ms, track);
    }
    uint32_t target =
        target_sample(start_ms, OGG_OPUS_RATE, info.last_granule - info.pre_skip) + info.pre_skip;
    source->start_offset = ogg_opus_seek(source->input, &info, target);
    OggStart start = {.sample_rate = OGG_OPUS_RATE,
                      .block = OPUS_FRAME_SAMPLES,
                      .lead_trim = info.pre_skip,
                      .target = target,
                      .last_granule = info.last_granule,
                      .audio_start = info.audio_start,
                      .codec = STREAM_CODEC_OPUS,
                      .ring_bytes = CORE1_OPUS_RING_BYTES,
                      .audio_codec = AUDIO_CODEC_OPUS,
                      .channels = info.channels};
    return start_ogg(source, &start, track);
}

AudioSource core1_source_ogg_interface(Core1Source *source)
{
    return (AudioSource){open_ogg, next_frame, release_frame, close_stream, source};
}

static bool open_qoa(void *context, const char *path, uint32_t start_ms, AudioTrackInfo *track)
{
    Core1Source *source = context;
    if (!open_file(source, path)) {
        return false;
    }
    QoaInfo info;
    if (qoa_parse_header(source->input, &info) != QOA_OK) {
        stop_streaming(source);
        return false;
    }
    uint32_t playable = info.total_samples;
    uint32_t target = target_sample(start_ms, info.sample_rate, playable - 1);
    uint32_t offset = 0;
    uint32_t first = 0;
    if (!qoa_frame_at(source->input, &info, target, &offset, &first)) {
        stop_streaming(source);
        return false;
    }
    source->start_offset = offset;
    source->end_offset = source->input.size;
    source->written = offset;
    source->lead_trim = 0;
    source->play_from = 0;
    source->play_end = UINT32_MAX;
    source->slot = 0;
    source->read_failed = false;
    source->bits_per_sample = QOA_BITS_PER_SAMPLE;
    source->channels = info.channels;
    *track = (AudioTrackInfo){.stream = {.sample_rate = info.sample_rate,
                                         .channels = info.channels,
                                         .bits_per_sample = QOA_BITS_PER_SAMPLE,
                                         .min_block = info.frame_samples,
                                         .max_block = info.frame_samples,
                                         .total_samples = playable},
                              .audio_bytes = source->input.size - QOA_FILE_HEADER_BYTES,
                              .codec = AUDIO_CODEC_QOA};
    volatile StreamControl *control = source->region.control;
    control->sample_rate = info.sample_rate;
    control->channels = info.channels;
    control->bits_per_sample = QOA_BITS_PER_SAMPLE;
    control->min_block = info.frame_samples;
    control->max_block = info.frame_samples;
    control->total_samples = playable;
    control->first_sample = first;
    control->start_offset = source->start_offset;
    control->end_offset = source->end_offset;
    control->written = source->written;
    control->codec = STREAM_CODEC_QOA;
    use_ring(source, source->ring_capacity);
    publish();
    control->generation = next_generation(source);
    source->streaming = true;
    return true;
}

AudioSource core1_source_qoa_interface(Core1Source *source)
{
    return (AudioSource){open_qoa, next_frame, release_frame, close_stream, source};
}
