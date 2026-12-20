/**
 * OpenAL Soft output device: plays the finished DirectSound mix
 */
#ifndef OAL_OUTPUT_H
#define OAL_OUTPUT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Open the configured playback device (or system default) and make its
 * context current on the calling thread (the mixer thread; the game's
 * sounds live on another context). Returns 1 on success, 0 on failure. */
int oal_init(void);

/* Close the device and release all resources. */
void oal_shutdown(void);

/* Check if the configured output device changed and reopen the playback
 * device live on the mixer thread. Returns 1 if output is active. */
int oal_service_device_switch(void);

/* Enumerate available OpenAL playback device specifiers (up to max_count).
 * Each entry is written as a NUL-terminated string into names[i] (256 bytes).
 * Returns the number of devices written. */
int oal_enum_output_devices(char names[][256], int max_count);

/* Returns 1 if the output is active. */
int oal_is_active(void);

/* Buffers queued and not yet played (-1 when inactive). */
int oal_queued(void);

/* Submit interleaved stereo 16-bit samples. Returns 1 if accepted. */
int oal_submit_samples(const int16_t *samples, int num_samples);

/* Get the preferred buffer size in samples. */
int oal_get_buffer_size(void);

/* Write the last 30 s of the mix to Diagnostics\audio_mix_<tag>.wav
 * (automatic diagnostic captures only). */
void audio_mix_dump(const char *tag);

#ifdef __cplusplus
}
#endif

#endif /* OAL_OUTPUT_H */
