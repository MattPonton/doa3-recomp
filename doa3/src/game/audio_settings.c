#include "audio_settings.h"
#include "video_settings.h"
#include <stdio.h>
#include <string.h>

/* The UI writes this while the mixer and movie threads read it. */
static volatile LONG g_volume = 50;   /* 1.0.2: 80% on a first boot (100% was loud); 2.0.0 (Matt): 50% */
/* Streamer mode: the game thread (game_audio.c) reads it every frame. */
static volatile LONG g_streamer_mode = 0;
/* Preferred playback device ("" = system default). */
static SRWLOCK g_output_device_lock = SRWLOCK_INIT;
static char g_output_device[AUDIO_DEVICE_NAME_MAX] = "";
static volatile LONG g_output_device_gen = 0;

void audio_output_device_get(char *out, size_t cap)
{
    if (!out || cap == 0) return;
    AcquireSRWLockShared(&g_output_device_lock);
    snprintf(out, cap, "%s", g_output_device);
    ReleaseSRWLockShared(&g_output_device_lock);
}

void audio_output_device_set(const char *name)
{
    AcquireSRWLockExclusive(&g_output_device_lock);
    snprintf(g_output_device, sizeof(g_output_device), "%s", name ? name : "");
    ReleaseSRWLockExclusive(&g_output_device_lock);
    InterlockedIncrement(&g_output_device_gen);
}

long audio_output_device_generation(void)
{
    return (long)InterlockedCompareExchange(&g_output_device_gen, 0, 0);
}

int audio_streamer_mode_get(void)
{
    return (int)InterlockedCompareExchange(&g_streamer_mode, 0, 0);
}

void audio_streamer_mode_set(int enabled)
{
    InterlockedExchange(&g_streamer_mode, enabled != 0);
}

int audio_get_volume(void)
{
    return (int)InterlockedCompareExchange(&g_volume, 0, 0);
}

void audio_set_volume(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    InterlockedExchange(&g_volume, (LONG)percent);
}

int audio_settings_load(void)
{
    const char *path = doa3_settings_ini_path();
    char dev[AUDIO_DEVICE_NAME_MAX];
    audio_set_volume((int)GetPrivateProfileIntA("Audio", "MasterVolume", 50, path));
    audio_streamer_mode_set(GetPrivateProfileIntA("Audio", "StreamerMode", 0, path) != 0);
    dev[0] = '\0';
    GetPrivateProfileStringA("Audio", "OutputDevice", "", dev, (DWORD)sizeof(dev), path);
    audio_output_device_set(dev);
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

int audio_settings_save(void)
{
    char value[16];
    char dev[AUDIO_DEVICE_NAME_MAX];
    const char *path = doa3_settings_ini_path();
    int ok;
    snprintf(value, sizeof(value), "%d", audio_get_volume());
    ok = WritePrivateProfileStringA("Audio", "MasterVolume", value, path) != 0;
    ok = (WritePrivateProfileStringA("Audio", "StreamerMode",
                audio_streamer_mode_get() ? "1" : "0", path) != 0) && ok;
    audio_output_device_get(dev, sizeof(dev));
    ok = (WritePrivateProfileStringA("Audio", "OutputDevice", dev, path) != 0) && ok;
    return ok;
}

void audio_apply_volume(int16_t *samples, size_t count)
{
    int volume = audio_get_volume();
    {   /* 1.0.2: silent while the game is held by Debug > Frame advance. */
        extern volatile LONG g_doa3_frame_paused;
        if (g_doa3_frame_paused) volume = 0;
    }
    {   /* rollback.157: the boot opening skip in netplay (game_audio.c) */
        extern volatile LONG g_audio_host_mute;
        if (g_audio_host_mute) volume = 0;
    }
    if (volume == 100) return;
    if (volume == 0) {
        memset(samples, 0, count * sizeof(*samples));
        return;
    }
    for (size_t i = 0; i < count; ++i)
        samples[i] = (int16_t)((int)samples[i] * volume / 100);
}
