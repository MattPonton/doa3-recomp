/**
 * Video settings: window type and aspect ratio, persisted to the [Video]
 * section of doa3_settings.ini next to the executable. doa3_settings.ini is the
 * general settings file; controls stay in doa3_input.ini, which
 * pad_mapping_save rewrites wholesale.
 *
 * Display shape and guest projection are separate: 4:3 Anamorphic presents
 * the same projection as 16:9 in a 4:3 target. Other modes use their display
 * height/width as the guest projection ratio. Only mapped guest memory is
 * patched; the original XBE stays unchanged.
 */
#ifndef DOA3_VIDEO_SETTINGS_H
#define DOA3_VIDEO_SETTINGS_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VIDEO_WINDOWED    0
#define VIDEO_BORDERLESS  1

enum {
    VIDEO_ASPECT_4_3_FULL,
    VIDEO_ASPECT_4_3_ANAMORPHIC,
    VIDEO_ASPECT_16_9,
    VIDEO_ASPECT_21_9,
    VIDEO_ASPECT_32_9,
    VIDEO_ASPECT_16_10,
    VIDEO_ASPECT_COUNT
};

/* Full path of doa3_settings.ini next to the executable. */
const char *doa3_settings_ini_path(void);

int  video_get_window_mode(void);
int  video_get_aspect(void);
int  video_is_ultrawide(void);
int  video_aspect_from_menu_index(int idx);
int  video_aspect_to_menu_index(int aspect);
const char *video_aspect_name(int aspect);
float video_display_aspect(int aspect);
float video_projection_ratio(int aspect);
/* Horizontal HUD area inside the render target. Ultrawide uses a centered
 * 16:9 canvas; 4:3 and 16:9 retain their existing full-width scaling. */
void video_hud_region(unsigned target_width, float *x, float *width);

/* Load doa3_settings.ini (defaults when absent: borderless, 16:9, 3x).
 * Returns non-zero if the file exists. */
int  video_settings_load(void);
/* Returns non-zero on success. */
int  video_settings_save(void);

/* Change settings at runtime. Window mode restyles the window immediately;
 * aspect switches the guest target and the game's widescreen state at the
 * next frame boundary. */
void video_set_window_mode(int mode);
void video_set_aspect(int aspect);

/* Internal resolution: 1 = 480 lines, 2 = 960, 3 = 1440 (default), 4 = 1920, 5 = 2400 (rollback.198). Applied at the next
 * frame boundary. */
int  video_get_scale(void);
void video_set_scale(int scale);

/* Movie range (rollback.77; named in rollback.79): 0 = Limited (the game's
 * video levels, black 16 and white 235, as the Xbox shows them; default),
 * 1 = Full (stretched to 0-255). */
int  video_get_movie_full_range(void);
void video_set_movie_full_range(int on);

/* Reflection resolution (rollback.188): 1 = the Xbox's own size (default),
 * 2, 4 or 8 times it, for every offscreen buffer and screen pass (stage
 * reflections, shadows, the DOA2U stages' bloom and shimmer), whatever its
 * width (d3d8_OffscreenScaledSize). Applied as each pass renders. */
int  video_get_reflection_scale(void);
void video_set_reflection_scale(int scale);

/* Simulated CRT overscan zoom in half-percent steps (2.1.0.67): 0 = Off
 * (default), 1..10 = 0.5%..5% total zoom (half of it cropped from each edge
 * on presentation). */
#define VIDEO_OVERSCAN_MAX 10
int  video_get_overscan(void);
void video_set_overscan(int half_percent);

/* Host size of the guest render target for an aspect at the current internal
 * resolution: 480 lines at 1x, 960 at 2x, 1440 at 3x, 1920 at 4x. */
void video_guest_target_size(int aspect, unsigned *w, unsigned *h);

/* XC_VIDEO (ExQueryNonVolatileSetting index 8) value for the current aspect. */
unsigned video_xc_video_value(void);

/* Monitor (rollback.369): 0 = the screen the window is on (default; moving
 * the window moves the game), N = Windows' display N (\\.\DISPLAYN, the
 * number in Windows' display settings); a display that is not connected
 * falls back to 0's behavior. Setting it moves the window at once. */
int  video_get_monitor(void);
void video_set_monitor(int n);
/* The connected displays: their numbers and labels ("Display 2: 2560 x 1440,
 * main"), at most max; returns how many. */
int  video_list_monitors(int *nums, char (*labels)[64], int max);

/* Restyle/resize the window for a window mode (also used at startup). */
void video_apply_window_mode(HWND hwnd, int mode);
void video_host_apply(int mode, int aspect, int monitor, HWND host);   /* rollback.449: window_host.c */

/* Update mapped projection data and cached widescreen state at startup and
 * frame boundaries, including changes that keep the same target dimensions. */
void video_sync_guest_widescreen(void);

#ifdef __cplusplus
}
#endif

#endif /* DOA3_VIDEO_SETTINGS_H */
