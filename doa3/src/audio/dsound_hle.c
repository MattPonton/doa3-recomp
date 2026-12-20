/**
 * Xbox DirectSound, high level, on OpenAL Soft
 *
 * Replaces the recompiled DSOUND library and the MCPX APU it programmed.
 * The game's sounds play on an OpenAL Soft loopback device; a mixer thread
 * renders it in 512-sample periods and hands each to the real output device
 * (oal_output.c), pacing itself on that device's queue.
 *
 * Voices: one OpenAL source per sound buffer, fed by a buffer callback that
 * reads the buffer's guest memory at the voice's own cursor -- PCM 8/16-bit
 * or Xbox ADPCM, mono or stereo -- and follows the loop region, so
 * GetCurrentPosition, Lock and buffers rewritten while playing (CRI's ADX
 * stream) work as on the hardware. OpenAL resamples (SetFrequency is the
 * source pitch) and, for 3D buffers, positions the voice.
 *
 * Mix bins: a 2D voice's mixbin volumes become a 2x2 matrix from its
 * channels to the left/right outputs, applied in the callback; front, back
 * and 3D-crosstalk bins fold to their side, the centre to both. A 3D voice
 * plays mono through OpenAL's panning, at the level of its loudest output
 * bin. DSMIXBIN_I3DL2 (10) is the send to an EAX reverb set from
 * SetI3DL2Listener. LFE and the effect sends (GP DSP) are not played.
 *
 * Levels follow the console: gain = volume - headroom, in mB, with a 600 mB
 * default headroom on 2D buffers (0 on 3D, mix-in and FX-in buffers), and
 * each bin's own volume on top.
 *
 * Locking: every entry point takes s_lock. The mixer thread holds it across
 * alcRenderSamplesSOFT, so the callbacks (which run inside that call) see
 * voice state the game thread never changes under them.
 *
 * Rollback: a voice is what the game can see of it -- format, data, loop,
 * levels, 3D, and on the lockstep clock its det_* cursor -- plus what is
 * heard: the live cursor the callback advances, its ADPCM block and the
 * OpenAL objects. Snapshots (ds_rollback_*) hold only the former, so they
 * are the same on every machine and every run. While a rollback replays
 * frames (ds_replay_*), the entry points change only the visible state;
 * closing the replay brings the heard voices to it (voices_resync).
 */

#include <windows.h>
#include <mmsystem.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define AL_ALEXT_PROTOTYPES
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>
#include <AL/efx.h>

#include "dsound_hle.h"
#include "oal_output.h"

#pragma comment(lib, "winmm.lib")   /* timeBeginPeriod (mixer thread) */

#define DS_RATE           48000
#define DS_MAX_VOICES     256      /* the MCPX had 256 voices */
#define DS_MAX_BINS       16
#define DS_PERIOD         512      /* frames rendered per mixer step */
#define DS_QUEUE_TARGET   4        /* output periods kept queued (~43 ms) */
#define DS_LEAD_MAX       2400     /* lockstep clock: heard voices ahead of the game, at most */
#define DS_DET_FRAME      800      /* samples per lockstep frame (1/60 s) */
#define ADPCM_BLOCK_BYTES 36       /* per channel */
#define ADPCM_BLOCK_FRAMES 64      /* the header sample + 63 of the 64 nibbles */

typedef struct DsVoice {
    int      used;
    /* format */
    int      adpcm;
    int      channels;
    int      bits;
    uint32_t rate;
    uint32_t frame_bytes;
    int      is3d;
    /* data, in guest memory */
    uint32_t owned_va;          /* allocated with the buffer (CreateSoundBuffer), freed on Release */
    uint32_t data_va;
    uint32_t data_bytes;
    uint32_t total_frames;
    uint32_t loop_start;        /* frames */
    uint32_t loop_length;       /* frames, 0 = to the end */
    /* playback: written by the game thread and the callback */
    uint32_t cursor;            /* next frame the callback reads */
    int      playing;
    int      looping;
    int      al_ended;          /* the callback ran dry; the source is stopping */
    int      adpcm_block;
    int16_t  adpcm_pcm[(ADPCM_BLOCK_FRAMES + 1) * 2];
    /* what the game sees during an online session (ds_det_*) */
    uint32_t det_cursor;
    uint32_t det_frac;
    int      det_playing;
    uint32_t det_played;        /* frames advanced since the cursor was last set */
    /* levels */
    int32_t  volume;            /* mB */
    uint32_t headroom;          /* mB */
    uint32_t frequency;         /* Hz, 0 = the format's */
    int      num_bins;
    uint32_t bins[DS_MAX_BINS];
    int32_t  bin_volume[DS_MAX_BINS];
    float    matrix[2][2];      /* 2D: output side x buffer channel, peak 1 */
    float    dry;               /* direct path level after the matrix */
    float    send;              /* I3DL2 send level */
    /* 3D */
    float    position[3];
    float    velocity[3];
    float    min_distance;
    /* OpenAL objects */
    ALuint   source;
    ALuint   buffer;
    ALuint   direct_filter;
    ALuint   send_filter;
    int      al_is3d;           /* the format the OpenAL buffer callback was made for */
    uint32_t al_rate;
} DsVoice;

static CRITICAL_SECTION s_lock;
static INIT_ONCE  s_lock_once = INIT_ONCE_STATIC_INIT;
static int        s_ready;
static uint8_t   *s_mem;
static ALCdevice  *s_device;
static ALCcontext *s_context;
static ALuint     s_reverb_slot, s_reverb;
static DsVoice    s_voices[DS_MAX_VOICES + 1];   /* handle = index, 0 unused */
static float      s_listener_pos[3], s_listener_vel[3];
static uint32_t   s_i3dl2[12];
static int        s_i3dl2_set;
static int        s_det;
static uint64_t   s_det_frames;                  /* ds_det_frame calls outside replays */
static int64_t    s_det_rendered0;               /* s_rendered at ds_det_begin */
static int        s_gate;                        /* a rollback is replaying frames */
static int        s_gate_fault;
static void      *s_gate_anchor;
static DWORD      s_pin_owner;                   /* ds_rollback_acquire */
static HANDLE     s_mixer;
static volatile LONG s_quit;
static volatile LONG s_out_latency;              /* frames queued on the output device */
static volatile LONG64 s_rendered;               /* frames the mixer has rendered */

/* ---------------------------------------------------------------- helpers */

/* The lock exists before ds_init: the lockstep clock (DOA3_DET_BOOT) and
 * rollback can start before the game creates DirectSound. */
static BOOL CALLBACK lock_init(PINIT_ONCE once, PVOID param, PVOID *ctx)
{
    (void)once; (void)param; (void)ctx;
    InitializeCriticalSection(&s_lock);
    return TRUE;
}

static void lock(void)
{
    InitOnceExecuteOnce(&s_lock_once, lock_init, NULL, NULL);
    EnterCriticalSection(&s_lock);
}

static void unlock(void)
{
    LeaveCriticalSection(&s_lock);
}

/* OpenAL is touched only outside rollback replays: what the replayed frames
 * do is heard once the replay closes (voices_resync). */
static int live(void)
{
    return s_ready && !s_gate;
}

static float mb_to_gain(int32_t mb)
{
    if (mb <= -10000) return 0.0f;
    if (mb >= 0) return 1.0f;
    return powf(10.0f, (float)mb / 2000.0f);
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static DsVoice *voice_get(int h)
{
    if (h <= 0 || h > DS_MAX_VOICES || !s_voices[h].used) return NULL;
    return &s_voices[h];
}

static uint32_t frames_of(const DsVoice *v, uint32_t bytes)
{
    if (v->adpcm) return bytes / (ADPCM_BLOCK_BYTES * (uint32_t)v->channels) * ADPCM_BLOCK_FRAMES;
    return v->frame_bytes ? bytes / v->frame_bytes : 0;
}

static uint32_t bytes_of(const DsVoice *v, uint32_t frames)
{
    if (v->adpcm) return frames / ADPCM_BLOCK_FRAMES * ADPCM_BLOCK_BYTES * (uint32_t)v->channels;
    return frames * v->frame_bytes;
}

/* Where playback wraps (looping) or ends. */
static uint32_t voice_end(const DsVoice *v)
{
    if (v->looping && v->loop_length && v->loop_start + v->loop_length < v->total_frames)
        return v->loop_start + v->loop_length;
    return v->total_frames;
}

static uint32_t voice_loop_start(const DsVoice *v)
{
    return v->loop_start < voice_end(v) ? v->loop_start : 0;
}

/* ---------------------------------------------------------------- Xbox ADPCM
 * IMA ADPCM in 36-byte blocks per channel: a 4-byte header (first sample,
 * step index) and 32 bytes of nibbles, low nibble first; stereo interleaves
 * the channels every 4 bytes. The hardware plays 64 samples per block. */

static const int8_t s_ima_index[16] = { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
static const int16_t s_ima_step[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
    253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
    3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
    11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767
};

static void adpcm_decode_block(const uint8_t *in, int channels, int16_t *out)
{
    int pred[2], index[2], c, g, k;
    const uint8_t *data = in + 4 * channels;
    for (c = 0; c < channels; c++) {
        pred[c] = (int16_t)(in[c * 4] | (in[c * 4 + 1] << 8));
        index[c] = in[c * 4 + 2] > 88 ? 88 : in[c * 4 + 2];
        out[c] = (int16_t)pred[c];
    }
    for (g = 0; g < 8; g++) {
        for (c = 0; c < channels; c++) {
            const uint8_t *b = data + (g * channels + c) * 4;
            for (k = 0; k < 8; k++) {
                int nib = (b[k >> 1] >> ((k & 1) * 4)) & 15;
                int step = s_ima_step[index[c]];
                int diff = step >> 3;
                if (nib & 1) diff += step >> 2;
                if (nib & 2) diff += step >> 1;
                if (nib & 4) diff += step;
                pred[c] += (nib & 8) ? -diff : diff;
                if (pred[c] > 32767) pred[c] = 32767;
                if (pred[c] < -32768) pred[c] = -32768;
                index[c] += s_ima_index[nib];
                if (index[c] < 0) index[c] = 0;
                if (index[c] > 88) index[c] = 88;
                out[(1 + g * 8 + k) * channels + c] = (int16_t)pred[c];
            }
        }
    }
}

int ds_adpcm_decode(const uint8_t *in, uint32_t bytes, int channels, int16_t *out)
{
    int16_t pcm[(ADPCM_BLOCK_FRAMES + 1) * 2];
    uint32_t block = ADPCM_BLOCK_BYTES * (uint32_t)channels, n = 0, off;
    if (!in || !out || channels < 1 || channels > 2) return 0;
    for (off = 0; off + block <= bytes; off += block) {
        adpcm_decode_block(in + off, channels, pcm);
        memcpy(out + (size_t)n * channels, pcm, sizeof(int16_t) * ADPCM_BLOCK_FRAMES * channels);
        n += ADPCM_BLOCK_FRAMES;
    }
    return (int)n;
}

static void voice_fetch(DsVoice *v, uint32_t frame, float *s0, float *s1)
{
    const uint8_t *p = s_mem + v->data_va;
    if (v->adpcm) {
        uint32_t block = frame / ADPCM_BLOCK_FRAMES, i = frame % ADPCM_BLOCK_FRAMES;
        if ((int)block != v->adpcm_block) {
            adpcm_decode_block(p + (size_t)block * ADPCM_BLOCK_BYTES * v->channels, v->channels, v->adpcm_pcm);
            v->adpcm_block = (int)block;
        }
        *s0 = v->adpcm_pcm[i * v->channels] * (1.0f / 32768.0f);
        *s1 = v->channels > 1 ? v->adpcm_pcm[i * v->channels + 1] * (1.0f / 32768.0f) : *s0;
    } else if (v->bits == 16) {
        const int16_t *q = (const int16_t *)(p + (size_t)frame * v->frame_bytes);
        *s0 = q[0] * (1.0f / 32768.0f);
        *s1 = v->channels > 1 ? q[1] * (1.0f / 32768.0f) : *s0;
    } else {
        const uint8_t *q = p + (size_t)frame * v->frame_bytes;
        *s0 = ((int)q[0] - 128) * (1.0f / 128.0f);
        *s1 = v->channels > 1 ? ((int)q[1] - 128) * (1.0f / 128.0f) : *s0;
    }
}

/* ---------------------------------------------------------------- the callback
 * Runs inside alcRenderSamplesSOFT on the mixer thread, under s_lock. Fewer
 * bytes than asked for ends the source. */
static ALsizei AL_APIENTRY voice_callback(ALvoid *user, ALvoid *data, ALsizei size)
{
    DsVoice *v = (DsVoice *)user;
    float *out = (float *)data;
    int stereo_out = !v->is3d;
    int want = size / (int)((stereo_out ? 2 : 1) * sizeof(float));
    int n = 0;

    if (!v->playing || !v->data_va || !v->total_frames) {
        v->playing = 0;     /* nothing to play: it has finished */
        v->al_ended = 1;
        return 0;
    }
    while (n < want) {
        float s0, s1;
        if (v->cursor >= voice_end(v)) {
            if (v->looping) {
                v->cursor = voice_loop_start(v);
            } else {
                v->playing = 0;
                v->cursor = 0;
                break;
            }
        }
        voice_fetch(v, v->cursor, &s0, &s1);
        if (stereo_out) {
            out[0] = v->matrix[0][0] * s0 + v->matrix[0][1] * s1;
            out[1] = v->matrix[1][0] * s0 + v->matrix[1][1] * s1;
            out += 2;
        } else {
            *out++ = s0;
        }
        v->cursor++;
        n++;
    }
    if (n < want) v->al_ended = 1;
    return (ALsizei)(n * (stereo_out ? 2 : 1) * sizeof(float));
}

/* ---------------------------------------------------------------- levels */

static void voice_mix_levels(DsVoice *v)
{
    float m[2][2] = { { 0, 0 }, { 0, 0 } }, peak = 0.0f, loudest = 0.0f, send = 0.0f;
    int i, side, ch;

    for (i = 0; i < v->num_bins; i++) {
        float g = mb_to_gain(v->bin_volume[i]);
        ch = v->channels > 1 ? i % v->channels : 0;
        switch (v->bins[i]) {
        case 0: case 4: case 6: case 8:   /* front, back, 3D front/back left */
            m[0][ch] += g;
            break;
        case 1: case 5: case 7: case 9:   /* the right-hand ones */
            m[1][ch] += g;
            break;
        case 2:                           /* centre */
            m[0][ch] += g * 0.70710678f;
            m[1][ch] += g * 0.70710678f;
            break;
        case 10:                          /* DSMIXBIN_I3DL2 */
            if (g > send) send = g;
            break;
        default:                          /* LFE, FX sends */
            break;
        }
        if (v->bins[i] <= 9 && v->bins[i] != 3 && g > loudest) loudest = g;
    }
    for (side = 0; side < 2; side++)
        for (ch = 0; ch < 2; ch++) {
            m[side][ch] = clampf(m[side][ch], 0.0f, 1.0f);
            if (m[side][ch] > peak) peak = m[side][ch];
        }
    if (v->is3d) {
        v->dry = loudest;
    } else if (peak > 0.0f) {
        for (side = 0; side < 2; side++)
            for (ch = 0; ch < 2; ch++)
                v->matrix[side][ch] = m[side][ch] / peak;
        v->dry = peak;
    } else {
        /* only sent to the reverb: keep a signal for the send */
        memset(v->matrix, 0, sizeof v->matrix);
        if (v->channels > 1) {
            v->matrix[0][0] = v->matrix[1][1] = 1.0f;
        } else {
            v->matrix[0][0] = v->matrix[1][0] = 0.70710678f;
        }
        v->dry = 0.0f;
    }
    v->send = send;
}

static void voice_apply_levels(DsVoice *v)
{
    if (!v->source || !live()) return;
    alSourcef(v->source, AL_GAIN, mb_to_gain(v->volume - (int32_t)v->headroom));
    alFilterf(v->direct_filter, AL_LOWPASS_GAIN, clampf(v->dry, 0.0f, 1.0f));
    alSourcei(v->source, AL_DIRECT_FILTER, (ALint)v->direct_filter);
    alFilterf(v->send_filter, AL_LOWPASS_GAIN, clampf(v->send, 0.0f, 1.0f));
    alSource3i(v->source, AL_AUXILIARY_SEND_FILTER, (ALint)s_reverb_slot, 0, (ALint)v->send_filter);
}

static void voice_apply_pitch(DsVoice *v)
{
    uint32_t hz = v->frequency ? v->frequency : v->rate;
    if (!v->source || !v->rate || !live()) return;
    alSourcef(v->source, AL_PITCH, (float)hz / (float)v->rate);
}

/* DirectSound is left-handed (+z ahead of the default listener), OpenAL
 * right-handed (-z ahead): z changes sign. */
static void voice_apply_3d(DsVoice *v)
{
    if (!v->source || !v->is3d || !live()) return;
    alSource3f(v->source, AL_POSITION, v->position[0], v->position[1], -v->position[2]);
    alSource3f(v->source, AL_VELOCITY, v->velocity[0], v->velocity[1], -v->velocity[2]);
    alSourcef(v->source, AL_REFERENCE_DISTANCE, v->min_distance);
}

/* Start the source if the callback is not already being asked for data. */
static void voice_al_play(DsVoice *v)
{
    ALint state = AL_STOPPED;
    if (!v->source || !live()) return;
    alGetSourcei(v->source, AL_SOURCE_STATE, &state);
    if (state != AL_PLAYING || v->al_ended) {
        v->al_ended = 0;
        alSourcePlay(v->source);
    }
}

/* The voice's OpenAL source, its callback buffer and filters. */
static void voice_open(DsVoice *v)
{
    if (v->source || !live()) return;
    alGetError();
    alGenSources(1, &v->source);
    alGenBuffers(1, &v->buffer);
    alGenFilters(1, &v->direct_filter);
    alGenFilters(1, &v->send_filter);
    if (alGetError() != AL_NO_ERROR) {
        fprintf(stderr, "[DSOUND] OpenAL source creation failed\n");
        if (v->source) alDeleteSources(1, &v->source);
        if (v->buffer) alDeleteBuffers(1, &v->buffer);
        if (v->direct_filter) alDeleteFilters(1, &v->direct_filter);
        if (v->send_filter) alDeleteFilters(1, &v->send_filter);
        v->source = v->buffer = v->direct_filter = v->send_filter = 0;
        return;
    }
    alFilteri(v->direct_filter, AL_FILTER_TYPE, AL_FILTER_LOWPASS);
    alFilterf(v->direct_filter, AL_LOWPASS_GAINHF, 1.0f);
    alFilteri(v->send_filter, AL_FILTER_TYPE, AL_FILTER_LOWPASS);
    alFilterf(v->send_filter, AL_LOWPASS_GAINHF, 1.0f);
    alBufferCallbackSOFT(v->buffer, v->is3d ? AL_FORMAT_MONO_FLOAT32 : AL_FORMAT_STEREO_FLOAT32,
                         (ALsizei)v->rate, voice_callback, v);
    alSourcei(v->source, AL_BUFFER, (ALint)v->buffer);
    v->al_is3d = v->is3d;
    v->al_rate = v->rate;
    if (v->is3d) {
        alSourcei(v->source, AL_SOURCE_RELATIVE, AL_FALSE);
        alSourcef(v->source, AL_ROLLOFF_FACTOR, 1.0f);
        alSourcef(v->source, AL_MAX_DISTANCE, 1.0e9f);
    } else {
        alSourcei(v->source, AL_SOURCE_RELATIVE, AL_TRUE);
        alSourcef(v->source, AL_ROLLOFF_FACTOR, 0.0f);
        alSourcei(v->source, AL_DIRECT_CHANNELS_SOFT, AL_TRUE);
    }
    voice_apply_levels(v);
    voice_apply_pitch(v);
    voice_apply_3d(v);
}

/* Stopping a sound is allowed during a replay: the replayed frames ended it. */
static void voice_close(DsVoice *v)
{
    if (!v->source) return;
    alSourceStop(v->source);
    alSourcei(v->source, AL_BUFFER, 0);
    alDeleteSources(1, &v->source);
    alDeleteBuffers(1, &v->buffer);
    alDeleteFilters(1, &v->direct_filter);
    alDeleteFilters(1, &v->send_filter);
    v->source = v->buffer = v->direct_filter = v->send_filter = 0;
}

/* rollback.50: empties a slot. While a replay runs, what is heard (the
 * OpenAL objects, the live cursor and play state, the ADPCM block) stays in
 * the slot: the replay often frees and remakes a voice that is playing (a
 * sound started in the frames it re-runs), and closing it cut the sound and
 * restarted it at the replay's end, heard as a scratch. voices_resync sorts
 * out what the replay left: kept if the voice is as it was, else stopped,
 * remade or re-seeked. */
static void voice_clear(DsVoice *v)
{
    DsVoice keep;
    if (!s_gate) {
        voice_close(v);
        memset(v, 0, sizeof *v);
        return;
    }
    keep = *v;
    memset(v, 0, sizeof *v);
    v->source = keep.source;
    v->buffer = keep.buffer;
    v->direct_filter = keep.direct_filter;
    v->send_filter = keep.send_filter;
    v->al_is3d = keep.al_is3d;
    v->al_rate = keep.al_rate;
    v->cursor = keep.cursor;
    v->playing = keep.playing;
    v->al_ended = keep.al_ended;
    v->adpcm_block = keep.adpcm_block;
    memcpy(v->adpcm_pcm, keep.adpcm_pcm, sizeof v->adpcm_pcm);
}

/* ---------------------------------------------------------------- buffers */

int ds_buffer_create(uint32_t flags, const DsFormat *fmt, uint32_t data_va, uint32_t data_bytes)
{
    static unsigned s_logged;
    DsVoice *v = NULL;
    int h;

    if (!fmt || !fmt->channels || fmt->channels > 2 || !fmt->rate) return 0;
    if (fmt->tag != WAVE_FORMAT_PCM && fmt->tag != WAVE_FORMAT_XBOX_ADPCM) return 0;
    if (fmt->tag == WAVE_FORMAT_PCM && fmt->bits != 8 && fmt->bits != 16) return 0;
    lock();
    for (h = 1; h <= DS_MAX_VOICES; h++)
        if (!s_voices[h].used) { v = &s_voices[h]; break; }
    if (!v) {
        if (s_gate) s_gate_fault = 1;
        unlock();
        fprintf(stderr, "[DSOUND] out of voices (%d buffers alive)\n", DS_MAX_VOICES);
        return 0;
    }
    voice_clear(v);
    v->used = 1;
    v->adpcm = fmt->tag == WAVE_FORMAT_XBOX_ADPCM;
    v->channels = fmt->channels;
    v->bits = v->adpcm ? 4 : fmt->bits;
    v->rate = fmt->rate;
    v->frame_bytes = v->adpcm ? 0 : (uint32_t)fmt->channels * fmt->bits / 8;
    v->is3d = (flags & DSBCAPS_CTRL3D) && fmt->channels == 1;
    if (!s_gate) v->adpcm_block = -1;
    v->headroom = (flags & (DSBCAPS_MIXIN | DSBCAPS_FXIN)) || (flags & DSBCAPS_CTRL3D) ? 0 : 600;
    v->min_distance = 1.0f;
    /* default mix bins, as DSOUND's for a buffer created without any
     * (0x1F157C): a 3D buffer gets the four 3D bins and the I3DL2 send, all
     * at 0 mB (0x20BBEC); CRI's mono ADX streams are such buffers once
     * ADXXB_SetMono3D (0x191F80) is called. 2D: front left/right. */
    if (v->is3d) {
        v->num_bins = 5;
        v->bins[0] = 6; v->bins[1] = 8; v->bins[2] = 7; v->bins[3] = 9; v->bins[4] = 10;
    } else {
        v->num_bins = 2;
        v->bins[0] = 0; v->bins[1] = 1;
    }
    v->owned_va = data_bytes ? data_va : 0;
    v->data_va = data_va;
    v->data_bytes = data_bytes;
    v->total_frames = frames_of(v, data_bytes);
    voice_mix_levels(v);
    voice_open(v);
    unlock();
    return h;
}

void ds_buffer_destroy(int h)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) voice_clear(v);
    unlock();
}

uint32_t ds_buffer_owned(int h)
{
    DsVoice *v;
    uint32_t va;
    lock();
    v = voice_get(h);
    va = v ? v->owned_va : 0;
    unlock();
    return va;
}

void ds_buffer_data(int h, uint32_t *data_va, uint32_t *data_bytes)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    *data_va = v ? v->data_va : 0;
    *data_bytes = v ? v->data_bytes : 0;
    unlock();
}

void ds_buffer_set_data(int h, uint32_t data_va, uint32_t data_bytes)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->data_va = data_bytes ? data_va : 0;
        v->data_bytes = data_va ? data_bytes : 0;
        v->total_frames = frames_of(v, v->data_bytes);
        v->loop_start = v->loop_length = 0;
        v->det_cursor = v->det_frac = 0;
        v->det_played = 0;
        if (!s_gate) {
            v->cursor = 0;
            v->adpcm_block = -1;
        }
    }
    unlock();
}

uint32_t ds_buffer_set_loop_region(int h, uint32_t start_bytes, uint32_t length_bytes)
{
    DsVoice *v;
    uint32_t hr = 0;
    lock();
    v = voice_get(h);
    if (!v) {
        hr = DSERR_INVALIDCALL;
    } else if (length_bytes && start_bytes + length_bytes > v->data_bytes) {
        hr = DSERR_INVALIDCALL;
    } else {
        v->loop_start = frames_of(v, start_bytes);
        v->loop_length = length_bytes ? frames_of(v, length_bytes) : 0;
    }
    unlock();
    return hr;
}

void ds_buffer_play(int h, uint32_t flags)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->looping = (flags & DSBPLAY_LOOPING) != 0;
        if (flags & DSBPLAY_FROMSTART) v->det_cursor = v->det_frac = v->det_played = 0;
        if (v->det_cursor >= v->total_frames) v->det_cursor = v->det_frac = v->det_played = 0;
        v->det_playing = 1;
        if (!s_gate) {
            if (flags & DSBPLAY_FROMSTART) v->cursor = 0;
            if (v->cursor >= v->total_frames) v->cursor = 0;
            v->playing = 1;
            voice_al_play(v);
        }
    }
    unlock();
}

void ds_buffer_stop(int h)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->det_playing = 0;
        if (!s_gate) {
            v->playing = 0;
            if (v->source) alSourceStop(v->source);
        }
    }
    unlock();
}

/* DSBSTOPEX_RELEASEWAVEFORM lets the sound play out past its loop; anything
 * else stops it now (the envelope release is not modelled). Whether it
 * still plays is what the game sees, as for GetStatus. */
void ds_buffer_stop_ex(int h, uint32_t flags)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v && (flags & DSBSTOPEX_RELEASEWAVEFORM) && (s_det ? v->det_playing : v->playing)) {
        v->looping = 0;
        unlock();
        return;
    }
    unlock();
    ds_buffer_stop(h);
}

uint32_t ds_buffer_status(int h)
{
    DsVoice *v;
    uint32_t status = 0;
    lock();
    v = voice_get(h);
    if (v && (s_det ? v->det_playing : v->playing)) {
        status = DSBSTATUS_PLAYING;
        if (v->looping) status |= DSBSTATUS_LOOPING;
    }
    unlock();
    return status;
}

/* rollback.49: on the lockstep clock a looping PCM buffer (CRI's ADX
 * stream) reports its play cursor up to 100 ms (a quarter of the loop at
 * most) behind the lockstep one. CRI writes up to the reported cursor, and
 * the heard cursor, which only follows the lockstep one to within a few
 * frames (mixer periods, frame pacing), was often behind it: it then played
 * audio CRI had already replaced with the next lap's, heard as static on the
 * music on the rollback clock only. The delay is lockstep state (the same on
 * every machine); it builds up over the first 100 ms after the cursor is set
 * (the position holds still, as if not yet played), never jumps back. */
static uint32_t det_reported(const DsVoice *v)
{
    uint32_t end, ls, len, d;
    if (!v->looping || v->adpcm) return v->det_cursor;
    end = voice_end(v);
    ls = voice_loop_start(v);
    if (end <= ls || v->det_cursor < ls || v->det_cursor >= end) return v->det_cursor;
    len = end - ls;
    d = v->rate / 10;
    if (d > len / 4) d = len / 4;
    if (d > v->det_played) d = v->det_played;
    return v->det_cursor >= ls + d ? v->det_cursor - d : v->det_cursor + len - d;
}

/* The write cursor is the play cursor: the guest may write anywhere. */
void ds_buffer_position(int h, uint32_t *play_bytes, uint32_t *write_bytes)
{
    DsVoice *v;
    uint32_t pos = 0;
    lock();
    v = voice_get(h);
    if (v) pos = bytes_of(v, s_det ? det_reported(v) : v->cursor);
    unlock();
    if (play_bytes) *play_bytes = pos;
    if (write_bytes) *write_bytes = pos;
}

void ds_buffer_set_position(int h, uint32_t play_bytes)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        uint32_t f = frames_of(v, play_bytes);
        if (f >= v->total_frames) f = 0;
        v->det_cursor = f;
        v->det_frac = 0;
        v->det_played = 0;
        if (!s_gate) v->cursor = f;
    }
    unlock();
}

void ds_buffer_set_volume(int h, int32_t volume_mb)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->volume = volume_mb > 0 ? 0 : volume_mb < -10000 ? -10000 : volume_mb;
        voice_apply_levels(v);
    }
    unlock();
}

void ds_buffer_set_headroom(int h, uint32_t headroom_mb)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->headroom = headroom_mb > 10000 ? 10000 : headroom_mb;
        voice_apply_levels(v);
    }
    unlock();
}

void ds_buffer_set_frequency(int h, uint32_t hz)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->frequency = hz;
        voice_apply_pitch(v);
    }
    unlock();
}

void ds_buffer_set_mixbins(int h, const uint32_t *pairs, int count)
{
    DsVoice *v;
    int i;
    lock();
    v = voice_get(h);
    if (v) {
        if (count > DS_MAX_BINS) count = DS_MAX_BINS;
        v->num_bins = count < 0 ? 0 : count;
        for (i = 0; i < v->num_bins; i++) {
            v->bins[i] = pairs[i * 2];
            v->bin_volume[i] = (int32_t)pairs[i * 2 + 1];
        }
        voice_mix_levels(v);
        voice_apply_levels(v);
    }
    unlock();
}

void ds_buffer_set_mixbin_volumes(int h, const uint32_t *pairs, int count)
{
    DsVoice *v;
    int i, j;
    lock();
    v = voice_get(h);
    if (v) {
        for (i = 0; i < count; i++)
            for (j = 0; j < v->num_bins; j++)
                if (v->bins[j] == pairs[i * 2])
                    v->bin_volume[j] = (int32_t)pairs[i * 2 + 1];
        voice_mix_levels(v);
        voice_apply_levels(v);
    }
    unlock();
}

void ds_buffer_set_3d_position(int h, float x, float y, float z)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->position[0] = x; v->position[1] = y; v->position[2] = z;
        voice_apply_3d(v);
    }
    unlock();
}

void ds_buffer_set_3d_velocity(int h, float x, float y, float z)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->velocity[0] = x; v->velocity[1] = y; v->velocity[2] = z;
        voice_apply_3d(v);
    }
    unlock();
}

void ds_buffer_set_min_distance(int h, float distance)
{
    DsVoice *v;
    lock();
    v = voice_get(h);
    if (v) {
        v->min_distance = distance > 0.0f ? distance : 1.0f;
        voice_apply_3d(v);
    }
    unlock();
}

/* ---------------------------------------------------------------- listener */

static void listener_apply(void)
{
    if (!live()) return;
    alListener3f(AL_POSITION, s_listener_pos[0], s_listener_pos[1], -s_listener_pos[2]);
    alListener3f(AL_VELOCITY, s_listener_vel[0], s_listener_vel[1], -s_listener_vel[2]);
}

void ds_listener_set_position(float x, float y, float z)
{
    lock();
    s_listener_pos[0] = x; s_listener_pos[1] = y; s_listener_pos[2] = z;
    listener_apply();
    unlock();
}

void ds_listener_set_velocity(float x, float y, float z)
{
    lock();
    s_listener_vel[0] = x; s_listener_vel[1] = y; s_listener_vel[2] = z;
    listener_apply();
    unlock();
}

/* DSI3DL2LISTENER: lRoom, lRoomHF, flRoomRolloffFactor, flDecayTime,
 * flDecayHFRatio, lReflections, flReflectionsDelay, lReverb, flReverbDelay,
 * flDiffusion, flDensity (both %), flHFReference. EAX reverb is the same
 * model (I3DL2 level 2), with three corrections fitted to the hardware
 * recordings in Cmp/ (Ayane's taunt in 12 areas, 7 rooms, against the dry
 * clip): the console's tail rings 4.3x longer than flDecayTime, its late
 * reverb is 6.2 dB louder and its early reflections 11 dB quieter than
 * EAX's for the same values. flDecayHFRatio is as given: the tail's
 * spectrum up to 16 kHz matches the recordings within 1 dB with it, where
 * the earlier 1.54x left 4-12 kHz 3-4 dB too bright, heard as hiss (the
 * console's reverb runs at 24 kHz, so its tail has little above 8 kHz).
 * Pre-delays are as given. See PORTING_3.1.md. The values are
 * dsound_hle.h's DS_I3DL2_*: d2s.c undoes them for DOA2U's rooms, which
 * were written for DOA2U's own effects image (xtalkamp.bin). */
#define I3DL2_DECAY_SCALE    DS_I3DL2_DECAY_SCALE
#define I3DL2_LATE_MB        DS_I3DL2_LATE_MB
#define I3DL2_REFLECTIONS_MB DS_I3DL2_REFLECTIONS_MB

static void i3dl2_apply(void)
{
    const uint32_t *raw = s_i3dl2;
    float f[12];
    memcpy(f, raw, sizeof f);
    if (live() && s_reverb && s_i3dl2_set) {
        alEffectf(s_reverb, AL_EAXREVERB_GAIN, clampf(mb_to_gain((int32_t)raw[0]), 0.0f, 1.0f));
        alEffectf(s_reverb, AL_EAXREVERB_GAINHF, clampf(mb_to_gain((int32_t)raw[1]), 0.0f, 1.0f));
        alEffectf(s_reverb, AL_EAXREVERB_ROOM_ROLLOFF_FACTOR, clampf(f[2], 0.0f, 10.0f));
        alEffectf(s_reverb, AL_EAXREVERB_DECAY_TIME, clampf(f[3] * I3DL2_DECAY_SCALE, 0.1f, 20.0f));
        alEffectf(s_reverb, AL_EAXREVERB_DECAY_HFRATIO, clampf(f[4], 0.1f, 2.0f));
        alEffectf(s_reverb, AL_EAXREVERB_REFLECTIONS_GAIN,
                  clampf(powf(10.0f, (float)((int32_t)raw[5] + I3DL2_REFLECTIONS_MB) / 2000.0f), 0.0f, 3.16f));
        alEffectf(s_reverb, AL_EAXREVERB_REFLECTIONS_DELAY, clampf(f[6], 0.0f, 0.3f));
        alEffectf(s_reverb, AL_EAXREVERB_LATE_REVERB_GAIN,
                  clampf(powf(10.0f, (float)((int32_t)raw[7] + I3DL2_LATE_MB) / 2000.0f), 0.0f, 10.0f));
        alEffectf(s_reverb, AL_EAXREVERB_LATE_REVERB_DELAY, clampf(f[8], 0.0f, 0.1f));
        alEffectf(s_reverb, AL_EAXREVERB_DIFFUSION, clampf(f[9] / 100.0f, 0.0f, 1.0f));
        alEffectf(s_reverb, AL_EAXREVERB_DENSITY, clampf(f[10] / 100.0f, 0.0f, 1.0f));
        alEffectf(s_reverb, AL_EAXREVERB_HFREFERENCE, clampf(f[11], 1000.0f, 20000.0f));
        alAuxiliaryEffectSloti(s_reverb_slot, AL_EFFECTSLOT_EFFECT, (ALint)s_reverb);
    }
}

void ds_set_i3dl2(const uint32_t raw[12])
{
    lock();
    memcpy(s_i3dl2, raw, sizeof s_i3dl2);
    s_i3dl2_set = 1;
    i3dl2_apply();
    unlock();
}

/* ---------------------------------------------------------------- online sessions */

static void det_advance(DsVoice *v, uint64_t step_q32)
{
    uint64_t pos;
    uint32_t cur, end;
    if (!v->det_playing) return;
    if (!v->total_frames) { v->det_playing = 0; return; }
    pos =(((uint64_t)v->det_cursor << 32) | v->det_frac) + step_q32;
    cur = (uint32_t)(pos >> 32);
    if (v->det_played < 0x40000000u) v->det_played += cur - v->det_cursor;
    v->det_frac = (uint32_t)pos;
    end = voice_end(v);
    if (cur >= end) {
        if (v->looping && end > voice_loop_start(v)) {
            cur = voice_loop_start(v) + (cur - end) % (end - voice_loop_start(v));
        } else {
            v->det_playing = 0;
            cur = 0;
            v->det_frac = 0;
        }
    }
    v->det_cursor = cur;
}

int ds_det_begin(void)
{
    int h;
    lock();
    if (s_det) {
        unlock();
        return 0;
    }
    for (h = 1; h <= DS_MAX_VOICES; h++) {
        DsVoice *v = &s_voices[h];
        if (!v->used) continue;
        v->det_cursor = v->cursor;
        v->det_frac = 0;
        v->det_played = 0;
        v->det_playing = v->playing;
    }
    s_det = 1;
    s_det_frames = 0;
    s_det_rendered0 = InterlockedCompareExchange64(&s_rendered, 0, 0);
    unlock();
    return 1;
}

void ds_det_end(void)
{
    lock();
    s_det = 0;
    unlock();
}

int ds_det_active(void)
{
    int det;
    lock();
    det = s_det;
    unlock();
    return det;
}

/* rollback.49 diagnostic: how far the heard cursor of each looping PCM
 * buffer is ahead of the cursor reported to the game (negative: it plays
 * what the game may already have rewritten), every 10 s. */
static int  s_lag_min = INT_MAX, s_lag_max = INT_MIN, s_lag_voice;
static void stream_lag_sample(void)
{
    int h;
    for (h = 1; h <= DS_MAX_VOICES; h++) {
        const DsVoice *v = &s_voices[h];
        uint32_t ls, end, len;
        int d;
        if (!v->used || !v->looping || v->adpcm || !v->det_playing || !v->playing) continue;
        ls = voice_loop_start(v);
        end = voice_end(v);
        if (end <= ls) continue;
        len = end - ls;
        d = (int)((v->cursor + len - det_reported(v)) % len);
        if (d > (int)len / 2) d -= (int)len;
        if (d < s_lag_min) s_lag_min = d;
        if (d > s_lag_max) s_lag_max = d;
        s_lag_voice = h;
    }
    if (s_det_frames % 600 == 0 && s_lag_voice) {
        fprintf(stderr, "[DSOUND] stream %d: heard cursor %d..%d frames ahead of the reported one (10 s)\n",
                s_lag_voice, s_lag_min, s_lag_max);
        s_lag_min = INT_MAX;
        s_lag_max = INT_MIN;
        s_lag_voice = 0;
    }
}

/* Frames replayed by a rollback were counted when first played. */
/* rollback.53: vertical blanks a frame is held for beyond its own, set by
 * the game's GPU delay loop (sub_0006BF10: Omega's after-image, the
 * explosive walls). On hardware the sound plays on through those blanks, so
 * the lockstep cursors advance a frame for each of them, and the pacing
 * holds the frame for the same time (ds_det_take_held). Before, the pacing
 * held the frame but the lockstep cursors did not move: the heard voices
 * got two frames ahead per held frame, past DS_LEAD_MAX, and the mixer
 * stopped: the sound and picture stuttered on explosive walls. Set and
 * consumed within one frame by the game's own code, so it is lockstep. */
volatile long g_ds_det_held;
static long s_det_held_pace;

void ds_det_frame(void)
{
    int h, n;
    long held = InterlockedExchange(&g_ds_det_held, 0);
    if (held < 0 || held > 4) held = 0;
    lock();
    if (s_det) {
        for (n = 0; n <= held; n++)
            for (h = 1; h <= DS_MAX_VOICES; h++) {
                DsVoice *v = &s_voices[h];
                uint32_t hz;
                if (!v->used) continue;
                hz = v->frequency ? v->frequency : v->rate;
                det_advance(v, ((uint64_t)DS_DET_FRAME * hz << 32) / DS_RATE);
            }
        if (!s_gate) {
            s_det_frames += 1 + (uint64_t)held;
            s_det_held_pace += held;
            stream_lag_sample();
        }
    }
    unlock();
}

int ds_det_take_held(void)
{
    long n;
    lock();
    n = s_det_held_pace;
    s_det_held_pace = 0;
    unlock();
    return (int)n;
}

/* rollback.218: a spectator's game runs unpaced to catch up with the
 * session (netboot_fast_forward), its sound muted meanwhile: the frames,
 * and with them the lockstep cursors, then run far ahead of what the mixer
 * has rendered. Afterwards the lockstep clock's reference is moved so that
 * the two count as level again (the pacing would otherwise run 2 % slow
 * for minutes to close the gap). Wall-clock only; nothing the game sees. */
volatile long g_ds_mute;
void ds_det_reanchor(void)
{
    lock();
    if (s_det)
        s_det_rendered0 = InterlockedCompareExchange64(&s_rendered, 0, 0) - (int64_t)(s_det_frames * DS_DET_FRAME);
    unlock();
}

int ds_det_lead(void)
{
    int64_t lead = 0;
    lock();
    if (s_det)
        lead = (InterlockedCompareExchange64(&s_rendered, 0, 0) - s_det_rendered0)
             - (int64_t)(s_det_frames * DS_DET_FRAME);
    unlock();
    return lead > INT_MAX ? INT_MAX : lead < INT_MIN ? INT_MIN : (int)lead;
}

/* ---------------------------------------------------------------- rollback */

#define DS_SNAP_MAGIC   0x50534448u   /* 'HDSP' */
#define DS_SNAP_VERSION 2u

/* Everything the game can see of a voice, as plain words (floats by their
 * bits), so equal states are equal bytes. */
typedef struct DsSnapVoice {
    uint32_t used, adpcm, channels, bits, rate, frame_bytes, is3d;
    uint32_t owned_va, data_va, data_bytes, total_frames;
    uint32_t loop_start, loop_length, looping;
    uint32_t det_cursor, det_frac, det_playing, det_played;
    int32_t  volume;
    uint32_t headroom, frequency, num_bins;
    uint32_t bins[DS_MAX_BINS];
    int32_t  bin_volume[DS_MAX_BINS];
    uint32_t position[3], velocity[3], min_distance;
} DsSnapVoice;

typedef struct DsSnapshot {
    uint32_t magic, version, bytes, voices;
    uint32_t listener_pos[3], listener_vel[3];
    uint32_t i3dl2_set, i3dl2[12];
    DsSnapVoice voice[DS_MAX_VOICES];   /* handles 1..DS_MAX_VOICES */
} DsSnapshot;

static uint32_t float_bits(float f)
{
    uint32_t u;
    memcpy(&u, &f, sizeof u);
    return u;
}

static float bits_float(uint32_t u)
{
    float f;
    memcpy(&f, &u, sizeof f);
    return f;
}

static int pinned(void)
{
    return s_pin_owner == GetCurrentThreadId();
}

size_t ds_rollback_size(void)
{
    return sizeof(DsSnapshot);
}

/* Holds the engine lock (so the mixer thread waits, at most one render
 * period) until ds_rollback_release on the same thread. Not recursive. */
int ds_rollback_acquire(void)
{
    lock();
    if (s_pin_owner) {
        unlock();
        return 0;
    }
    s_pin_owner = GetCurrentThreadId();
    return 1;
}

int ds_rollback_release(void)
{
    if (!pinned()) return 0;
    s_pin_owner = 0;
    unlock();
    return 1;
}

static void snap_voice(const DsVoice *v, DsSnapVoice *o)
{
    int i;
    memset(o, 0, sizeof *o);
    if (!v->used) return;
    o->used = 1;
    o->adpcm = (uint32_t)v->adpcm;
    o->channels = (uint32_t)v->channels;
    o->bits = (uint32_t)v->bits;
    o->rate = v->rate;
    o->frame_bytes = v->frame_bytes;
    o->is3d = (uint32_t)v->is3d;
    o->owned_va = v->owned_va;
    o->data_va = v->data_va;
    o->data_bytes = v->data_bytes;
    o->total_frames = v->total_frames;
    o->loop_start = v->loop_start;
    o->loop_length = v->loop_length;
    o->looping = (uint32_t)v->looping;
    o->det_cursor = v->det_cursor;
    o->det_frac = v->det_frac;
    o->det_playing = (uint32_t)v->det_playing;
    o->det_played = v->det_played;
    o->volume = v->volume;
    o->headroom = v->headroom;
    o->frequency = v->frequency;
    o->num_bins = (uint32_t)v->num_bins;
    memcpy(o->bins, v->bins, sizeof o->bins);
    memcpy(o->bin_volume, v->bin_volume, sizeof o->bin_volume);
    for (i = 0; i < 3; i++) {
        o->position[i] = float_bits(v->position[i]);
        o->velocity[i] = float_bits(v->velocity[i]);
    }
    o->min_distance = float_bits(v->min_distance);
}

static void snap_capture(DsSnapshot *s)
{
    int h, i;
    memset(s, 0, sizeof *s);
    s->magic = DS_SNAP_MAGIC;
    s->version = DS_SNAP_VERSION;
    s->bytes = (uint32_t)sizeof *s;
    s->voices = DS_MAX_VOICES;
    for (i = 0; i < 3; i++) {
        s->listener_pos[i] = float_bits(s_listener_pos[i]);
        s->listener_vel[i] = float_bits(s_listener_vel[i]);
    }
    s->i3dl2_set = (uint32_t)s_i3dl2_set;
    memcpy(s->i3dl2, s_i3dl2, sizeof s->i3dl2);
    for (h = 1; h <= DS_MAX_VOICES; h++)
        if (s_voices[h].used) snap_voice(&s_voices[h], &s->voice[h - 1]);
}

static int snap_valid(const DsSnapshot *s, size_t bytes)
{
    int h;
    if (!s || bytes != sizeof *s || s->magic != DS_SNAP_MAGIC || s->version != DS_SNAP_VERSION ||
        s->bytes != sizeof *s || s->voices != DS_MAX_VOICES || s->i3dl2_set > 1)
        return 0;
    for (h = 0; h < DS_MAX_VOICES; h++) {
        const DsSnapVoice *o = &s->voice[h];
        if (!o->used) continue;
        if (o->used != 1 || o->adpcm > 1 || o->channels < 1 || o->channels > 2 || !o->rate ||
            o->is3d > 1 || o->looping > 1 || o->det_playing > 1 || o->num_bins > DS_MAX_BINS ||
            o->det_cursor > o->total_frames || o->loop_start > o->total_frames ||
            (o->data_bytes && !o->data_va) || o->data_va >= 0x10000000u ||
            o->data_bytes > 0x10000000u - o->data_va)
            return 0;
        if (o->adpcm ? o->bits != 4 || o->frame_bytes
                     : (o->bits != 8 && o->bits != 16) || o->frame_bytes != o->channels * o->bits / 8)
            return 0;
    }
    return 1;
}

/* What decides where a voice is heard from: unchanged, the live cursor is
 * left alone. */
static int same_playback(const DsSnapVoice *a, const DsSnapVoice *b)
{
    return a->used == b->used && a->data_va == b->data_va && a->data_bytes == b->data_bytes &&
           a->total_frames == b->total_frames && a->loop_start == b->loop_start &&
           a->loop_length == b->loop_length && a->looping == b->looping &&
           a->det_cursor == b->det_cursor && a->det_frac == b->det_frac &&
           a->det_playing == b->det_playing && a->det_played == b->det_played;
}

/* The heard voices follow what the game sees: OpenAL objects for voices
 * that have none, levels, pitch, 3D, and the live cursor and play state from
 * the lockstep ones. Queued output still plays out (a few ms of the old).
 * rollback.47: against `anchor` (the state the replay began from), a voice
 * the replay left exactly as it was is not touched, and one whose playback
 * is unchanged gets its levels without a seek. Re-seeking every playing voice
 * after each rollback (every frame in the sync test) was heard as a
 * crackle on long sounds. */
static void voices_resync(const DsSnapshot *anchor)
{
    int h, i;
    if (!live()) return;
    for (h = 1; h <= DS_MAX_VOICES; h++) {
        DsVoice *v = &s_voices[h];
        DsSnapVoice now;
        int seek = 1;
        if (!v->used) {
            if (v->source) {            /* freed by the replay: stop it now */
                voice_close(v);
                memset(v, 0, sizeof *v);
            }
            continue;
        }
        if (v->source && (v->al_is3d != v->is3d || v->al_rate != v->rate))
            voice_close(v);             /* remade with another format */
        if (anchor && v->source && s_det) {
            snap_voice(v, &now);
            if (!memcmp(&now, &anchor->voice[h - 1], sizeof now)) continue;
            seek = !same_playback(&now, &anchor->voice[h - 1]);
        }
        voice_open(v);
        voice_apply_levels(v);
        voice_apply_pitch(v);
        voice_apply_3d(v);
        if (!seek) continue;
        if (s_det) {
            v->cursor = v->det_cursor;
            v->playing = v->det_playing;
        }
        v->adpcm_block = -1;
        if (v->playing) {
            voice_al_play(v);
        } else if (v->source) {
            alSourceStop(v->source);
        }
    }
    if (anchor) {
        for (i = 0; i < 3; i++)
            if (anchor->listener_pos[i] != float_bits(s_listener_pos[i]) ||
                anchor->listener_vel[i] != float_bits(s_listener_vel[i]))
                break;
        if (i < 3) listener_apply();
        if (anchor->i3dl2_set != (uint32_t)s_i3dl2_set ||
            memcmp(anchor->i3dl2, s_i3dl2, sizeof s_i3dl2))
            i3dl2_apply();
        return;
    }
    listener_apply();
    i3dl2_apply();
}

int ds_rollback_capture(void *out, size_t bytes)
{
    if (!out || bytes != sizeof(DsSnapshot) || !pinned() || !s_det) return 0;
    snap_capture((DsSnapshot *)out);
    return 1;
}

int ds_rollback_validate(const void *in, size_t bytes)
{
    return pinned() && s_det && snap_valid((const DsSnapshot *)in, bytes);
}

int ds_rollback_can_restore(void)
{
    return pinned() && s_det && s_gate && !s_gate_fault;
}

/* A voice keeps its OpenAL objects and heard state through the replay
 * (voice_clear); the replay's end decides what to keep. */
int ds_rollback_restore(const void *in, size_t bytes)
{
    const DsSnapshot *s = (const DsSnapshot *)in;
    int h, i;
    if (!ds_rollback_can_restore() || !snap_valid(s, bytes)) return 0;
    for (i = 0; i < 3; i++) {
        s_listener_pos[i] = bits_float(s->listener_pos[i]);
        s_listener_vel[i] = bits_float(s->listener_vel[i]);
    }
    s_i3dl2_set = (int)s->i3dl2_set;
    memcpy(s_i3dl2, s->i3dl2, sizeof s_i3dl2);
    for (h = 1; h <= DS_MAX_VOICES; h++) {
        DsVoice *v = &s_voices[h];
        const DsSnapVoice *o = &s->voice[h - 1];
        if (!o->used) {
            if (v->used) voice_clear(v);
            continue;
        }
        if (!v->used || v->adpcm != (int)o->adpcm || v->channels != (int)o->channels ||
            v->bits != (int)o->bits || v->rate != o->rate || v->is3d != (int)o->is3d) {
            voice_clear(v);
            v->used = 1;
            v->adpcm = (int)o->adpcm;
            v->channels = (int)o->channels;
            v->bits = (int)o->bits;
            v->rate = o->rate;
            v->is3d = (int)o->is3d;
        }
        v->frame_bytes = o->frame_bytes;
        v->owned_va = o->owned_va;
        v->data_va = o->data_va;
        v->data_bytes = o->data_bytes;
        v->total_frames = o->total_frames;
        v->loop_start = o->loop_start;
        v->loop_length = o->loop_length;
        v->looping = (int)o->looping;
        v->det_cursor = o->det_cursor;
        v->det_frac = o->det_frac;
        v->det_playing = (int)o->det_playing;
        v->det_played = o->det_played;
        v->volume = o->volume;
        v->headroom = o->headroom;
        v->frequency = o->frequency;
        v->num_bins = (int)o->num_bins;
        memcpy(v->bins, o->bins, sizeof v->bins);
        memcpy(v->bin_volume, o->bin_volume, sizeof v->bin_volume);
        for (i = 0; i < 3; i++) {
            v->position[i] = bits_float(o->position[i]);
            v->velocity[i] = bits_float(o->velocity[i]);
        }
        v->min_distance = bits_float(o->min_distance);
        v->adpcm_block = -1;   /* the data under the live cursor may have changed */
        voice_mix_levels(v);
    }
    return 1;
}

static DsSnapshot s_gate_anchor_buf;
static void gate_close(void)
{
    s_gate = s_gate_fault = 0;
    voices_resync((const DsSnapshot *)s_gate_anchor);
    s_gate_anchor = NULL;
}

/* Opens the replay gate and remembers where it started; needs the pin. */
int ds_replay_begin(void)
{
    if (s_gate || !pinned() || !s_det) return 0;
    s_gate_anchor = &s_gate_anchor_buf;
    snap_capture((DsSnapshot *)s_gate_anchor);
    s_gate = 1;
    s_gate_fault = 0;
    return 1;
}

/* Closes the gate only if the replay came back to exactly the state it
 * started from (an unchanged-input round trip); `cancel` also allows it after
 * a fault, once the caller has restored its whole checkpoint. On failure the
 * gate stays shut. */
int ds_replay_end(int cancel)
{
    DsSnapshot *now;
    int same;
    if (!s_gate || !pinned() || (s_gate_fault && !cancel)) return 0;
    now = (DsSnapshot *)malloc(sizeof *now);
    if (!now) return 0;
    snap_capture(now);
    same = !memcmp(now, s_gate_anchor, sizeof *now);
    free(now);
    if (!same) return 0;
    gate_close();
    return 1;
}

/* Closes the gate at a different, restored state (a state load or a
 * corrected rollback). */
int ds_replay_commit(void)
{
    if (!s_gate || !pinned() || s_gate_fault) return 0;
    gate_close();
    return 1;
}

int ds_stream_ranges(uint32_t *va, uint32_t *bytes, int max, uint32_t max_total)
{
    int h, n = 0;
    uint64_t total = 0;
    lock();
    if (s_det) {
        for (h = 1; h <= DS_MAX_VOICES; h++) {
            const DsVoice *v = &s_voices[h];
            if (!v->used || !v->looping || !v->det_playing || v->adpcm || !v->data_va || !v->data_bytes)
                continue;
            if (n >= max || (total += v->data_bytes) > max_total) {
                n = 0;
                break;
            }
            va[n] = v->data_va;
            bytes[n] = v->data_bytes;
            n++;
        }
    }
    unlock();
    return n;
}

/* ---------------------------------------------------------------- movie audio */

#define MOVIE_BUF_FRAMES 2048
#define MOVIE_NUM_BUFS   4

static struct {
    int      active;
    ALuint   source;
    ALuint   bufs[MOVIE_NUM_BUFS];
    ALsizei  frames[MOVIE_NUM_BUFS];
    ALuint   free_bufs[MOVIE_NUM_BUFS];
    int      num_free;
    uint64_t frames_unqueued;
} s_movie;

static void movie_reclaim(void)
{
    ALint processed = 0;
    alGetSourcei(s_movie.source, AL_BUFFERS_PROCESSED, &processed);
    while (processed-- > 0) {
        ALuint id = 0;
        int i;
        alSourceUnqueueBuffers(s_movie.source, 1, &id);
        for (i = 0; i < MOVIE_NUM_BUFS; i++)
            if (s_movie.bufs[i] == id) { s_movie.frames_unqueued += (uint64_t)s_movie.frames[i]; break; }
        s_movie.free_bufs[s_movie.num_free++] = id;
    }
}

int audio_movie_start(void)
{
    int i, ok = 0;
    lock();
    if (s_movie.active) {
        ok = 1;
    } else if (s_ready) {
        memset(&s_movie, 0, sizeof s_movie);
        alGetError();
        alGenSources(1, &s_movie.source);
        alGenBuffers(MOVIE_NUM_BUFS, s_movie.bufs);
        if (alGetError() == AL_NO_ERROR) {
            alSourcei(s_movie.source, AL_DIRECT_CHANNELS_SOFT, AL_TRUE);
            alSourcei(s_movie.source, AL_SOURCE_RELATIVE, AL_TRUE);
            alSourcef(s_movie.source, AL_ROLLOFF_FACTOR, 0.0f);
            for (i = 0; i < MOVIE_NUM_BUFS; i++)
                s_movie.free_bufs[s_movie.num_free++] = s_movie.bufs[i];
            s_movie.active = ok = 1;
        }
    }
    unlock();
    return ok;
}

/* The movie stream plays until its queue runs out; end_of_stream needs no
 * marking (XAudio2 wanted XAUDIO2_END_OF_STREAM). */
int audio_movie_submit(const int16_t *samples, int num_samples, int end_of_stream)
{
    ALuint id;
    ALint state = AL_STOPPED;
    int ok = 0;
    (void)end_of_stream;
    if (!samples || num_samples <= 0 || num_samples > MOVIE_BUF_FRAMES) return 0;
    lock();
    if (s_movie.active) {
        movie_reclaim();
        if (s_movie.num_free) {
            int i;
            id = s_movie.free_bufs[--s_movie.num_free];
            alBufferData(id, AL_FORMAT_STEREO16, samples,
                         (ALsizei)((size_t)num_samples * 2 * sizeof(int16_t)), DS_RATE);
            for (i = 0; i < MOVIE_NUM_BUFS; i++)
                if (s_movie.bufs[i] == id) { s_movie.frames[i] = num_samples; break; }
            alSourceQueueBuffers(s_movie.source, 1, &id);
            alGetSourcei(s_movie.source, AL_SOURCE_STATE, &state);
            if (state != AL_PLAYING)
                alSourcePlay(s_movie.source);
            ok = 1;
        }
    }
    unlock();
    return ok;
}

/* Frames heard since audio_movie_start: the buffers taken back plus the
 * position inside the queue, less what is still waiting in the output
 * device's queue while the stream plays (the movie clock follows this). */
uint64_t audio_movie_samples_played(void)
{
    ALint offset = 0, state = AL_STOPPED;
    uint64_t played = 0;
    lock();
    if (s_movie.active) {
        movie_reclaim();
        alGetSourcei(s_movie.source, AL_SAMPLE_OFFSET, &offset);
        alGetSourcei(s_movie.source, AL_SOURCE_STATE, &state);
        played = s_movie.frames_unqueued + (uint64_t)(offset > 0 ? offset : 0);
        if (state == AL_PLAYING) {
            uint64_t latency = (uint64_t)s_out_latency;
            played = played > latency ? played - latency : 0;
        }
    }
    unlock();
    return played;
}

void audio_movie_stop(void)
{
    lock();
    if (s_movie.active) {
        alSourceStop(s_movie.source);
        alSourcei(s_movie.source, AL_BUFFER, 0);
        alDeleteSources(1, &s_movie.source);
        alDeleteBuffers(MOVIE_NUM_BUFS, s_movie.bufs);
        memset(&s_movie, 0, sizeof s_movie);
    }
    unlock();
}

/* ---------------------------------------------------------------- menu sound */

/* 2.0.1.36: one sound at a time, read at its own rate (step in 1/65536
 * frames) and added to the finished mix; s_lock guards it */
static const int16_t *s_ui_pcm;
static uint32_t s_ui_frames, s_ui_step;
static uint64_t s_ui_pos;
static int      s_ui_ch;
static float    s_ui_gain;

void ds_ui_sound_play(const int16_t *pcm, uint32_t frames, int channels, uint32_t rate, float gain)
{
    lock();
    s_ui_pcm = pcm && frames && rate && (channels == 1 || channels == 2) ? pcm : NULL;
    s_ui_frames = frames;
    s_ui_ch = channels;
    s_ui_step = (uint32_t)(((uint64_t)rate << 16) / DS_RATE);
    s_ui_pos = 0;
    s_ui_gain = gain < 0.0f ? 0.0f : gain > 1.0f ? 1.0f : gain;
    unlock();
}

static void ui_sound_mix(int16_t *buf, int frames)   /* lock held */
{
    int i, c;
    if (!s_ui_pcm) return;
    for (i = 0; i < frames; i++) {
        uint32_t f = (uint32_t)(s_ui_pos >> 16);
        float t = (float)(s_ui_pos & 0xFFFF) * (1.0f / 65536.0f);
        if (f >= s_ui_frames) { s_ui_pcm = NULL; return; }
        for (c = 0; c < 2; c++) {
            int sc = s_ui_ch > 1 ? c : 0;
            float a = s_ui_pcm[(size_t)f * s_ui_ch + sc];
            float b = f + 1 < s_ui_frames ? s_ui_pcm[(size_t)(f + 1) * s_ui_ch + sc] : a;
            int v = buf[i * 2 + c] + (int)((a + (b - a) * t) * s_ui_gain);
            buf[i * 2 + c] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
        }
        s_ui_pos += s_ui_step;
    }
}

/* ---------------------------------------------------------------- mixer thread */

static DWORD WINAPI mixer_thread(LPVOID param)
{
    static int16_t buf[DS_PERIOD * 2];
    LARGE_INTEGER freq, t0, now;
    uint64_t rendered = 0;
    int out;
    (void)param;

    timeBeginPeriod(1);
    out = oal_init();
    if (!out)
        fprintf(stderr, "[DSOUND] no audio output; the game's sounds still run, unheard\n");
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);
    while (!s_quit) {
        out = oal_service_device_switch();
        if (out) {
            /* Pace on the consumer: the device drains exactly 48 kHz, so
             * waiting for a free slot keeps the voices in real time. */
            int queued = oal_queued();
            InterlockedExchange(&s_out_latency, (LONG)(queued > 0 ? queued : 0) * DS_PERIOD);
            if (queued >= DS_QUEUE_TARGET) { Sleep(1); continue; }
        } else {
            QueryPerformanceCounter(&now);
            if (rendered >= (uint64_t)(now.QuadPart - t0.QuadPart) * DS_RATE / (uint64_t)freq.QuadPart) {
                Sleep(1);
                continue;
            }
        }
        lock();
        /* rollback.50: no rendering while a replay runs: restore and the
         * replayed frames rewrite the voices the callbacks read (a voice
         * remade or reverted for a few ms played the wrong data). The queue
         * holds ~43 ms; a replay takes a few. */
        if (s_gate) {
            unlock();
            Sleep(1);
            continue;
        }
        /* rollback.51: on the lockstep clock the heard voices may not run
         * more than DS_LEAD_MAX ahead of what the game has played. When the
         * frames come slower than 60 a second (the depth-6 sync test ran at
         * ~57), the frame pacing cannot catch up, the heard cursors drifted
         * without bound ahead of the lockstep ones, and the music played
         * parts of its ring CRI had not decoded yet. Holding the mixer
         * instead lets the output run short (gaps, counted as starved). */
        if (s_det && (InterlockedCompareExchange64(&s_rendered, 0, 0) - s_det_rendered0)
                     - (int64_t)(s_det_frames * DS_DET_FRAME) >= DS_LEAD_MAX) {
            unlock();
            Sleep(1);
            continue;
        }
        alcRenderSamplesSOFT(s_device, buf, DS_PERIOD);
        if (g_ds_mute) memset(buf, 0, sizeof buf);   /* rollback.218: a spectator catching up */
        ui_sound_mix(buf, DS_PERIOD);                 /* 2.0.1.36: a notice's sound */
        unlock();
        rendered += DS_PERIOD;
        InterlockedExchangeAdd64(&s_rendered, DS_PERIOD);
        if (out) {
            oal_submit_samples(buf, DS_PERIOD);
        }
    }
    if (out) oal_shutdown();
    timeEndPeriod(1);
    return 0;
}

/* ---------------------------------------------------------------- lifetime */

int ds_init(uint8_t *mem_base)
{
    ALCint attrs[] = {
        ALC_FORMAT_CHANNELS_SOFT, ALC_STEREO_SOFT,
        ALC_FORMAT_TYPE_SOFT, ALC_SHORT_SOFT,
        ALC_FREQUENCY, DS_RATE,
        ALC_MONO_SOURCES, DS_MAX_VOICES,
        ALC_STEREO_SOURCES, DS_MAX_VOICES / 2,
        ALC_MAX_AUXILIARY_SENDS, 1,
        ALC_HRTF_SOFT, ALC_FALSE,
        ALC_OUTPUT_LIMITER_SOFT, ALC_FALSE,
        0
    };

    InitOnceExecuteOnce(&s_lock_once, lock_init, NULL, NULL);
    s_mem = mem_base;
    /* 3D voices go through OpenAL Soft's HRTF; 2D voices play direct and
     * skip it. */
    attrs[13] = ALC_TRUE;

    s_device = alcLoopbackOpenDeviceSOFT(NULL);
    if (!s_device || !alcIsRenderFormatSupportedSOFT(s_device, DS_RATE, ALC_STEREO_SOFT, ALC_SHORT_SOFT)) {
        fprintf(stderr, "[DSOUND] OpenAL Soft loopback device unavailable; no sound\n");
        if (s_device) alcCloseDevice(s_device);
        s_device = NULL;
        return 0;
    }
    s_context = alcCreateContext(s_device, attrs);
    if (!s_context || !alcMakeContextCurrent(s_context)) {
        fprintf(stderr, "[DSOUND] OpenAL Soft context creation failed; no sound\n");
        if (s_context) alcDestroyContext(s_context);
        alcCloseDevice(s_device);
        s_context = NULL;
        s_device = NULL;
        return 0;
    }
    alDistanceModel(AL_INVERSE_DISTANCE_CLAMPED);   /* DirectSound's rolloff */
    alGetError();
    alGenAuxiliaryEffectSlots(1, &s_reverb_slot);
    alGenEffects(1, &s_reverb);
    if (alGetError() == AL_NO_ERROR) {
        alEffecti(s_reverb, AL_EFFECT_TYPE, AL_EFFECT_EAXREVERB);
        /* silent until the game sets a room */
        alEffectf(s_reverb, AL_EAXREVERB_GAIN, 0.0f);
        alAuxiliaryEffectSloti(s_reverb_slot, AL_EFFECTSLOT_EFFECT, (ALint)s_reverb);
    } else {
        fprintf(stderr, "[DSOUND] EAX reverb unavailable; I3DL2 rooms are dry\n");
        s_reverb_slot = s_reverb = 0;
    }
    s_ready = 1;
    {
        ALCint hrtf_on = 0;
        alcGetIntegerv(s_device, ALC_HRTF_SOFT, 1, &hrtf_on);
        fprintf(stderr, "[DSOUND] OpenAL Soft %s, %d voices, 48 kHz stereo%s\n",
                alGetString(AL_VERSION), DS_MAX_VOICES, hrtf_on ? ", HRTF" : "");
    }

    s_mixer = CreateThread(NULL, 0, mixer_thread, NULL, 0, NULL);
    if (s_mixer) SetThreadPriority(s_mixer, THREAD_PRIORITY_HIGHEST);
    return 1;
}

void ds_shutdown(void)
{
    int h;
    if (!s_ready) return;
    InterlockedExchange(&s_quit, 1);
    if (s_mixer) {
        WaitForSingleObject(s_mixer, 2000);
        CloseHandle(s_mixer);
        s_mixer = NULL;
    }
    audio_movie_stop();
    for (h = 1; h <= DS_MAX_VOICES; h++) ds_buffer_destroy(h);
    lock();
    if (s_reverb_slot) alDeleteAuxiliaryEffectSlots(1, &s_reverb_slot);
    if (s_reverb) alDeleteEffects(1, &s_reverb);
    alcMakeContextCurrent(NULL);
    alcDestroyContext(s_context);
    alcCloseDevice(s_device);
    s_context = NULL;
    s_device = NULL;
    s_ready = 0;
    unlock();
}
