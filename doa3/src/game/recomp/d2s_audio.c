/* DOA2 Ultimate's stage music and announcer on the imported stages
 * (2026-12-20).
 *
 * DOA2U picks the fight's music by fighter, as DOA3 does: FUN_000C89D0
 * takes the fighter's track from the per-fighter table 0x692BE8 through
 * FUN_000C5440. On Ray House (STAGE_ID_RAY_HOUSE) both 0xC5440 and 0xC58B0 /
 * 0xC8240 read the table 0x692C04 instead: the DJ remixes, bgm.afs entries
 * 49-63 (rmx_ks.adx ... rmx_ko.adx). FUN_000FBCC0 forces system-voice set 7
 * (0x6A7A3C[7] = 0x6A7A58, voice.afs entries 404-416, lt_*.adx: Ray House's
 * own announcer) there, whatever the SystemVoice option says.
 *
 * DOA3 has the same mechanism: its fighter -> track table 0x3034E0 picks a
 * bgm.afs theme (0x782E0 -> 0xA5F40 -> 0x1C7440 -> ADXT_StartAfs(adxt, 2,
 * track)), and its announcer calls are ADXT_StartAfs(adxt, 3, entry) from
 * 0x1C70A0 (voice.afs 1-14: getready ... congra, 13 a dummy). So the DOA2U
 * data goes into DOA3's own starts (the rule: convert DOA2U's rule to DOA3's
 * equivalent): DOA2U's bgm.afs and voice.afs, imported into HDD\D_2U, are
 * mounted as two more ADX partitions next to DOA3's three, and on a stage
 * whose DOA2U code asks for it the start is sent there.
 *
 * Music: DOA3 still chooses whose theme plays. Its track t is replaced by
 * DOA2U's stage track only when t is the same character's theme in both
 * games (DOA3's 0x3034E0 and DOA2U's 0x692BE8 give the same t for a fighter
 * id; the ids are DOA2's) and the stage's table gives that fighter another
 * file than its normal one, of another size (Hitomi's rmx_ko.adx is her
 * normal theme, byte for byte). Any other character keeps DOA3's own theme
 * (the user: "when the character has no doa2u remix ... just play their
 * original theme"). That makes DOA3 tracks 0-12 (Kasumi, Lei Fang, Gen Fu,
 * Zack, Tengu, Leon, Jann Lee, Tina, Bass, Hayabusa, Ayane, Helena, Hayate)
 * Ray House's remixes 49-61.
 *
 * Not in netplay: the mount opens two files at boot, and the guest's file
 * handles are in the RAM netplay compares; the imported stages are off there
 * anyway. */
#define RECOMP_GENERATED_CODE   /* the guest registers (recomp_types.h), as the other d2s files */
#include "recomp_types.h"
#include "gen/recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include "../doa2u_xbe.h"
#include "../doa2u_stage.h"
#include "d2s.h"

uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
const wchar_t *xbox_path_doa2u_dir(void);   /* kernel_path.c: HDD\D_2U (the guest's W:\) */
int xbox_path_netplay_profile(void);

#define PT_BGM     4u   /* DOA3's own: 1 loadfile.afs, 2 bgm.afs, 3 voice.afs */
#define PT_VOICE   5u
#define PTINFO_SZ  0x10000u   /* DOA3's own bgm.afs partition has 0x10168 */
#define X_BGM_NORMAL  0x692BE8u   /* DOA2U: fighter -> track (FUN_000C5440) */
#define X_BGM_RAY     0x692C04u   /* DOA2U: the same on Ray House */
#define X_VOICE_SETS  0x6A7A3Cu   /* DOA2U: SystemVoice set -> 13 call ids (FUN_000FBCC0) */
#define D3_BGM_TABLE  D2S_VA(0x3034E0u)   /* DOA3: fighter -> track (0x78540) */
#define FIGHTERS      25u         /* DOA2U's FIGHTER_ID range the tables cover */
#define STAGE_RAY_HOUSE 0x33u     /* DOA2U's STAGE_ID_RAY_HOUSE */

static int s_bgm_ok, s_voice_ok;   /* partition mounted */
static uint32_t s_bgm_size[64];    /* DOA2U bgm.afs entry sizes (a remix that is a copy is not one) */

/* DOA2U's per-stage rule: 0xC5440 (the Ray House table) and 0xFBCC0 (set 7) */
static int stage_alt_bgm(int id2u) { return id2u == (int)STAGE_RAY_HOUSE; }
static int stage_voice_set(int id2u) { return id2u == (int)STAGE_RAY_HOUSE ? 7 : -1; }

/* the file in HDD\\D_2U, at its imported size (an import cut short is not used) */
static int host_file(const char *name, uint32_t size, wchar_t *out, size_t cap)
{
    const wchar_t *dir = xbox_path_doa2u_dir();
    WIN32_FILE_ATTRIBUTE_DATA fa;
    return dir && dir[0] && swprintf_s(out, cap, L"%s\\%S", dir, name) > 0 && GetFileAttributesExW(out, GetFileExInfoStandard, &fa) &&
           fa.nFileSizeHigh == 0 && fa.nFileSizeLow == size;
}

/* the AFS entry sizes, host-side */
static void read_sizes(const wchar_t *path)
{
    FILE *f = _wfopen(path, L"rb");
    uint32_t hdr[2], n, i, e[2];
    if (!f) return;
    if (fread(hdr, 4, 2, f) == 2 && (hdr[0] & 0xFFFFFFu) == 0x534641u) {
        n = hdr[1] < 64u ? hdr[1] : 64u;
        for (i = 0; i < n && fread(e, 4, 2, f) == 2; i++) s_bgm_size[i] = e[1];
    }
    fclose(f);
}

/* one partition: ADXF_LoadPartitionNw then ADXF_GetPtStat until READEND,
 * as DOA3's CRI setup 0x1C79F0 waits for its own (the 0x190B00 override
 * takes the slices and the controlled clock's laps) */
static int mount(uint32_t ptid, const char *xname)
{
    uint32_t s0 = esp, sv[4] = { eax, ecx, edx, ebx }, name, info, st = 0;
    unsigned laps = 0;
    int r;
    if (!(name = xbox_HeapAllocHigh(64u, 16u)) || !(info = xbox_HeapAllocHigh(PTINFO_SZ, 16u))) return 0;
    strcpy((char *)XBOX_PTR(name), xname);
    memset((void *)XBOX_PTR(info), 0, PTINFO_SZ);
    PUSH32(esp, info); PUSH32(esp, 0u); PUSH32(esp, name); PUSH32(esp, ptid);
    PUSH32(esp, 0); sub_00190EF0();   /* ADXF_LoadPartitionNw */
    r = (int)eax;
    esp = s0;
    if (r < 0) {
        fprintf(stderr, "[DOA2U AUDIO] %s: ADXF_LoadPartitionNw failed (%d)\n", xname, r);
    } else {
        ULONGLONG t0 = GetTickCount64();
        for (;;) {
            PUSH32(esp, ptid);
            PUSH32(esp, 0); sub_00190B00();   /* ADXF_GetPtStat (its override takes the fiber slices) */
            st = eax;
            esp = s0;
            /* to READEND, as 0x1C79F0; 4 / < 0 an error; the read is the
             * file server's, in real time: 10 s at most */
            if (st == 3u || st == 4u || (int32_t)st < 0 || GetTickCount64() - t0 > 10000u) break;
            if (++laps % 64u == 0) Sleep(1);
        }
        fprintf(stderr, "[DOA2U AUDIO] %s mounted as ADX partition %u: %s (status %d after %u polls)\n", xname, ptid,
                st == 3u ? "ok" : "failed", (int)st, laps);
    }
    fflush(stderr);
    eax = sv[0]; ecx = sv[1]; edx = sv[2]; ebx = sv[3];
    return r >= 0 && st == 3u;
}

/* After DOA3's CRI setup (0x1C79F0) has its three partitions. */
void d2s_audio_mount(void)
{
    wchar_t p[MAX_PATH];
    if (xbox_path_netplay_profile()) return;
    if (host_file(DOA2U_BGM_NAME, DOA2U_BGM_SIZE, p, MAX_PATH)) { read_sizes(p); s_bgm_ok = mount(PT_BGM, "w:\\" DOA2U_BGM_NAME); }
    if (host_file(DOA2U_VOICE_NAME, DOA2U_VOICE_SIZE, p, MAX_PATH)) s_voice_ok = mount(PT_VOICE, "w:\\" DOA2U_VOICE_NAME);
    if (!s_bgm_ok || !s_voice_ok) {
        fprintf(stderr, "[DOA2U AUDIO] %s%s%s: DOA3's own there\n", s_bgm_ok ? "" : "no DOA2U music", !s_bgm_ok && !s_voice_ok ? ", " : "",
                s_voice_ok ? "" : "no DOA2U announcer");
        fflush(stderr);
    }
}

/* DOA3 track t -> DOA2U's track on this stage, -1 to keep DOA3's */
static int bgm_for(uint32_t t, int alt)
{
    uint32_t k;
    if (!alt) return -1;
    for (k = 0; k < FIGHTERS; k++) {
        uint8_t d3 = MEM8(D3_BGM_TABLE + k), n2 = 0, r2 = 0;
        if (!doa2u_xbe_read(X_BGM_NORMAL + k, &n2, 1) || !doa2u_xbe_read(X_BGM_RAY + k, &r2, 1)) return -1;
        if (d3 != t || n2 != t || r2 == n2 || r2 >= 64u || n2 >= 64u) continue;
        if (!s_bgm_size[r2] || s_bgm_size[r2] == s_bgm_size[n2]) continue;   /* a copy of the normal theme */
        return r2;
    }
    return -1;
}

/* ADXT_StartAfs's arguments (0x191DD0 override): on an imported stage whose
 * DOA2U code has its own music or announcer, the start goes to DOA2U's
 * file. 1 when changed. */
int d2s_audio_redirect(uint32_t *part, uint32_t *fid)
{
    int id2u = d2s_current_doa2u_id(), e = -1;
    if (id2u < 0) return 0;
    if (*part == 2u && s_bgm_ok && *fid < 64u) {
        if ((e = bgm_for(*fid, stage_alt_bgm(id2u))) < 0) return 0;
    } else if (*part == 3u && s_voice_ok && *fid >= 1u && *fid <= 14u && *fid != 13u) {
        int set = stage_voice_set(id2u);
        uint32_t call = *fid == 14u ? 12u : *fid - 1u, ptr, id;   /* DOA3's 1-12, 14: DOA2U's 13 calls */
        if (set < 0 || !(ptr = doa2u_xbe_u32(X_VOICE_SETS + (uint32_t)set * 4u)) || !(id = doa2u_xbe_u32(ptr + call * 4u))) return 0;
        e = (int)(id & 0x7FFFu);
    } else {
        return 0;
    }
    if (d2s_test()) {
        fprintf(stderr, "[DOA2U AUDIO] %s %u -> DOA2U %s entry %d\n", *part == 2u ? "music" : "announcer", *fid,
                *part == 2u ? "bgm.afs" : "voice.afs", e);
        fflush(stderr);
    }
    *fid = (uint32_t)e;
    *part = *part == 2u ? PT_BGM : PT_VOICE;
    return 1;
}

/* A voice request at 0x1C7920 (eax, the 0x1C7920 override): 1 when it has no
 * DOA2U equivalent on this stage and is left out. DOA2U's round start
 * (FUN_000CD740) plays call 0 (0x7000, "getready") alone, and nothing in
 * DOA2.xbe plays call 1 (0x7001): each set's getready clip is the whole
 * "Get ready... Fight!" line (Ray House's lt_getready and lt_fight, voice.afs
 * 404 / 405, are the same bytes). DOA3 plays getready (0x8001) and then
 * fight (0x8002) on separate ADXT handles, so with DOA2U's set the line was
 * heard twice: the fight request is dropped there before it takes a handle. */
int d2s_audio_voice_dropped(uint32_t id)
{
    int id2u;
    if ((id & 0xFFFFu) != 0x8002u || !s_voice_ok || (id2u = d2s_current_doa2u_id()) < 0 || stage_voice_set(id2u) < 0) return 0;
    if (d2s_test()) { fprintf(stderr, "[DOA2U AUDIO] announcer 2 (fight) left out: DOA2U's getready has it\n"); fflush(stderr); }
    return 1;
}
