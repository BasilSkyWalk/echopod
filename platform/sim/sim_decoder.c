#include "sim_decoder.h"

#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "core/format.h"

enum {
    MAX_FRAMES_PER_READ = 1024,
    MAX_CHANNELS = 8,
    STEREO = 2
};

static float native_samples[MAX_FRAMES_PER_READ * MAX_CHANNELS];

static bool has_extension(const char *path, const char *extension)
{
    size_t path_length = strlen(path);
    size_t extension_length = strlen(extension);
    return path_length > extension_length &&
           strcasecmp(path + path_length - extension_length, extension) == 0;
}

static SimCodec codec_for(const char *path)
{
    if (has_extension(path, ".flac")) {
        return SIM_CODEC_FLAC;
    }
    if (has_extension(path, ".mp3")) {
        return SIM_CODEC_MP3;
    }
    if (has_extension(path, ".wav")) {
        return SIM_CODEC_WAV;
    }
    if (has_extension(path, ".m4a") || has_extension(path, ".m4b")) {
        return SIM_CODEC_MP4;
    }
    if (has_extension(path, ".opus")) {
        return SIM_CODEC_OPUS;
    }
    if (has_extension(path, ".ogg") || has_extension(path, ".oga")) {
        return SIM_CODEC_VORBIS;
    }
    if (has_extension(path, ".qoa")) {
        return SIM_CODEC_QOA;
    }
    return SIM_CODEC_NONE;
}

static uint64_t file_size(const char *path)
{
    struct stat info;
    return stat(path, &info) == 0 ? (uint64_t)info.st_size : 0;
}

static bool open_flac(SimDecoder *decoder, const char *path)
{
    decoder->flac = drflac_open_file(path, NULL);
    if (decoder->flac == NULL) {
        return false;
    }
    decoder->sample_rate = decoder->flac->sampleRate;
    decoder->channels = decoder->flac->channels;
    decoder->bits_per_sample = decoder->flac->bitsPerSample;
    decoder->audio_bytes = file_size(path) - decoder->flac->firstFLACFramePosInBytes;
    decoder->total_frames = decoder->flac->totalPCMFrameCount;
    return true;
}

static bool open_mp3(SimDecoder *decoder, const char *path)
{
    if (!drmp3_init_file(&decoder->mp3, path, NULL)) {
        return false;
    }
    decoder->sample_rate = decoder->mp3.sampleRate;
    decoder->channels = decoder->mp3.channels;
    decoder->bits_per_sample = 0;
    decoder->audio_bytes = file_size(path);
    decoder->total_frames = drmp3_get_pcm_frame_count(&decoder->mp3);
    return true;
}

static bool open_wav(SimDecoder *decoder, const char *path)
{
    if (!drwav_init_file(&decoder->wav, path, NULL)) {
        return false;
    }
    decoder->sample_rate = decoder->wav.sampleRate;
    decoder->channels = decoder->wav.channels;
    decoder->bits_per_sample = decoder->wav.bitsPerSample;
    decoder->audio_bytes = decoder->wav.dataChunkDataSize;
    decoder->total_frames = decoder->wav.totalPCMFrameCount;
    return true;
}

static bool open_mp4(SimDecoder *decoder, const char *path)
{
    if (!sim_mp4_open(&decoder->mp4, path)) {
        return false;
    }
    decoder->sample_rate = decoder->mp4.track.sample_rate;
    decoder->channels = decoder->mp4.track.channels;
    decoder->bits_per_sample = decoder->mp4.track.bits_per_sample;
    decoder->audio_bytes = decoder->mp4.stream.data_bytes;
    decoder->total_frames = sim_mp4_playable(&decoder->mp4);
    return true;
}

static bool open_opus(SimDecoder *decoder, const char *path)
{
    if (!sim_opus_open(&decoder->opus, path)) {
        return false;
    }
    decoder->sample_rate = OGG_OPUS_RATE;
    decoder->channels = decoder->opus.info.channels;
    decoder->bits_per_sample = 0;
    decoder->audio_bytes = decoder->opus.file_size - decoder->opus.info.audio_start;
    decoder->total_frames = sim_opus_playable(&decoder->opus);
    return true;
}

static bool open_vorbis(SimDecoder *decoder, const char *path)
{
    if (!sim_vorbis_open(&decoder->vorbis, path)) {
        decoder->codec = SIM_CODEC_OPUS;
        return open_opus(decoder, path);
    }
    decoder->sample_rate = decoder->vorbis.info.sample_rate;
    decoder->channels = decoder->vorbis.info.channels;
    decoder->bits_per_sample = 0;
    decoder->audio_bytes = decoder->vorbis.file_size - decoder->vorbis.info.audio_start;
    decoder->total_frames = decoder->vorbis.info.last_granule;
    return true;
}

static bool read_qoa_file(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    FILE *file = context;
    if (fseek(file, (long)offset, SEEK_SET) != 0) {
        return false;
    }
    return fread(buffer, 1, length, file) == length;
}

static bool open_qoa(SimDecoder *decoder, const char *path)
{
    decoder->qoa_file = fopen(path, "rb");
    if (decoder->qoa_file == NULL) {
        return false;
    }
    if (fseek(decoder->qoa_file, 0, SEEK_END) != 0) {
        fclose(decoder->qoa_file);
        decoder->qoa_file = NULL;
        return false;
    }
    long size = ftell(decoder->qoa_file);
    rewind(decoder->qoa_file);
    if (size <= 0) {
        fclose(decoder->qoa_file);
        decoder->qoa_file = NULL;
        return false;
    }
    FlacInput input = {.read = read_qoa_file, .context = decoder->qoa_file, .size = (uint32_t)size};
    if (qoa_open(&decoder->qoa, input) != QOA_OK) {
        fclose(decoder->qoa_file);
        decoder->qoa_file = NULL;
        return false;
    }
    decoder->sample_rate = decoder->qoa.info.sample_rate;
    decoder->channels = decoder->qoa.info.channels;
    decoder->bits_per_sample = QOA_BITS_PER_SAMPLE;
    decoder->audio_bytes = (uint64_t)size - QOA_FILE_HEADER_BYTES;
    decoder->total_frames = decoder->qoa.info.total_samples;
    decoder->qoa_pending = 0;
    return true;
}

static bool open_codec(SimDecoder *decoder, const char *path)
{
    switch (decoder->codec) {
    case SIM_CODEC_FLAC:
        return open_flac(decoder, path);
    case SIM_CODEC_MP3:
        return open_mp3(decoder, path);
    case SIM_CODEC_WAV:
        return open_wav(decoder, path);
    case SIM_CODEC_MP4:
        return open_mp4(decoder, path);
    case SIM_CODEC_OPUS:
        return open_opus(decoder, path);
    case SIM_CODEC_VORBIS:
        return open_vorbis(decoder, path);
    case SIM_CODEC_QOA:
        return open_qoa(decoder, path);
    case SIM_CODEC_NONE:
        return false;
    }
    return false;
}

bool sim_decoder_open(SimDecoder *decoder, const char *host_path)
{
    decoder->codec = codec_for(host_path);
    decoder->frame = 0;
    bool opened = open_codec(decoder, host_path);
    bool usable = opened && decoder->sample_rate > 0 && decoder->channels > 0 &&
                  decoder->channels <= MAX_CHANNELS;
    if (opened && !usable) {
        sim_decoder_close(decoder);
    }
    if (!usable) {
        decoder->codec = SIM_CODEC_NONE;
    }
    return usable;
}

static uint64_t read_native(SimDecoder *decoder, uint64_t count)
{
    if (decoder->codec == SIM_CODEC_QOA) {
        uint64_t done = 0;
        while (done < count) {
            if (decoder->qoa_pending == 0) {
                uint32_t first = 0;
                uint32_t samples = 0;
                if (qoa_next_block(&decoder->qoa, &decoder->qoa_left, &decoder->qoa_right,
                                   &decoder->qoa_stride, &first, &samples) != QOA_OK) {
                    break;
                }
                decoder->qoa_pending = samples;
            }
            uint64_t take =
                count - done < decoder->qoa_pending ? count - done : decoder->qoa_pending;
            for (uint64_t index = 0; index < take; index++) {
                float *out = &native_samples[(done + index) * decoder->channels];
                out[0] = (float)decoder->qoa_left[index * decoder->qoa_stride] / 32768.0f;
                if (decoder->channels > 1) {
                    out[1] = (float)decoder->qoa_right[index * decoder->qoa_stride] / 32768.0f;
                }
            }
            decoder->qoa_left += take * decoder->qoa_stride;
            decoder->qoa_right += take * decoder->qoa_stride;
            decoder->qoa_pending -= (uint32_t)take;
            done += take;
        }
        return done;
    }
    switch (decoder->codec) {
    case SIM_CODEC_FLAC:
        return drflac_read_pcm_frames_f32(decoder->flac, count, native_samples);
    case SIM_CODEC_MP3:
        return drmp3_read_pcm_frames_f32(&decoder->mp3, count, native_samples);
    case SIM_CODEC_WAV:
        return drwav_read_pcm_frames_f32(&decoder->wav, count, native_samples);
    case SIM_CODEC_MP4:
        return sim_mp4_read(&decoder->mp4, native_samples, count, decoder->channels);
    case SIM_CODEC_OPUS:
        return sim_opus_read(&decoder->opus, native_samples, count, decoder->channels);
    case SIM_CODEC_VORBIS:
        return sim_vorbis_read(&decoder->vorbis, native_samples, count, decoder->channels);
    case SIM_CODEC_QOA:
        return 0;
    case SIM_CODEC_NONE:
        return 0;
    }
    return 0;
}

uint64_t sim_decoder_read_stereo(SimDecoder *decoder, float *frames, uint64_t count)
{
    uint64_t wanted = count < MAX_FRAMES_PER_READ ? count : MAX_FRAMES_PER_READ;
    uint64_t read = read_native(decoder, wanted);
    uint32_t channels = decoder->channels;
    for (uint64_t frame = 0; frame < read; frame++) {
        const float *source = &native_samples[frame * channels];
        frames[frame * STEREO] = source[0];
        frames[frame * STEREO + 1] = channels > 1 ? source[1] : source[0];
    }
    decoder->frame += read;
    return read;
}

bool sim_decoder_seek(SimDecoder *decoder, uint64_t frame)
{
    bool sought = false;
    switch (decoder->codec) {
    case SIM_CODEC_FLAC:
        sought = drflac_seek_to_pcm_frame(decoder->flac, frame);
        break;
    case SIM_CODEC_MP3:
        sought = drmp3_seek_to_pcm_frame(&decoder->mp3, frame);
        break;
    case SIM_CODEC_WAV:
        sought = drwav_seek_to_pcm_frame(&decoder->wav, frame);
        break;
    case SIM_CODEC_MP4:
        sought = sim_mp4_seek(&decoder->mp4, frame);
        break;
    case SIM_CODEC_OPUS:
        sought = sim_opus_seek(&decoder->opus, frame);
        break;
    case SIM_CODEC_VORBIS:
        sought = sim_vorbis_seek(&decoder->vorbis, frame);
        break;
    case SIM_CODEC_QOA: {
        QoaResult result = qoa_seek(&decoder->qoa, (uint32_t)frame);
        sought = result == QOA_OK;
        decoder->qoa_pending = 0;
        break;
    }
    case SIM_CODEC_NONE:
        break;
    }
    if (sought) {
        decoder->frame = frame;
    }
    return sought;
}

void sim_decoder_close(SimDecoder *decoder)
{
    switch (decoder->codec) {
    case SIM_CODEC_FLAC:
        drflac_close(decoder->flac);
        decoder->flac = NULL;
        break;
    case SIM_CODEC_MP3:
        drmp3_uninit(&decoder->mp3);
        break;
    case SIM_CODEC_WAV:
        drwav_uninit(&decoder->wav);
        break;
    case SIM_CODEC_MP4:
        sim_mp4_close(&decoder->mp4);
        break;
    case SIM_CODEC_OPUS:
        sim_opus_close(&decoder->opus);
        break;
    case SIM_CODEC_VORBIS:
        sim_vorbis_close(&decoder->vorbis);
        break;
    case SIM_CODEC_QOA:
        if (decoder->qoa_file != NULL) {
            fclose(decoder->qoa_file);
            decoder->qoa_file = NULL;
        }
        decoder->qoa_pending = 0;
        break;
    case SIM_CODEC_NONE:
        break;
    }
    decoder->codec = SIM_CODEC_NONE;
}

static HalAudioCodec hal_codec(SimCodec codec)
{
    switch (codec) {
    case SIM_CODEC_FLAC:
        return HAL_AUDIO_CODEC_FLAC;
    case SIM_CODEC_MP3:
        return HAL_AUDIO_CODEC_MP3;
    case SIM_CODEC_WAV:
        return HAL_AUDIO_CODEC_WAV;
    case SIM_CODEC_OPUS:
        return HAL_AUDIO_CODEC_OPUS;
    case SIM_CODEC_VORBIS:
        return HAL_AUDIO_CODEC_VORBIS;
    case SIM_CODEC_QOA:
        return HAL_AUDIO_CODEC_QOA;
    case SIM_CODEC_NONE:
    case SIM_CODEC_MP4:
        return HAL_AUDIO_CODEC_UNKNOWN;
    }
    return HAL_AUDIO_CODEC_UNKNOWN;
}

static HalAudioCodec mp4_codec(const SimDecoder *decoder)
{
    return decoder->mp4.track.codec == MP4_CODEC_AAC ? HAL_AUDIO_CODEC_AAC : HAL_AUDIO_CODEC_ALAC;
}

HalAudioFormat sim_decoder_format(const SimDecoder *decoder)
{
    if (decoder->codec == SIM_CODEC_NONE) {
        return (HalAudioFormat){.codec = HAL_AUDIO_CODEC_UNKNOWN};
    }
    return (HalAudioFormat){
        .codec = decoder->codec == SIM_CODEC_MP4 ? mp4_codec(decoder) : hal_codec(decoder->codec),
        .sample_rate = decoder->sample_rate,
        .bits_per_sample = (uint8_t)decoder->bits_per_sample,
        .channels = (uint8_t)decoder->channels,
        .bitrate_kbps = average_kbps((uint32_t)decoder->audio_bytes,
                                     (uint32_t)decoder->total_frames, decoder->sample_rate),
    };
}
