/*
 * vl_audio_native.c - Real-time Linux audio stream output via dlopen("libasound.so.2")
 *                     (works seamlessly on PipeWire via pipewire-alsa and native ALSA),
 *                     with automatic headless Null-sink fallback when no audio daemon is active.
 */

#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

#define VL_AUDIO_MAX_STREAMS 8
#define VL_AUDIO_BACKEND_NULL 0u
#define VL_AUDIO_BACKEND_ALSA 1u

/* Minimal ALSA PCM constants (avoids requiring alsa-lib headers at compile time) */
#define VL_SND_PCM_STREAM_PLAYBACK      0
#define VL_SND_PCM_NONBLOCK             0x00000001
#define VL_SND_PCM_FORMAT_FLOAT_LE      14
#define VL_SND_PCM_ACCESS_RW_INTERLEAVED 3

typedef struct snd_pcm snd_pcm_t;
typedef long snd_pcm_sframes_t;
typedef unsigned long snd_pcm_uframes_t;

typedef int (*pfn_snd_pcm_open)(snd_pcm_t**, const char*, int, int);
typedef int (*pfn_snd_pcm_close)(snd_pcm_t*);
typedef int (*pfn_snd_pcm_set_params)(snd_pcm_t*, int, int, unsigned int, unsigned int, int, unsigned int);
typedef snd_pcm_sframes_t (*pfn_snd_pcm_writei)(snd_pcm_t*, const void*, snd_pcm_uframes_t);
typedef int (*pfn_snd_pcm_recover)(snd_pcm_t*, int, int);
typedef int (*pfn_snd_pcm_prepare)(snd_pcm_t*);

typedef struct {
    int                     loaded;
    int                     available;
    void*                   dl;
    pfn_snd_pcm_open        pcm_open;
    pfn_snd_pcm_close       pcm_close;
    pfn_snd_pcm_set_params  pcm_set_params;
    pfn_snd_pcm_writei      pcm_writei;
    pfn_snd_pcm_recover     pcm_recover;
    pfn_snd_pcm_prepare     pcm_prepare;
} VLAlsaApi;

typedef struct {
    int        in_use;
    uint32_t   gen;
    uint32_t   backend;
    uint32_t   sample_rate;
    uint32_t   channels;
    uint64_t   frames_written;
    float      last_peak;
    snd_pcm_t* pcm;
} VLAudioStream;

static VLAlsaApi     g_alsa = {0};
static VLAudioStream g_streams[VL_AUDIO_MAX_STREAMS];

static void vl_alsa_ensure_loaded(void) {
    if (g_alsa.loaded) return;
    g_alsa.loaded = 1;
    g_alsa.dl = dlopen("libasound.so.2", RTLD_LAZY | RTLD_LOCAL);
    if (!g_alsa.dl) return;

    g_alsa.pcm_open       = (pfn_snd_pcm_open)dlsym(g_alsa.dl, "snd_pcm_open");
    g_alsa.pcm_close      = (pfn_snd_pcm_close)dlsym(g_alsa.dl, "snd_pcm_close");
    g_alsa.pcm_set_params = (pfn_snd_pcm_set_params)dlsym(g_alsa.dl, "snd_pcm_set_params");
    g_alsa.pcm_writei     = (pfn_snd_pcm_writei)dlsym(g_alsa.dl, "snd_pcm_writei");
    g_alsa.pcm_recover    = (pfn_snd_pcm_recover)dlsym(g_alsa.dl, "snd_pcm_recover");
    g_alsa.pcm_prepare    = (pfn_snd_pcm_prepare)dlsym(g_alsa.dl, "snd_pcm_prepare");

    if (g_alsa.pcm_open && g_alsa.pcm_close && g_alsa.pcm_set_params &&
        g_alsa.pcm_writei && g_alsa.pcm_recover && g_alsa.pcm_prepare) {
        g_alsa.available = 1;
    }
}

static VLAudioStream* vl_audio_get(uint64_t handle) {
    uint32_t idx = (uint32_t)(handle & 0xFFFFFFFFu);
    uint32_t gen = (uint32_t)(handle >> 32u);
    if (idx >= VL_AUDIO_MAX_STREAMS) return NULL;
    if (!g_streams[idx].in_use || g_streams[idx].gen != gen) return NULL;
    return &g_streams[idx];
}

/*
 * Opens a real-time stereo/mono f32 audio output stream.
 * If force_null != 0 or no ALSA/PipeWire device is reachable, cleanly opens a Null sink.
 */
int32_t vl_audio_open(uint32_t sample_rate, uint32_t channels, uint32_t force_null, uint64_t* out_handle) {
    if (!out_handle || sample_rate < 8000u || sample_rate > 192000u || channels < 1u || channels > 8u) {
        return -2;
    }
    int slot = -1;
    for (int i = 0; i < VL_AUDIO_MAX_STREAMS; i++) {
        if (!g_streams[i].in_use) { slot = i; break; }
    }
    if (slot < 0) return -11;

    VLAudioStream* st = &g_streams[slot];
    uint32_t next_gen = st->gen + 1u;
    if (next_gen == 0u) next_gen = 1u;
    memset(st, 0, sizeof(*st));
    st->in_use = 1;
    st->gen = next_gen;
    st->sample_rate = sample_rate;
    st->channels = channels;
    st->backend = VL_AUDIO_BACKEND_NULL;

    if (!force_null) {
        vl_alsa_ensure_loaded();
        if (g_alsa.available) {
            snd_pcm_t* pcm = NULL;
            const char* dev_names[2] = { "pipewire", "default" };
            for (int d = 0; d < 2; d++) {
                if (g_alsa.pcm_open(&pcm, dev_names[d], VL_SND_PCM_STREAM_PLAYBACK, VL_SND_PCM_NONBLOCK) == 0 && pcm) {
                    if (g_alsa.pcm_set_params(pcm, VL_SND_PCM_FORMAT_FLOAT_LE,
                                              VL_SND_PCM_ACCESS_RW_INTERLEAVED,
                                              channels, sample_rate, 1, 50000u) == 0) {
                        g_alsa.pcm_prepare(pcm);
                        st->pcm = pcm;
                        st->backend = VL_AUDIO_BACKEND_ALSA;
                        break;
                    }
                    g_alsa.pcm_close(pcm);
                    pcm = NULL;
                }
            }
        }
    }

    *out_handle = ((uint64_t)st->gen << 32u) | (uint64_t)(uint32_t)slot;
    return 0;
}

int32_t vl_audio_write_f32(uint64_t handle, const float* samples, uint32_t frame_count, uint32_t* out_written) {
    VLAudioStream* st = vl_audio_get(handle);
    if (!st) return -3;
    if (!samples && frame_count > 0u) return -2;

    float peak = 0.0f;
    uint32_t total_samples = frame_count * st->channels;
    for (uint32_t i = 0; i < total_samples; i++) {
        float v = samples[i];
        if (v < 0.0f) v = -v;
        if (v > peak) peak = v;
    }
    st->last_peak = peak;

    uint32_t written = frame_count;
    if (st->backend == VL_AUDIO_BACKEND_ALSA && st->pcm && frame_count > 0u) {
        snd_pcm_sframes_t res = g_alsa.pcm_writei(st->pcm, samples, (snd_pcm_uframes_t)frame_count);
        if (res < 0) {
            int rec = g_alsa.pcm_recover(st->pcm, (int)res, 1);
            if (rec == 0) {
                res = g_alsa.pcm_writei(st->pcm, samples, (snd_pcm_uframes_t)frame_count);
            }
        }
        written = (res > 0) ? (uint32_t)res : 0u;
    }

    st->frames_written += written;
    if (out_written) *out_written = written;
    return 0;
}

uint32_t vl_audio_backend_kind(uint64_t handle) {
    VLAudioStream* st = vl_audio_get(handle);
    return st ? st->backend : 0u;
}

uint64_t vl_audio_frames_written(uint64_t handle) {
    VLAudioStream* st = vl_audio_get(handle);
    return st ? st->frames_written : 0u;
}

float vl_audio_last_peak(uint64_t handle) {
    VLAudioStream* st = vl_audio_get(handle);
    return st ? st->last_peak : 0.0f;
}

int32_t vl_audio_close(uint64_t handle) {
    VLAudioStream* st = vl_audio_get(handle);
    if (!st) return -3;
    if (st->pcm && g_alsa.pcm_close) {
        g_alsa.pcm_close(st->pcm);
        st->pcm = NULL;
    }
    st->in_use = 0;
    return 0;
}
