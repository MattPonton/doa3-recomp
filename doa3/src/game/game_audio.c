#include "game_audio.h"
#include "audio_settings.h"
#include "recomp/recomp_types.h"
#include "audio/dsound_hle.h"
#include "xbe_layout.h"   /* DOA3_XBE_ID_JAPAN / DOA3_XBE_ID_EUROPE */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

/* DOA3 3.1 (NTSC-J) audio state.
 *
 *   0x59D094/95/96  Music / Sound effects / Voice percent (u8, 0-100,
 *                   default 80), inside the save block at 0x59D088 that
 *                   SaveGame (0x20C80) writes and the boot loader restores.
 *   0x2D3E9C        live music level the BGM code ramps and applies.
 *   0x5CF418        five BGM channels, 0x45A00 bytes apart: +0 ADXT handle,
 *                   +8 channel kind (3 = music).
 *   ADXT handle +1  ADXT status: 1 decinfo, 2 prep, 3 playing, 4 decode end
 *                   (still sounding), 0 stop, 5 play end.
 *
 * Every song starts through ADXT_StartAfs(adxt, 2, fid), partition 2 being
 * bgm.afs. The game's song list at 0x29CE48 (the Options sound test, test
 * number = entry + 1) pairs "nine lives" with 0x18, "amazing" with 0x16 and
 * "home tonight" with 0x17 in the low word; [BGM] log lines confirm the file
 * numbers at runtime. The credits play "Home Tonight" from the movie
 * mv_st.sfd instead, handled through the movie-start hook. */

#if defined(DOA3_XBE_ID_JAPAN) || defined(DOA3_XBE_ID_EUROPE)

#if defined(DOA3_XBE_ID_MULTI)
#define GA_MUSIC_BYTE    (DOA3_IS_PAL() ? 0x59DAD4u : 0x59D094u)
#define GA_SFX_BYTE      (DOA3_IS_PAL() ? 0x59DAD5u : 0x59D095u)
#define GA_VOICE_BYTE    (DOA3_IS_PAL() ? 0x59DAD6u : 0x59D096u)
#define GA_BGM_SLOTS     (DOA3_IS_PAL() ? 0x5CFE68u : 0x5CF418u)
#define GA_BGM_STRIDE    0x45A00u
#define GA_BGM_COUNT     (DOA3_IS_PAL() ? 4u : 5u)
#define GA_BGM_PART      2u
#define GA_MOVIE_HANDLE  (DOA3_IS_PAL() ? 0x6F7368u : 0x73C308u)
#define GA_MOVIE_CREDITS 17u
#elif defined(DOA3_XBE_ID_EUROPE)
#define GA_MUSIC_BYTE   0x59DAD4u
#define GA_SFX_BYTE     0x59DAD5u
#define GA_VOICE_BYTE   0x59DAD6u
#define GA_BGM_SLOTS    0x5CFE68u
#define GA_BGM_STRIDE   0x45A00u
#define GA_BGM_COUNT    4u
#define GA_BGM_PART     2u
#define GA_MOVIE_HANDLE 0x6F7368u   /* Sofdec player of the running movie; 0xA4D60 clears it */
#define GA_MOVIE_CREDITS 17u        /* d:\mv_st.sfd in the movie table at 0x2D57D8 */
#else
#define GA_MUSIC_BYTE  0x59D094u
#define GA_SFX_BYTE    0x59D095u
#define GA_VOICE_BYTE  0x59D096u
#define GA_BGM_SLOTS   0x5CF418u
#define GA_BGM_STRIDE  0x45A00u
#define GA_BGM_COUNT   5u
#define GA_BGM_PART    2u
#define GA_MOVIE_HANDLE 0x73C308u   /* Sofdec player of the running movie; 0xA4C10 clears it */
#define GA_MOVIE_CREDITS 17u        /* d:\mv_st.sfd in the movie table at 0x2D4DD8 */
#endif

/* Aerosmith's songs: "nine lives" (sound test 01), "amazing" (23) and
 * "home tonight" (24). */
static int ga_licensed(uint32_t fid) { return fid == 0x18u || fid == 0x16u || fid == 0x17u; }

/* Which bgm.afs file each ADXT handle was last started with. */
static struct { uint32_t adxt, fid; } s_map[16];
static unsigned s_map_next;

static volatile LONG s_pending[3] = { -1, -1, -1 };
static volatile LONG s_muting;          /* read by the UI */
static int s_muted, s_saved_music;      /* game thread */
/* The credits movie: 0 none, 1 starting (player not created yet), 2 playing. */
static int s_movie_state;
static unsigned s_movie_wait;

int game_audio_available(void)
{
    extern unsigned g_doa3_frames_presented;
    extern int netboot_active(void);
    /* rollback.89: these levels are the game's own Options bytes in guest
     * memory, the same on both netplay games: set them in the game's Options
     * there (Master volume, outside the game, still works) */
    if (netboot_active()) return 0;
    return g_doa3_frames_presented > 0;
}

static uint32_t ga_byte(int channel)
{
    return channel == GAME_AUDIO_MUSIC ? GA_MUSIC_BYTE
         : channel == GAME_AUDIO_SFX ? GA_SFX_BYTE : GA_VOICE_BYTE;
}

int game_audio_get(int channel)
{
    int v;
    if (channel < 0 || channel > 2 || !game_audio_available()) return 80;
    /* rollback.64: a change not yet applied (it is, at the next presented
     * frame; while the menu pauses the game, not until it closes) reads back
     * as the new value, so the menu shows it at once */
    v = (int)InterlockedCompareExchange(&s_pending[channel], -1, -1);
    if (v >= 0) return v;
    if (channel == GAME_AUDIO_MUSIC && InterlockedCompareExchange(&s_muting, 0, 0))
        return s_saved_music;
    v = (int)(int8_t)MEM8(ga_byte(channel));
    return v < 0 ? 0 : v > 100 ? 100 : v;
}

void game_audio_request(int channel, int value)
{
    if (channel < 0 || channel > 2) return;
    /* rollback.64: any whole percent (the game's own Options steps by 1) */
    if (value < 0) value = 0;
    if (value > 100) value = 100;
    InterlockedExchange(&s_pending[channel], value);
}

int game_audio_streamer_muting(void)
{
    return (int)InterlockedCompareExchange(&s_muting, 0, 0);
}

/* doa3.1-rollback diagnostic: each music channel's player handle, channel
 * state (+8; 3 = playing) and the ADXT state byte (+1: 0 stop, 1 decode
 * info, 2 prepare, 3 playing, 4 decode end, 5 play end, 6 error), logged on
 * every change with whether the rollback clock runs. */
static uint32_t s_bgm_adxt;
void game_audio_bgm_watch(void)
{
    extern unsigned g_doa3_frames_presented;
    extern volatile int g_xbox_det_active;
    static uint32_t s_last[5][3]; static int s_init; static unsigned s_lines;
    unsigned c;
    for (c = 0; c < GA_BGM_COUNT; c++) {
        uint32_t slot = GA_BGM_SLOTS + c * GA_BGM_STRIDE, h = MEM32(slot), ch = MEM32(slot + 8);
        uint32_t st = (h && h < 0x08000000u) ? MEM8(h + 1) : 0xFFu;
        if (s_init && (h != s_last[c][0] || ch != s_last[c][1] || st != s_last[c][2]) && s_lines < 80) {
            s_lines++;
            fprintf(stderr, "[BGM] frame %u: channel %u player %08X channel-state %u player-state %u (rollback clock %s)\n",
                    g_doa3_frames_presented, c, h, ch, st, (ds_det_active() || g_xbox_det_active) ? "ON" : "off");
            fflush(stderr);
        }
        s_last[c][0] = h; s_last[c][1] = ch; s_last[c][2] = st;
    }
    s_init = 1;
}
void game_audio_on_adxt_start(uint32_t adxt, uint32_t partition, uint32_t fid)
{
    unsigned i;
    uint32_t f = (partition == GA_BGM_PART) ? fid : 0xFFFFFFFFu;
    if (!adxt) return;
    if (partition == GA_BGM_PART) s_bgm_adxt = adxt;
    if (partition == GA_BGM_PART) {
        extern unsigned g_doa3_frames_presented;
        fprintf(stderr, "[BGM] frame %u: bgm.afs file %u started%s\n",
                g_doa3_frames_presented, fid, ga_licensed(fid) ? " (licensed song)" : "");
    }
    for (i = 0; i < 16; i++)
        if (s_map[i].adxt == adxt) { s_map[i].fid = f; break; }
    if (i == 16) {
        s_map[s_map_next].adxt = adxt; s_map[s_map_next].fid = f;
        s_map_next = (s_map_next + 1) & 15;
    }
    /* Mute at once rather than at the next frame, so the song's first
     * notes are not heard. */
    if (ga_licensed(f) && audio_streamer_mode_get()) game_audio_frame();
}

/* Movie start (0xA47E0, eax = movie number). The credits movie carries
 * "Home Tonight" in its own audio, and its player takes the music level
 * from 0x2D3E9C once, while it is created -- so the level must already be 0
 * when the start routine runs. */
void game_audio_on_movie_start(uint32_t index)
{
    extern unsigned g_doa3_frames_presented;
    fprintf(stderr, "[MOVIE] frame %u: movie %u starting%s\n", g_doa3_frames_presented,
            index, index == GA_MOVIE_CREDITS ? " (credits, licensed song)" : "");
    if (index == GA_MOVIE_CREDITS) {
        s_movie_state = 1;
        s_movie_wait = 0;
        if (audio_streamer_mode_get()) game_audio_frame();
    } else {
        s_movie_state = 0;
    }
}

static int ga_licensed_movie(void)
{
    if (s_movie_state == 1) {
        if (MEM32(GA_MOVIE_HANDLE) != 0) s_movie_state = 2;
        else if (++s_movie_wait > 600) s_movie_state = 0;   /* never started */
    } else if (s_movie_state == 2 && MEM32(GA_MOVIE_HANDLE) == 0) {
        s_movie_state = 0;                                  /* torn down: ended or skipped */
    }
    return s_movie_state != 0;
}

/* A licensed song is on a live music channel and still sounding. */
static int ga_licensed_playing(void)
{
    unsigned c, i;
    for (c = 0; c < GA_BGM_COUNT; c++) {
        uint32_t slot = GA_BGM_SLOTS + c * GA_BGM_STRIDE, h = MEM32(slot);
        uint8_t stat;
        if (!h || MEM32(slot + 8) != 3) continue;
        stat = MEM8(h + 1);
        if (stat < 1 || stat > 4) continue;
        for (i = 0; i < 16; i++)
            if (s_map[i].adxt == h && ga_licensed(s_map[i].fid)) return 1;
    }
    return 0;
}

static void ga_mute(void)
{
    s_saved_music = (int)(int8_t)MEM8(GA_MUSIC_BYTE);
    if (s_saved_music < 0 || s_saved_music > 100) s_saved_music = 80;
    s_muted = 1;
    InterlockedExchange(&s_muting, 1);
    MEM8(GA_MUSIC_BYTE) = 0;
    doa3_guest_set_music_volume(0);
    fprintf(stderr, "[BGM] streamer mode: licensed song muted (music %d restored afterwards)\n", s_saved_music);
}

static void ga_unmute(void)
{
    s_muted = 0;
    MEM8(GA_MUSIC_BYTE) = (uint8_t)s_saved_music;
    doa3_guest_set_music_volume(s_saved_music);
    InterlockedExchange(&s_muting, 0);
    fprintf(stderr, "[BGM] streamer mode: music restored to %d\n", s_saved_music);
}

/* rollback.154: the boot opening-movie skip holds the music level (which
 * also sets the movies' volume) at 0 from the end of the Team NINJA movie
 * until START is pressed on the opening, through the same mute and restore
 * as streamer mode. Set by recomp_manual.c, game thread. */
static volatile LONG s_boot_mute;
/* rollback.157: in netplay the Options bytes are guest state, so the hold
 * there silences this PC's output instead (audio_apply_volume), which
 * nothing in the game reads. */
volatile LONG g_audio_host_mute;
void game_audio_boot_mute(int on)
{
    extern int netboot_active(void);
    int net = netboot_active();
    if (InterlockedExchange(&s_boot_mute, on ? 1 : 0) != (on ? 1 : 0))
        fprintf(stderr, "[BGM] boot opening skip: %s %s\n", net ? "output" : "music",
                on ? (net ? "silenced" : "held at 0") : "released");
    InterlockedExchange(&g_audio_host_mute, net && on ? 1 : 0);
}

void game_audio_frame(void)
{
    {   extern void doa3_movie_hybrid_poll(void);
        doa3_movie_hybrid_poll(); }   /* rollback.74: end of a host-decoded movie */
    LONG v;
    int want;
    if (!game_audio_available()) return;

    /* Queued changes from our Audio tab. */
    v = InterlockedExchange(&s_pending[GAME_AUDIO_MUSIC], -1);
    if (v >= 0) {
        if (s_muted) s_saved_music = (int)v;    /* takes effect when the song ends */
        else { MEM8(GA_MUSIC_BYTE) = (uint8_t)v; doa3_guest_set_music_volume((int)v); }
    }
    {   LONG sfx = InterlockedExchange(&s_pending[GAME_AUDIO_SFX], -1);
        LONG voice = InterlockedExchange(&s_pending[GAME_AUDIO_VOICE], -1);
        if (sfx >= 0) MEM8(GA_SFX_BYTE) = (uint8_t)sfx;
        if (voice >= 0) MEM8(GA_VOICE_BYTE) = (uint8_t)voice;
        if (sfx >= 0 || voice >= 0) doa3_guest_apply_sfx_voice();
    }

    /* Streamer mode. While muted, a non-zero music byte means the player
     * changed music in the game's own Options: adopt it as the level to
     * restore and keep the song silent. */
    if (s_muted && MEM8(GA_MUSIC_BYTE) != 0) {
        s_saved_music = (int)(int8_t)MEM8(GA_MUSIC_BYTE);
        MEM8(GA_MUSIC_BYTE) = 0;
        doa3_guest_set_music_volume(0);
    }
    {   int movie = ga_licensed_movie();      /* always tracked, even with the option off */
        want = audio_streamer_mode_get() && (ga_licensed_playing() || movie);
    }
    if (s_boot_mute) want = 1;
    if (want && !s_muted) ga_mute();
    else if (!want && s_muted) ga_unmute();
}

/* SaveGame copies the save block, music byte included: never let it store
 * the temporary 0. */
void game_audio_before_save(void)
{
    if (s_muted) MEM8(GA_MUSIC_BYTE) = (uint8_t)s_saved_music;
}

void game_audio_after_save(void)
{
    if (s_muted) MEM8(GA_MUSIC_BYTE) = 0;
}

#else   /* other XBE versions: addresses not mapped yet */

int  game_audio_available(void) { return 0; }
int  game_audio_get(int channel) { (void)channel; return 80; }
void game_audio_request(int channel, int value) { (void)channel; (void)value; }
int  game_audio_streamer_muting(void) { return 0; }
void game_audio_frame(void) {}
volatile LONG g_audio_host_mute;
void game_audio_boot_mute(int on) { (void)on; }
void game_audio_on_adxt_start(uint32_t a, uint32_t p, uint32_t f) { (void)a; (void)p; (void)f; }
void game_audio_bgm_watch(void) {}
void game_audio_on_movie_start(uint32_t index) { (void)index; }
void game_audio_before_save(void) {}
void game_audio_after_save(void) {}

#endif
