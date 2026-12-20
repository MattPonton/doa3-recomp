/**
 * Xbox DirectSound, high level, on OpenAL Soft
 *
 * The game's DirectSound entry points (recomp_dsound.c) land here instead of
 * the recompiled DSOUND library, which drove the MCPX APU. Each sound
 * buffer is an OpenAL source whose samples come from a buffer callback that
 * reads the buffer's guest memory as the hardware voice did, so play
 * cursors, loop regions and buffers the game rewrites while they play all
 * behave as on the console.
 *
 * Every function here is called from the game thread and takes the engine
 * lock; the mixer thread renders under the same lock.
 */
#ifndef DSOUND_HLE_H
#define DSOUND_HLE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Xbox DirectSound constants the game uses */
#define DSBCAPS_CTRL3D                0x00000010u
#define DSBCAPS_MIXIN                 0x00002000u
#define DSBCAPS_FXIN                  0x00080000u
#define DSBPLAY_LOOPING               0x00000001u
#define DSBPLAY_FROMSTART             0x00000002u
#define DSBSTOPEX_ENVELOPE            0x00000001u
#define DSBSTOPEX_RELEASEWAVEFORM     0x00000002u
#define DSBSTATUS_PLAYING             0x00000001u
#define DSBSTATUS_LOOPING             0x00000004u
#define DSBLOCK_FROMWRITECURSOR       0x00000001u
#define DSBLOCK_ENTIREBUFFER          0x00000002u
#define DSERR_INVALIDCALL             0x88780032u
#define DSERR_OUTOFMEMORY             0x8007000Eu
#define DSERR_GENERIC                 0x80004005u
#ifndef WAVE_FORMAT_PCM
#define WAVE_FORMAT_PCM               0x0001u
#endif
#define WAVE_FORMAT_XBOX_ADPCM        0x0069u

/* WAVEFORMATEX fields the voices need */
typedef struct DsFormat {
    uint16_t tag;
    uint16_t channels;
    uint32_t rate;
    uint16_t block_align;
    uint16_t bits;
} DsFormat;

/* `mem_base` is where guest address 0 is mapped in the host. Opens the
 * loopback device the game's sounds play on and starts the mixer thread,
 * which owns the real output device (oal_output.c). Returns 1 on success. */
int  ds_init(uint8_t *mem_base);
void ds_shutdown(void);

/* 2.0.1.36: Xbox ADPCM (tag 0x69) to 16-bit PCM, ADPCM_BLOCK_FRAMES (64)
 * frames a block like the game's voices; `out` holds bytes / (36 * channels)
 * * 64 * channels samples. Returns the frames written. */
int  ds_adpcm_decode(const uint8_t *in, uint32_t bytes, int channels, int16_t *out);
/* 2.0.1.36: a menu sound (the notices') mixed over the output, outside the
 * game's voices and the rollback; `pcm` stays the caller's and must live on.
 * A new one replaces the one playing. gain 0..1 (the master volume is on top). */
void ds_ui_sound_play(const int16_t *pcm, uint32_t frames, int channels, uint32_t rate, float gain);

/* Buffers are small positive handles (0 = none). A buffer created with a
 * size owns guest memory at `data_va` (the caller allocates it); one
 * created without gets its data from ds_buffer_set_data. */
int      ds_buffer_create(uint32_t flags, const DsFormat *fmt, uint32_t data_va, uint32_t data_bytes);
void     ds_buffer_destroy(int h);
/* The guest memory the buffer was created with (0 if none): the caller's
 * to free on Release. Kept here so a rollback restores it with the voice. */
uint32_t ds_buffer_owned(int h);
void     ds_buffer_data(int h, uint32_t *data_va, uint32_t *data_bytes);
void     ds_buffer_set_data(int h, uint32_t data_va, uint32_t data_bytes);
uint32_t ds_buffer_set_loop_region(int h, uint32_t start_bytes, uint32_t length_bytes);
void     ds_buffer_play(int h, uint32_t flags);
void     ds_buffer_stop(int h);
void     ds_buffer_stop_ex(int h, uint32_t flags);
uint32_t ds_buffer_status(int h);
void     ds_buffer_position(int h, uint32_t *play_bytes, uint32_t *write_bytes);
void     ds_buffer_set_position(int h, uint32_t play_bytes);
void     ds_buffer_set_volume(int h, int32_t volume_mb);
void     ds_buffer_set_headroom(int h, uint32_t headroom_mb);
void     ds_buffer_set_frequency(int h, uint32_t hz);
/* `pairs` is count (mixbin, volume in mB) pairs. SetMixBins replaces the
 * buffer's bins; SetMixBinVolumes only changes the volumes of bins it has. */
void     ds_buffer_set_mixbins(int h, const uint32_t *pairs, int count);
void     ds_buffer_set_mixbin_volumes(int h, const uint32_t *pairs, int count);
void     ds_buffer_set_3d_position(int h, float x, float y, float z);
void     ds_buffer_set_3d_velocity(int h, float x, float y, float z);
void     ds_buffer_set_min_distance(int h, float distance);

void     ds_listener_set_position(float x, float y, float z);
void     ds_listener_set_velocity(float x, float y, float z);
/* The twelve DSI3DL2LISTENER words, as the guest stores them. */
void     ds_set_i3dl2(const uint32_t raw[12]);
/* The corrections ds_set_i3dl2 applies so that DOA3's rooms sound as on the
 * console with DOA3's effects image (dsstdfx.bin, XDK 4134), fitted to the
 * hardware recordings (dsound_hle.c i3dl2_apply). They belong to that image:
 * a room written for another one (DOA2U's, d2s.c) is translated by them
 * before it is handed over, so that it plays at its own values. */
#define DS_I3DL2_DECAY_SCALE    4.3f    /* flDecayTime x */
#define DS_I3DL2_LATE_MB        620     /* lReverb + (mB) */
#define DS_I3DL2_REFLECTIONS_MB (-1100) /* lReflections + (mB) */

/* The lockstep clock (online sessions, rollback, DOA3_DET_BOOT): what the
 * game sees of its buffers (status, play cursor) then advances by exactly
 * 800 samples per lockstep frame instead of with the output device, so both
 * machines see the same. ds_det_begin returns 0 if the clock is already
 * running (another owner has it). ds_det_lead is how far the heard voices
 * are ahead of that (samples; negative behind), to pace frames on. */
int      ds_det_begin(void);
void     ds_det_end(void);
void     ds_det_frame(void);
int      ds_det_active(void);
int      ds_det_lead(void);

/* Rollback (rollback_fight_checkpoint.c), on the lockstep clock only.
 * A snapshot is what the game can see: every buffer's slot, format, data,
 * loop, levels, 3D and lockstep cursor, the listener and the I3DL2 room --
 * no host pointers or OpenAL state, so equal states are equal bytes.
 *
 * acquire pins the engine (holds its lock; the mixer waits) until release on
 * the same thread; it is not recursive. Capture, validate, restore and the
 * replay calls need the pin.
 *
 * While the replay gate is open (begin .. end/commit), the entry points
 * change only what the game sees: replayed frames are not heard, and
 * restore is allowed. end closes it only if the state is back exactly where
 * begin found it (cancel: also after a fault); commit closes it at the
 * restored state. Closing brings the heard voices to the visible state. */
size_t   ds_rollback_size(void);
int      ds_rollback_acquire(void);
int      ds_rollback_release(void);
int      ds_rollback_capture(void *out, size_t bytes);
int      ds_rollback_validate(const void *in, size_t bytes);
int      ds_rollback_can_restore(void);
int      ds_rollback_restore(const void *in, size_t bytes);
int      ds_replay_begin(void);
int      ds_replay_end(int cancel);
int      ds_replay_commit(void);
/* rollback.48: guest ranges of the looping PCM buffers playing on the
 * lockstep clock (CRI's ADX music stream decodes into one while it plays).
 * The heard cursor reads them live, so a rollback keeps their current bytes
 * instead of reverting them. Returns the count (at most max), 0 if the total
 * would exceed max_total bytes. */
/* rollback.53: vertical blanks the frame just played was held for beyond
 * its own (the game's GPU delay loop), for the frame pacing; read once. */
int      ds_det_take_held(void);
int      ds_stream_ranges(uint32_t *va, uint32_t *bytes, int max, uint32_t max_total);

/* Host-decoded movie audio (movie_present.c): one 48 kHz stereo stream. */
int      audio_movie_start(void);
int      audio_movie_submit(const int16_t *samples, int num_samples, int end_of_stream);
uint64_t audio_movie_samples_played(void);
void     audio_movie_stop(void);

#ifdef __cplusplus
}
#endif
#endif /* DSOUND_HLE_H */
