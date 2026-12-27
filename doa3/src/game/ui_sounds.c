/* 2.0.1.36: the menu's own sounds, taken from the game's files.
 *
 * loadfile.afs: "AFS\0", u32 count, count x (u32 offset, u32 size), then the
 * name table's (u32 offset, u32 size), 48-byte records (name[32] first).
 * fight_se.wva in it: u32 count, count x u32 offset; each sound is a 32-byte
 * header (u32 data bytes, then a WAVEFORMATEX: tag 0x69 is Xbox ADPCM) and
 * its data. */
#include "ui_sounds.h"
#include "game_audio.h"
#include "audio/dsound_hle.h"
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const wchar_t *xbox_path_disc_dir(void);   /* kernel_path.c: HDD\D (shared) */
const wchar_t *xbox_path_jp_dir(void);     /* kernel_path.c: HDD\D\JP */
const wchar_t *xbox_path_eu_dir(void);     /* kernel_path.c: HDD\D\EU */

#define COIN_ID 0x2D

static int      s_coin_state;   /* 0 not read, 1 ready, -1 failed */
static int16_t *s_coin_pcm;
static uint32_t s_coin_frames, s_coin_rate;
static int      s_coin_ch;

static uint32_t rd32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static int read_at(FILE *f, uint64_t off, void *buf, size_t n)
{
    return _fseeki64(f, (__int64)off, SEEK_SET) == 0 && fread(buf, 1, n, f) == n;
}

/* the file named `want` in the AFS: its offset and size */
static int afs_find(FILE *f, const char *want, uint32_t *off, uint32_t *size)
{
    uint8_t h[8], *tab = NULL, *names = NULL;
    uint32_t n, i, noff = 0, nsize = 0;
    int ok = 0;
    if (!read_at(f, 0, h, 8) || memcmp(h, "AFS\0", 4)) return 0;
    n = rd32(h + 4);
    if (!n || n > 100000) return 0;
    tab = (uint8_t *)malloc((size_t)n * 8 + 8);
    if (!tab || !read_at(f, 8, tab, (size_t)n * 8 + 8)) goto done;
    noff = rd32(tab + (size_t)n * 8);
    nsize = rd32(tab + (size_t)n * 8 + 4);
    if (!noff) {   /* else it is just ahead of the first file */
        uint8_t p[8];
        if (rd32(tab) < 8 || !read_at(f, rd32(tab) - 8, p, 8)) goto done;
        noff = rd32(p);
        nsize = rd32(p + 4);
    }
    if (!noff || nsize < (uint64_t)n * 48 || nsize > 64u << 20) goto done;
    names = (uint8_t *)malloc(nsize);
    if (!names || !read_at(f, noff, names, nsize)) goto done;
    for (i = 0; i < n; i++) {
        char nm[33];
        memcpy(nm, names + (size_t)i * 48, 32);
        nm[32] = 0;
        if (!_stricmp(nm, want)) {
            *off = rd32(tab + (size_t)i * 8);
            *size = rd32(tab + (size_t)i * 8 + 4);
            ok = 1;
            break;
        }
    }
done:
    free(tab);
    free(names);
    return ok;
}

static int coin_load(void)
{
    wchar_t path[MAX_PATH];
    FILE *f = NULL;
    uint32_t off = 0, size = 0, count, at, len;
    uint8_t h[32], c[4], *data = NULL;
    int ok = 0, frames;
    /* Use JAPAN or EUROPE loadfile.afs (also under 3++, since 3++'s
     * fight_se.wva has one sound more and no copy of this coin sound). */
    {
        const wchar_t *dirs[3] = { xbox_path_jp_dir(), xbox_path_eu_dir(), xbox_path_disc_dir() };
        for (int di = 0; di < 3 && !f; di++) {
            if (!dirs[di]) continue;
            if (_snwprintf_s(path, MAX_PATH, _TRUNCATE, L"%s\\loadfile.afs", dirs[di]) > 0)
                _wfopen_s(&f, path, L"rb");
        }
        if (!f) return 0;
    }
    if (!afs_find(f, "fight_se.wva", &off, &size) || size < 8) goto done;
    if (!read_at(f, off, c, 4)) goto done;
    count = rd32(c);
    if (COIN_ID >= count || 4 + (uint64_t)count * 4 > size) goto done;
    if (!read_at(f, (uint64_t)off + 4 + COIN_ID * 4, c, 4)) goto done;
    at = rd32(c);
    if ((uint64_t)at + 32 > size || !read_at(f, (uint64_t)off + at, h, 32)) goto done;
    len = rd32(h);
    s_coin_ch = rd16(h + 6);
    s_coin_rate = rd32(h + 8);
    if (rd16(h + 4) != 0x69 || (s_coin_ch != 1 && s_coin_ch != 2) || !s_coin_rate ||
        (uint64_t)at + 32 + len > size || !len || len > (1u << 20))
        goto done;
    data = (uint8_t *)malloc(len);
    if (!data || !read_at(f, (uint64_t)off + at + 32, data, len)) goto done;
    s_coin_pcm = (int16_t *)malloc((size_t)(len / (36u * s_coin_ch) + 1) * 64 * s_coin_ch * sizeof(int16_t));
    if (!s_coin_pcm) goto done;
    frames = ds_adpcm_decode(data, len, s_coin_ch, s_coin_pcm);
    s_coin_frames = frames > 0 ? (uint32_t)frames : 0;
    ok = s_coin_frames > 0;
done:
    free(data);
    if (f) fclose(f);
    if (!ok) fprintf(stderr, "[UI] the coin sound (fight_se.wva 0x2D) could not be read; notices stay silent\n");
    return ok;
}

void ui_sound_coin(void)
{
    if (!s_coin_state) s_coin_state = coin_load() ? 1 : -1;
    if (s_coin_state < 0) return;
    ds_ui_sound_play(s_coin_pcm, s_coin_frames, s_coin_ch, s_coin_rate,
                     game_audio_get(GAME_AUDIO_SFX) / 100.0f);
}
