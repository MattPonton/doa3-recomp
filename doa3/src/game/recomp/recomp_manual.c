/**
 * Dead or Alive 3 - Manually implemented / overridden recompiled functions
 *
 * Functions the automatic recompiler can't handle correctly (mid-function
 * entry points, hardware register polls, SEH continuations, etc.) are
 * hand-written here using the same register model and calling conventions
 * as the generated code, then registered in g_manual_funcs[] so RECOMP_ICALL
 * and the dispatch chain pick them up ahead of the generated versions.
 *
 * doa3.1 branch: upstream's overrides were written against the 3.0 XBE and
 * are kept, unbuilt, in reference/recomp_manual_30.c. This file keeps only
 * the helpers the rest of the runtime links against, plus overrides
 * re-derived for the XBE the code was generated from (xbe_layout.h).
 * Record each new override in PORTING_3.1.md.
 */

#define RECOMP_GENERATED_CODE
#include "recomp_funcs.h"
#include "xbe_layout.h"
#include <stddef.h>
#include <stdio.h>
#include <intrin.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <windows.h>
#include "online/netplay_session.h"
#include "online/netplay.h"
#include "online/xbox_det.h"
#include "input/xinput_xbox.h"
#include "menu_shortcut.h"         /* rollback.234 */
#include "../free_camera.h"
#include "../video_settings.h"
#include "../combat_debug.h"
#include "../training_dummy.h"
#include "../debug_capture.h"
#include "../debug_settings.h"
#include "../dip_switches.h"
#include "../doa2u_costumes.h"   /* 1.0.4 */
#include "../doa2u_convert.h"    /* rb305: doa2u_limb_frame */
#include "../doa3pp.h"            /* rollback.474: doa3_version_running */
#include "../doa3pp_costumes.h"   /* rollback.474 */
#define DOA3_RECOMP_MANUAL 1
#include "d2s.h"                   /* rollback.480 */
#include "yozakura.h"              /* rollback.480 */
#include "kokuan.h"

/* Runtime JAPAN/EUROPE dispatch helpers for shared hooks in this file */
#define CALL_GEN(jp, eu) do { if (DOA3_IS_PAL()) { extern void eu_sub_##eu##_gen(void); eu_sub_##eu##_gen(); } else sub_##jp##_gen(); } while (0)
#define CALL_SUB(jp, eu) do { if (DOA3_IS_PAL()) { extern void eu_sub_##eu(void); eu_sub_##eu(); } else sub_##jp(); } while (0)
#include "../game_audio.h"
#include "audio/dsound_hle.h"

#include "../../perf_capture.h"
#include "nv2a/nv2a_submission.h"
#include "nv2a/nv2a_pgraph_d3d11.h"
#include "nv2a/nv2a_targets.h"
#include "nv2a/nv2a_queue.h"
#include "kernel/kernel_replay.h"
#include "../rollback_native_frame.h"

extern uint32_t xbox_HeapAlloc(uint32_t size, uint32_t alignment);
extern void xbox_fiber_yield(void);
extern int  xbox_fiber_active(void);
extern void xbox_fiber_wake(uint32_t event_va);

#if defined(DOA3_XBE_ID_JAPAN)
#include "../rollback_guest_render.inc"
/* The input fiber decodes both players, runs commands, then yields. Keep the
 * virtual dummy input confined to that interval, including command commit. */
void sub_00011980_gen(void);
void sub_00012B60_gen(void);
void sub_001894B0_gen(void);
void doa3_costume_watch(void);
/* Dip "Fix World Map locations on Stage Select" (1.0.0, values from
 * Gultigargar). The stage table 0x29C960 (16 bytes per stage, the world map
 * marker's x at +8) puts Beach (row 2, 0x29C988) at x 0x48 -- Aqua Palace's
 * place -- and Aqua Palace (row 12, 0x29CA28) at 0xB0. On: the two are
 * swapped; off: the original values. Only written while they hold one of the
 * two layouts, so another release's table is left alone. */
void doa3_world_map_apply(void)
{
    if (DOA3_IS_PAL()) return;
    /* rollback.480: the table can be relocated (g_stage_rows, yozakura.c) */
    uint32_t b_at = g_stage_rows + 0x28u, a_at = g_stage_rows + 0xC8u;
    uint16_t beach = MEM16(b_at), aqua = MEM16(a_at);
    int on = dip_get(DIP_WORLD_MAP_LOCATIONS);
    if (!((beach == 0x48 && aqua == 0xB0) || (beach == 0xB0 && aqua == 0x48))) return;
    if (on && beach != 0xB0) { MEM16(b_at) = 0xB0; MEM16(a_at) = 0x48; }
    else if (!on && beach != 0x48) { MEM16(b_at) = 0x48; MEM16(a_at) = 0xB0; }
}
void sub_00011980(void)
{
    CALL_GEN(00011980, 00011980);
    doa3_costume_watch();
    training_input_begin();
}
/* CPU stun handler: Stagger Escape hold for a CPU fighter (0.1.14). */
void sub_00016840_gen(void);
void sub_00016840(void)
{
    training_stagger_cpu_before();
    CALL_GEN(00016840, 00016860);
    training_stagger_cpu_after();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_00012B60(void) { CALL_GEN(00012B60, 00012B60); training_input_end(); }
void sub_001894B0(void) { training_reset(); CALL_GEN(001894B0, 00189E10); }

/* The shared XAPI fiber entry calls these bodies indirectly. Enter explicit
 * continuations here so the original wrapper and guest call frame are retained. */
extern int xbox_fiber_run_restorable_task(uint32_t routine);
void sub_00087420_gen(void);
void sub_00087420(void) { if (!xbox_fiber_run_restorable_task(0x87420)) sub_00087420_gen(); }
void sub_00072070_gen(void);
void sub_00072070(void) { if (!xbox_fiber_run_restorable_task(0x72070)) sub_00072070_gen(); }
void sub_00054110_gen(void);
void sub_000BE4A0_gen(void);
void sub_00054110(void) { if (!xbox_fiber_run_restorable_task(0x54110)) sub_00054110_gen(); }
void sub_000BE4A0(void) { if (!xbox_fiber_run_restorable_task(0xBE4A0)) sub_000BE4A0_gen(); }
void sub_00011110_gen(void);
void sub_000B4720_gen(void);
void sub_000A00D0_gen(void);
void sub_00098DB0_gen(void);
void sub_0007F470_gen(void);
void sub_000235B0_gen(void);
void sub_000BB500_gen(void);
void sub_00011110(void) { if (!xbox_fiber_run_restorable_task(0x11110)) sub_00011110_gen(); }
void sub_000B4720(void) { if (!xbox_fiber_run_restorable_task(0xB4720)) sub_000B4720_gen(); }
void sub_000A00D0(void) { if (!xbox_fiber_run_restorable_task(0xA00D0)) sub_000A00D0_gen(); }
void sub_00098DB0(void) { if (!xbox_fiber_run_restorable_task(0x98DB0)) sub_00098DB0_gen(); }
void sub_0007F470(void) { if (!xbox_fiber_run_restorable_task(0x7F470)) sub_0007F470_gen(); }
void sub_000235B0(void) { if (!xbox_fiber_run_restorable_task(0x235B0)) sub_000235B0_gen(); }
void sub_000BB500(void) { if (!xbox_fiber_run_restorable_task(0xBB500)) sub_000BB500_gen(); }
void sub_001C60AB_gen(void);
void sub_001C60AB(void) { if (!xbox_fiber_run_restorable_task(0x1C60AB)) sub_001C60AB_gen(); }
void sub_000E8030_gen(void);
void sub_00049790_gen(void);
void sub_000691F0_gen(void);
void sub_000E8030(void) { if (!xbox_fiber_run_restorable_task(0xE8030)) sub_000E8030_gen(); }
void sub_00049790(void) { if (!xbox_fiber_run_restorable_task(0x49790)) sub_00049790_gen(); }
void sub_000691F0(void) { if (!xbox_fiber_run_restorable_task(0x691F0)) sub_000691F0_gen(); }
/* rollback.42: blocked save states at the title / menus (rb38); three
 * frame yields, so its continuation records which one it stopped at. */
/* rollback.124: the CRT rand() (LCG 214013 / 2531011, state at the thread
 * data's +0x14). A 4:3 and a 16:9 game drew different win poses and Fight
 * Again stages from calls that depend on the aspect ratio. Same scheduling
 * point as the generated wrapper. */
/* rollback.126: rand() calls made for drawing take their numbers from a
 * random state of their own, so what a player's screen shows cannot move
 * the game's random numbers. rb125's attract-demo traces (4:3, 16:9, 21:9,
 * 32:9 from the same deterministic boot): at 21:9 and 32:9 the particle
 * drawing 0xDDEE0 (D3D render states, 14 calls a frame) runs for
 * particles only those views show; at 4:3 the camera task 0x235B0 (the
 * one building the projection, sub_00027720) picks its next shot
 * (0x2CA40, via 0x37622) a frame earlier. Each shifted every later random
 * number: different win poses and Fight Again stages (rb123 run 2). The
 * drawing state lives in guest RAM at the bottom of the main stack
 * (0xCC0010, the low end of its 256 KB): a rollback
 * restores it with the rest, so a resimulation draws the same numbers, and
 * the memory check leaves the stack out, so two aspect ratios' different
 * draws are not compared. Overwritten, it would only change a particle. */
/* rollback.141: the camera task's numbers get a state of their own
 * (0xCC0018), apart from particle drawing's. rb140 session (Matt 32:9,
 * Gultigargar 16:9), replayed offline at both: the round-end replay chose
 * another camera angle at 32:9 (Matt's frame captures), the camera pages
 * part at frame 33944 and the fighters at 34644, the last frames before the
 * next round's GET READY. Particle drawing runs for what each screen shows,
 * so with one shared state the particles a 32:9 view draws moved the
 * camera's shot choices. */
#define RAND_DRAW_STATE MEM32(0x00CC0010u)
#define RAND_CAM_STATE  MEM32(0x00CC0018u)
static int s_rand_draw_depth[64];
/* 0: the game's own; 1: particle drawing; 2: the camera task */
static int rand_for_drawing(void)
{
    extern int xbox_fiber_current(void);
    extern uint32_t xbox_fiber_current_task(void);
    int f = xbox_fiber_current();
    if (f >= 0 && f < 64 && s_rand_draw_depth[f] > 0) return 1;
    return xbox_fiber_current_task() == 0x235B0u ? 2 : 0;
}
void sub_000DDEE0_gen(void);
void sub_000DDEE0(void)
{
    extern int xbox_fiber_current(void);
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    int f = xbox_fiber_current();
    if (f >= 0 && f < 64) s_rand_draw_depth[f]++;
    sub_000DDEE0_gen();
    if (f >= 0 && f < 64) s_rand_draw_depth[f]--;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.127: srand() (0x1B7C3B: the thread data's +0x14 = the argument)
 * the same way. rb126's traces still differed by aspect ratio: the camera
 * task seeds rand() every frame (sub_00023F80: srand of a camera value), and
 * that seed now has to go to the drawing state too, or it resets the
 * game's own random numbers to a camera-dependent value. */
void sub_001B7C3B_gen(void);
void sub_001B7C3B(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    if (rand_for_drawing()) {
        uint32_t seed = MEM32(g_esp + 4u);           /* the argument, above the return address */
        if (rand_for_drawing() == 2) RAND_CAM_STATE = seed; else RAND_DRAW_STATE = seed;
        g_ecx = seed;
        g_esp += 4u;                                  /* ret */
    } else {
        sub_001B7C3B_gen();
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_001B7C48_gen(void);
void sub_001B7C48(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    if (rand_for_drawing()) {
        /* the CRT's rand(), on the drawing (or camera) state */
        int cam = rand_for_drawing() == 2;
        uint32_t st = (cam ? RAND_CAM_STATE : RAND_DRAW_STATE) * 214013u + 2531011u;
        if (cam) RAND_CAM_STATE = st; else RAND_DRAW_STATE = st;
        g_ecx = st;
        g_eax = (st >> 16) & 0x7FFFu;
        g_esp += 4u;                                  /* ret */
    } else {
        sub_001B7C48_gen();
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.136: sub_0017D7B0, is a sphere (eax: x, y, z, radius) in view:
 * view space through 0xA49220, then the near plane, the horizontal half
 * angle (tan 0x598AF4, sin 0x591FAC, cos 0x5A25D8) and the vertical one
 * (0x596494, 0x596990, 0x596A4C). The camera setup (sub_00029E1F) builds
 * the horizontal angle from the aspect ratio (0x251620 at the port's wide
 * settings), so the answer depends on what a player's screen shows. The
 * wall-tag recording: memory copied from 21:9 into a 32:9 replay at frame
 * 3959 makes 3960 follow 21:9 only with these values (rb135 patch runs),
 * at Matt's first raw tag: the tagged-out fighter leaves until it is out
 * of view, so a wider screen kept it in for longer.
 * Calls from game logic can get the answer for a 16:9 view (the game's
 * own widescreen); drawing keeps each player's own. rb136 runs: the
 * differing calls are all drawing (0x1C6690 fades stage geometry between
 * camera and fighters), so the list stays empty; the raw tag reads the
 * view-projection matrix instead (rollback.137 below). rollback.483: the
 * list and its trace are gone; the wrapper is the plain call. */
void sub_0017D7B0_gen(void);
void sub_0017D7B0(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    sub_0017D7B0_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.137: the camera's combined view-projection matrix, copied by
 * sub_00029E30 from the camera slot (+0x1D0) to 0x598C30, is what decides
 * the raw tag: memory copied from 21:9 into a 32:9 replay at frame 3959
 * makes 3960 follow 21:9 with just 0x598C30..0x598C64 (rb136 patch3 runs);
 * the angles at 0x591FAC / 0x598AF4 and the view test (rb136) do not. Its
 * first column carries the projection's x scale, which sub_00027720 builds
 * from the aspect ratio (0x250EF4 / 0x251620, or 0x250EF0 at 4:3).
 * Two functions take a world point to the screen through it: sub_00058510
 * (pixels, into [esi]) and sub_000A3E70 (half-screen units, into [edi]).
 * A 16:9 twin of the matrix is built here each time the camera is
 * activated, with the game's own sequence for the x scale (sub_00027720,
 * 0x27A15..0x27A5C, with 9/16) and its own multiply (sub_00190064), and
 * kept in guest RAM below the main stack (rolled back with the rest, left
 * out of the memory check like the drawing random state at 0xCC0010).
 * rollback.138: sub_000A3E70 is the one (rb137 runs, 32:9): with the twin
 * there, the wall-tag replay's fighter positions match 16:9 bit for bit
 * from frame 3950 to 12000 (the raw tag travels the 16:9 distance, Ein
 * gets the wall stun); with it for sub_00058510 alone nothing changes.
 * Its only caller is 0xA3FB0 (from 0xA41C0, in the 0xA00D0 task), a few
 * calls a frame. So sub_000A3E70 now uses the twin by default, offline
 * too, and the game plays the same at every aspect ratio; sub_00058510
 * (the 0x691F0 task's drawing) keeps each player's screen. */
#define VP_PROJ   0x00CC0020u   /* 64 bytes: the slot's projection, 16:9 x scale */
#define VP_LOGIC  0x00CC0060u   /* 64 bytes: view x that projection */
#define VP_VALID  0x00CC0014u   /* 'VP16' once built */
void sub_00190064_gen(void);
static void vp169_build(uint32_t camera)
{
    uint32_t regs[] = { eax, ecx, edx, ebx, esi, edi, esp, g_seh_ebp };
    double fp[8], c;
    int top = g_fp_top;
    memcpy(fp, g_fp_stack, sizeof fp);
    memcpy((void *)XBOX_PTR(VP_PROJ), (const void *)XBOX_PTR(camera + 0x190), 64);
    c = (double)MEMF(camera + 0xD8) * (double)MEMF(0x250ED0u);
    c = tan(c) * ((double)MEMF(0x250EF4u) / (double)(9.0f / 16.0f));
    c = (double)MEMF(0x250EF4u) / c;
    c = c * (double)MEMF(camera + 0x3A0);
    MEMF(VP_PROJ) = (float)c;
    PUSH32(esp, VP_PROJ);
    PUSH32(esp, camera + 0x150);
    PUSH32(esp, VP_LOGIC);
    PUSH32(esp, 0);
    sub_00190064_gen();
    eax = regs[0]; ecx = regs[1]; edx = regs[2]; ebx = regs[3];
    esi = regs[4]; edi = regs[5]; esp = regs[6]; g_seh_ebp = regs[7];
    memcpy(g_fp_stack, fp, sizeof fp);
    g_fp_top = top;
    MEM32(VP_VALID) = 0x36315056u;
}
static void vp_call(void (*gen)(void), int wide)
{
    unsigned char save[64];
    if (wide) {
        memcpy(save, (const void *)XBOX_PTR(0x598C30u), 64);
        memcpy((void *)XBOX_PTR(0x598C30u), (const void *)XBOX_PTR(VP_LOGIC), 64);
    }
    gen();
    if (wide) memcpy((void *)XBOX_PTR(0x598C30u), save, 64);
}
static void vp_run(void (*gen)(void), int logic)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    vp_call(gen, logic && MEM32(VP_VALID) == 0x36315056u);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_00058510_gen(void);
void sub_000A3E70_gen(void);
void sub_00058510(void) { vp_run(sub_00058510_gen, 0); }   /* each player's own screen (drawing) */
void sub_000A3E70(void) { vp_run(sub_000A3E70_gen, 1); }   /* rollback.138: the 16:9 twin */
/* rollback.149: boot skips (dip switches; always on in netplay, rb150,
 * so both games boot the same way). Matt's Ghidra
 * export names the boot: the main flow (sub_00087420) runs
 * mp_LoadAndValidateSaveData (0x20DE0), then mp_RunStartupSplashFlow
 * (0x8A440).
 * - Legal text: 0x20DE0 shows it while files are recached or when there is
 *   no save (DOA3SAVE.DAT): a loop drawing 0x5A770 each frame, counter esi,
 *   until esi > 7 x MEM8(0x30E400). A save shows NOW LOADING instead (rb148
 *   boot traces: the Team NINJA movie at frame 245 with a save, 611 without).
 *   Skipped by ending that loop after its first frame.
 * - TECMO logo: 0x8A440's first loop, 168 frames (140.5 at 50 Hz) counted
 *   down in esi, each frame's fade from 0x8AAE0. Skipped the same way.
 * - Team NINJA movie (0x8A440's second loop, via 0x8AD80) and the opening
 *   movie (the first title-attract movie, 0x53E60; rb152) end on any button: START is
 *   pressed for them in XInputGetState on every other frame once the movie
 *   runs. Inputs, not a jump: the game takes its own skip path. */
static int s_boot_splash_seen;   /* 0x8AAE0 ran: the startup splash has begun */
static int s_boot_ninja;         /* 0 not yet, 1 movie running, 2 over */
extern unsigned g_doa3_frames_presented;
static int boot_skip(int d) { return dip_get((dip_switch)d); }
/* rollback.151: no wrappers around 0x20DE0 or 0x8A440. Both wait frames,
 * so they belong to the game-flow task's explicit continuation, which runs
 * their generated bodies and would never run a wrapper's flag
 * (rollback_tasks.py stops its graph at a manual routine and failed the
 * build). The two hooks below are synchronous leaves and tell their
 * screens apart by the caller's own state instead. */
void sub_0005A770_gen(void);
void sub_0005A770(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    /* the legal loop in 0x20DE0 stores ebp = 1 to 0x5A8834 before every
     * call; the other caller (0xC6F00) stores 0. (rb151 also required
     * 0xC59142 == 1, but the loop sets that only in its last 1/7, the
     * fade-out, so the skip never came: rollback.152.) */
    int legal = MEM32(0x5A8834u) == 1u && !s_boot_splash_seen;
    if (legal && boot_skip(DIP_SKIP_BOOT)) {
        /* rollback.153: NOW LOADING in place of the legal text, drawn as
         * 0x20DE0 draws it while it reads a save (0x212F5: 0x3E frames,
         * the same text parameters), then the loop ends. The legal draw
         * itself is not called. */
        static int s_said, s_frames;
        uint32_t sv_eax = eax, sv_ebx = ebx, sv_ecx = ecx, sv_edx = edx, sv_edi = edi;
        uint32_t lang = MEM8(0x59FFAEu);
        MEM32(0x304630u) = 0x3F800000u;
        MEM32(0x30462Cu) = 0x3F800000u;
        MEM8(0x304641u) = 2;
        MEM16(0x30463Cu) = 0x296;
        MEM16(0x30463Eu) = 0x1AC;
        MEM32(0x304628u) = MEM32(MEM32(0x29DAD4u + lang * 4u) + 0x1CCu);
        esi = 0x304628u;
        PUSH32(esp, 0); sub_00059970();
        eax = sv_eax; ebx = sv_ebx; ecx = sv_ecx; edx = sv_edx; edi = sv_edi;
        esi = ++s_frames >= 0x3E ? 0x7FFFFFF0u : 0u;   /* the caller's frame counter */
        if (!s_said) { s_said = 1; fprintf(stderr, "[BOOT] legal screen skipped, NOW LOADING instead (frame %u)\n", g_doa3_frames_presented); fflush(stderr); }
    } else {
        sub_0005A770_gen();
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* 0x18B31B (EU 0x18BC8B) is XGetGameRegion; its sole caller in both JAPAN and
 * EUROPE is the startup splash (0x8A440 / EU 0x8A5A0), which shows the 5-second
 * Microsoft Game Studios logo (0x8AFD0 / EU 0x8B130) when region == 4 (PAL). */
void sub_0018B31B_gen(void);
void sub_0018B31B(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    CALL_GEN(0018B31B, 0018BC8B);
    if (eax == 4u && boot_skip(DIP_SKIP_BOOT)) {
        fprintf(stderr, "[BOOT] Microsoft logo skipped (frame %u)\n", g_doa3_frames_presented); fflush(stderr);
        eax = 0;
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* 0x8AAE0 (EU 0x8AC40) is called only by the startup splash 0x8A440 (EU 0x8A5A0) */
void sub_0008AAE0_gen(void);
void sub_0008AAE0(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    s_boot_splash_seen = 1;
    CALL_GEN(0008AAE0, 0008AC40);
    if (s_boot_ninja == 0 && boot_skip(DIP_SKIP_BOOT) && esi > 1u) {
        fprintf(stderr, "[BOOT] TECMO logo skipped (frame %u)\n", g_doa3_frames_presented); fflush(stderr);
        esi = 1;                     /* the caller's countdown: its loop ends */
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.152: the opening movie at boot is the title-attract strand's
 * movie action (mp_RunTitleAttractStrand case 2, 0x53E60 / EU 0x53E40, which polls
 * 0x8AD80 / EU 0x8AEE0 while 0x5A697D / EU 0x5A73BD is set), not 0xD7490: that is
 * the title screen's idle movie, which rb149-151 took for it. Only the first
 * 0x53E60 movie after boot is skipped; later attract cycles play it as usual. */
static int s_boot_op;             /* 0 not yet, 1 running, 2 over */
static unsigned s_boot_op_frame;  /* last frame 0x53E60 ran with a movie */
void sub_00053E60_gen(void);
void sub_00053E60(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    uint32_t op_va = DOA3_IS_PAL() ? 0x5A73BDu : 0x5A697Du;
    if (s_boot_op < 2 && MEM8(op_va)) { s_boot_op = 1; s_boot_op_frame = g_doa3_frames_presented; }
    CALL_GEN(00053E60, 00053E40);
    if (s_boot_op == 1 && !MEM8(op_va)) s_boot_op = 2;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* START for the boot movies, every other frame while one runs. The Team
 * NINJA movie is the first 0x8AD80 (EU 0x8AEE0) movie after the splash begins;
 * the window closes when it ends, so later movies are never touched. */
int doa3_boot_skip_press(void)
{
    uint32_t state_va = DOA3_IS_PAL() ? 0x5C9E24u : 0x5C93D4u;
    uint32_t frame_va = DOA3_IS_PAL() ? 0x5C9E2Au : 0x5C93DAu;
    int on = 0;
    if (s_boot_splash_seen && s_boot_ninja < 2) {
        int playing = MEM8(state_va) == 1;
        if (playing) s_boot_ninja = 1;
        else if (s_boot_ninja == 1) s_boot_ninja = 2;
        if (playing && boot_skip(DIP_SKIP_BOOT) && MEM16(frame_va) >= 2) on = 1;
    }
    if (s_boot_op == 1) {
        if (g_doa3_frames_presented - s_boot_op_frame > 2u) s_boot_op = 2;   /* left the movie another way */
        else if (boot_skip(DIP_SKIP_BOOT) && MEM8(state_va) == 1 && MEM16(frame_va) >= 2) {
            static int s_said;
            if (!s_said) { s_said = 1; fprintf(stderr, "[BOOT] opening movie skipped (frame %u)\n", g_doa3_frames_presented); fflush(stderr); }
            on = 1;
        }
    }
    /* rollback.154: the music level (the movies' volume too) is held at 0
     * from the end of the Team NINJA movie until the skipped opening is
     * torn down (a few frames after START takes; its fade-in, before START
     * can take, and its fade-out are not heard). Released too if no
     * attract movie starts within 20 s of Team NINJA. Offline only: game_audio leaves the
     * Options bytes alone in netplay. */
    {
        static int s_mute_state;          /* 0 waiting, 1 holding, 2 done */
        static unsigned s_mute_from;
        if (s_mute_state == 0 && s_boot_ninja == 2) {
            if (boot_skip(DIP_SKIP_BOOT)) { s_mute_state = 1; s_mute_from = g_doa3_frames_presented; }
            else s_mute_state = 2;
        }
        if (s_mute_state == 1 && (s_boot_op == 2 ||
                                  (s_boot_op == 0 && g_doa3_frames_presented - s_mute_from > 1200u)))
            s_mute_state = 2;
        {   extern void game_audio_boot_mute(int on);
            game_audio_boot_mute(s_mute_state == 1); }
    }
    return on && !(g_doa3_frames_presented & 1u);
}
/* rollback.158: Co-Op Time Attack Tag and Survival Tag. 0xD8CE0 sets up the
 * controllers for a one-controller mode: the chooser (eax, a controller
 * index) on its side (its +0x2A, index & 1), the four slot ports
 * 0x30E3F4..7 all the chooser, the two-humans flags 0x596A40/41 cleared.
 * The Singles/Tag menu of Time Attack and Survival (0xD9390) calls it
 * after setting IsTagMode 0xC59866 and the mode 0x596A33. In a Co-Op
 * session, with Tag chosen, the other player joins the chooser's side as
 * its partner, the way Tag Battle's team screen (0xD8B50) does it: active
 * in the controller list, the same side, partner slot 0x30E3F6[side] and
 * the two-humans flag. The fights then read the partner from there (the
 * Tag Battle path); the character select is the game's own.
 * DOA3_COOP_TEST=1 does the same offline (controller 2 joins controller 1,
 * or the reverse), to try it without a session. */
static int coop_session(void)
{
    extern int netboot_coop(void);
    extern int netplay_active(void);
    static int s_test = -1;
    if (s_test < 0) { const char *v = getenv("DOA3_COOP_TEST"); s_test = v && *v && strcmp(v, "0") ? 1 : 0; }
    return netplay_active() ? netboot_coop() : s_test;
}
/* rollback.170: the Co-Op partner picks their own character. Matt's F9
 * snapshots: Tag Battle with two players on one team has the same slot
 * ports, claims and two-humans flag as rb158/159's join; what differs is
 * how the select finds a controller's slot. 0xCCEF0 (slot) and 0xCCFE0
 * (member) take it from the controller entry's own slot (+0x1A of the
 * record, the list's +0x2A) only in Tag Battle / Versus Tag with
 * 0x596A40[side] set; Time Attack and Survival count it from the picks
 * made (+0x19), so both controllers (no picks) got slot 0. In a Co-Op
 * Time Attack / Survival Tag with the flag set, these two now run with
 * the battle mode 0x596A33 shown as Tag Battle (9), for the call only. */
static int coop_select_on(void)
{
    static int s_on = -1;
    if (s_on < 0) { const char *v = getenv("DOA3_COOP_SELECT"); s_on = !(v && *v == '0'); }
    return s_on;
}
/* 0: the game's own lookup; 1: as Tag Battle (the record's own slot);
 * 2: Sparring Tag's chooser, whose picks skip the partner's slot.
 * rollback.171, Sparring Tag (Matt: the chooser picks the first fighter,
 * then the opponent, while the partner picks the second): its lookup
 * counts picks 0 = own slot, 1 = the partner slot, 2 = the opponent. The
 * partner's record (slot side + 2) goes as Tag Battle; the chooser's
 * counts as 0, then 2 (the opponent) after its own pick. */
/* rollback.177: Tag Sparring's chooser record and side, from the join. Its
 * slot +0x1A is moved to the opponent's (side ^ 1) once its own pick is
 * made, so the select's same-team rules (they compare the records' +0x1A
 * sides directly: 0xCCC70's costumes, the duplicate character check) see
 * the opponent's cursor as the other team (Matt: the opponent hover kept
 * the partner's costume and blocked the partner's character). */
static uint32_t s_coop_chooser_rec;
static uint8_t s_coop_chooser_side;
/* rollback.181: the chooser's own pick as the select keeps it: character,
 * cursor position and the costume index stored at rec[cursor] */
static uint8_t s_coop_own_char = 0xFF, s_coop_own_cursor, s_coop_own_costume;
/* rollback.182: Sparring (singles): the other player's record, the dummy */
static uint32_t s_coop_dummy_rec;
static int coop_select_kind(uint32_t rec)
{
    uint8_t m = MEM8(0x596A33u), slot = MEM8(rec + 0x1Au);
    /* rollback.182: Sparring (singles), the chooser and the dummy's player:
     * kind 3, each makes one pick for its own slot */
    if (coop_select_on() && coop_session() && m == 7 && !MEM8(0xC59866u) && s_coop_dummy_rec &&
        (rec == s_coop_chooser_rec || rec == s_coop_dummy_rec))
        return 3;
    if (!coop_select_on() || !coop_session() || !MEM8(0xC59866u) || slot > 3u) return 0;
    if ((m == 11 || m == 7) && rec == s_coop_chooser_rec && MEM8(0x596A40u + s_coop_chooser_side))
        return 2;
    if (!MEM8(0x596A40u + (slot & 1u))) return 0;
    if (m == 3 || m == 5) return 1;
    if (m == 11 || m == 7) return slot >= 2u ? 1 : 0;   /* rollback.172: 7 with IsTagMode too */
    return 0;
}
static void coop_select_call(void (*fn)(void))
{
    uint32_t rec = eax;
    int kind = coop_select_kind(rec);
    if (kind) {
        /* rollback.176 diagnostics (Tag Sparring's duplicate and costume
         * rules): the select's per-side picks whenever they change */
        static uint8_t s_last[30];
        static int s_lines;
        uint8_t now[30];
        int i;
        for (i = 0; i < 10; i++) { now[i] = MEM8(0x588838u + i); now[10 + i] = MEM8(0x5A26F8u + i); now[20 + i] = MEM8(0x9B7C00u + i); }
        if (memcmp(now, s_last, sizeof now) && s_lines < 120) {
            s_lines++;
            memcpy(s_last, now, sizeof now);
            fprintf(stderr, "[COOP] select (frame %u, mode %u): chars", g_doa3_frames_presented, MEM8(0x596A33u));
            for (i = 0; i < 10; i++) fprintf(stderr, " %02X", now[i]);
            fprintf(stderr, " costumes");
            for (i = 0; i < 10; i++) fprintf(stderr, " %02X", now[10 + i]);
            fprintf(stderr, " 9B7C00");
            for (i = 0; i < 10; i++) fprintf(stderr, " %02X", now[20 + i]);
            fprintf(stderr, "\n");
            fflush(stderr);
        }
    }
    if (kind == 1) {
        uint8_t m = MEM8(0x596A33u);
        MEM8(0x596A33u) = 9;
        fn();
        MEM8(0x596A33u) = m;
    } else if (kind == 3) {
        /* rollback.182: Sparring's lookup counts picks 0 = own slot, then
         * the other side's: shown as 0, each record's one pick is its own
         * slot (the chooser's own, the dummy player's the dummy's) */
        uint8_t p = MEM8(rec + 0x19u);
        MEM8(rec + 0x19u) = 0;
        fn();
        MEM8(rec + 0x19u) = p;
    } else if (kind == 2) {
        /* rollback.175: shown as 2 (the opponent) for any pick after its
         * own; rollback.177: and with its own side's slot for the lookup */
        uint8_t p = MEM8(rec + 0x19u), sl = MEM8(rec + 0x1Au);
        if (p >= 1u) MEM8(rec + 0x19u) = 2;
        MEM8(rec + 0x1Au) = s_coop_chooser_side;
        fn();
        MEM8(rec + 0x19u) = p;
        MEM8(rec + 0x1Au) = sl;
    } else {
        fn();
    }
}
void sub_000CCEF0_gen(void);
void sub_000CCEF0(void) { coop_select_call(sub_000CCEF0_gen); }
/* rollback.175: Tag Sparring's select is done when each active record has
 * made three picks (its two fighters and the opponent): Matt's rb174 test,
 * the partner asked three times for its slot and the chooser twice for the
 * opponent. 0xCC760 (a pick confirmed; eax = the controller, the list on
 * the stack) counts the record's +0x19 up and then checks for the end, so
 * before it: the partner's one pick counts as its last (0 -> 2, then 3),
 * and the chooser's opponent pick too (1 -> 2, then 3). */
void sub_000CC760_gen(void);
void sub_000CC760(void)
{
    uint32_t idx = eax & 0xFFu, list = MEM32(esp + 4), rec = list + idx * 0x38u + 0x10u;
    uint8_t m = MEM8(0x596A33u);
    if (idx < 4u && (m == 11 || m == 7)) {
        int kind = coop_select_kind(rec);
        uint8_t p = MEM8(rec + 0x19u);
        if (kind == 3 && p == 0u) MEM8(rec + 0x19u) = 1;   /* rollback.182: one pick ends at 2 */
        else if (kind == 1 && p < 2u) MEM8(rec + 0x19u) = 2;
        else if (kind == 2 && p == 1u) MEM8(rec + 0x19u) = 2;
        /* rollback.178: the first pick moves the cursor to the opponent's slot
         * inside this call, with its costume chosen against the other team:
         * be on the opponent's side for that already (Matt: it landed on the
         * partner's costume until moved off and back) */
        if (kind == 2 && p == 0u) {
            MEM8(rec + 0x1Au) = (uint8_t)(s_coop_chooser_side ^ 1u);
            s_coop_own_cursor = MEM8(rec + 0x16u);                  /* rollback.181 */
            s_coop_own_costume = MEM8(rec + s_coop_own_cursor);
            s_coop_own_char = 0;   /* the pick is known */
        }
        sub_000CC760_gen();
        if (kind == 2 && MEM8(rec + 0x19u) >= 1u)
            MEM8(rec + 0x1Au) = (uint8_t)(s_coop_chooser_side ^ 1u);   /* rollback.177 */
        return;
    }
    sub_000CC760_gen();
}
void sub_000CCFE0_gen(void);
void sub_000CCFE0(void) { coop_select_call(sub_000CCFE0_gen); }
/* rollback.178: 0xCCD90 (ecx = side, the character on the stack) blocks a
 * character the side's main player (the record of 0x30E3F4[side], if
 * active) is on. In Co-Op Tag Sparring that is the chooser, who is on the
 * opponent's pick by then: the partner could not take the opponent's
 * character (Matt). Once the chooser is on the opponent's side, its record
 * does not count for its own side's check. */
void sub_000CCD90_gen(void);
void sub_000CCD90(void)
{
    uint32_t idx = ecx & 0xFFu, ch = MEM8(esp + 4);
    int coop = s_coop_chooser_rec && coop_session() && (MEM8(0x596A33u) == 11 || MEM8(0x596A33u) == 7);
    /* rollback.179: ecx may be a slot (0-3), not just a side: any slot of
     * the chooser's side whose port is the chooser's */
    /* rollback.180: the log shows the partner's checks come with ecx = 2
     * (its own slot), whose port is the partner's: 0xCCD90 then finds its
     * teammate through 0xCCEA0, which is the chooser. Any check on the
     * chooser's side, once the chooser is on the opponent's pick. */
    if (coop && idx < 4u && (idx & 1u) == s_coop_chooser_side &&
        MEM8(s_coop_chooser_rec + 0x1Au) == (uint8_t)(s_coop_chooser_side ^ 1u)) {
        uint8_t act = MEM8(s_coop_chooser_rec + 0x13u);
        MEM8(s_coop_chooser_rec + 0x13u) = 0;
        sub_000CCD90_gen();
        MEM8(s_coop_chooser_rec + 0x13u) = act;
    } else {
        sub_000CCD90_gen();
    }
    if (coop && (eax & 0xFFu)) {
        static int s_n;
        if (s_n < 60) {
            s_n++;
            fprintf(stderr, "[COOP] 0xCCD90 blocks: ecx %u char %02X ports %u %u %u %u chooser slot %u\n",
                    idx, ch, MEM8(0x30E3F4u), MEM8(0x30E3F5u), MEM8(0x30E3F6u), MEM8(0x30E3F7u),
                    MEM8(s_coop_chooser_rec + 0x1Au));
            fflush(stderr);
        }
    }
}
static void coop_join(uint32_t list, uint32_t chooser, const char *what);
/* rollback.182: Sparring (singles): the other player joins on the other
 * side as the dummy's player, the way Versus adds a challenger (0xD8CE0's
 * second argument): active in the list (+0x23), claimed, its slot the
 * other side's (+0x2A), the team screen's 0x9B7D48/49. The select then
 * gives it the dummy's slot (0xCCEF0 counts a record's first pick as its
 * own side), and the fight's hand-off gives it the dummy. */
static void coop_join_dummy(uint32_t list, uint32_t chooser)
{
    uint32_t other = chooser ^ 1u;
    uint8_t side = (uint8_t)(MEM8(list + chooser * 0x38u + 0x2Au) & 1u), o = (uint8_t)(side ^ 1u);
    s_coop_dummy_rec = 0;
    if (!(MEM32(0x73C8C8u) & (1u << other))) {
        fprintf(stderr, "[COOP] Sparring: no dummy player (controller %u not connected)\n", other + 1u);
        fflush(stderr);
        return;
    }
    MEM8(list + other * 0x38u + 0x23u) = 1;
    MEM8(0xC5985Cu + other) = 1;
    MEM8(list + other * 0x38u + 0x2Au) = o;
    MEM8(0x9B7D48u + other * 2u) = MEM8(0x29B790u + o);
    MEM8(0x9B7D49u + other * 2u) = o;
    /* rollback.183: the other side's slot ports too, as Versus does for a
     * challenger (0xD8CE0 left all four on the chooser). Matt: with Player 2
     * choosing, the two players drove each other's fighter (the fight takes
     * the human side from the select, and its port from here), the select
     * labelled the left slot PLAYER-2, and the dummy's player could not
     * pause. */
    MEM8(0x30E3F4u + o) = (uint8_t)other;
    MEM8(0x30E3F6u + o) = (uint8_t)other;
    s_coop_chooser_rec = list + chooser * 0x38u + 0x10u;
    s_coop_chooser_side = side;
    s_coop_dummy_rec = list + other * 0x38u + 0x10u;
    fprintf(stderr, "[COOP] Sparring: controller %u joins on side %u as the dummy's player\n", other + 1u, o);
    fflush(stderr);
}
/* rollback.184: back to the Sparring select from the pause runs 0xCAAA0
 * alone (Matt's rb182 log: no second 0xD8CE0), which builds the select
 * again for one controller: the left slot read PLAYER-2 and the right one
 * COM. Put the dummy's player back the way coop_join_dummy set it. */
static void coop_dummy_reapply(uint32_t list)
{
    uint32_t chooser, other;
    uint8_t side, o;
    if (!s_coop_dummy_rec || !s_coop_chooser_rec ||
        s_coop_chooser_rec < list + 0x10u || s_coop_chooser_rec >= list + 0x10u + 4u * 0x38u ||
        s_coop_dummy_rec < list + 0x10u || s_coop_dummy_rec >= list + 0x10u + 4u * 0x38u)
        return;
    chooser = (s_coop_chooser_rec - list - 0x10u) / 0x38u;
    other = (s_coop_dummy_rec - list - 0x10u) / 0x38u;
    side = s_coop_chooser_side;
    o = (uint8_t)(side ^ 1u);
    MEM8(list + chooser * 0x38u + 0x23u) = 1;
    MEM8(list + chooser * 0x38u + 0x2Au) = side;
    MEM8(0xC5985Cu + chooser) = 1;
    MEM8(0x30E3F4u + side) = (uint8_t)chooser;
    MEM8(0x30E3F6u + side) = (uint8_t)chooser;
    MEM8(list + other * 0x38u + 0x23u) = 1;
    MEM8(0xC5985Cu + other) = 1;
    MEM8(list + other * 0x38u + 0x2Au) = o;
    MEM8(0x9B7D48u + other * 2u) = MEM8(0x29B790u + o);
    MEM8(0x9B7D49u + other * 2u) = o;
    MEM8(0x30E3F4u + o) = (uint8_t)other;
    MEM8(0x30E3F6u + o) = (uint8_t)other;
    /* rollback.185: the select labels a side by its fighter's IsHuman
     * (0x59CF58 + side * 0x68), which 0xCA620 sets for every active record
     * on the way in but 0xCAAA0 leaves as the fight had it: the dummy's side
     * not human, so it read COM (Matt's rb184 test: PLAYER-1 and COM. either
     * way) */
    MEM8(0x59CF58u + side * 0x68u) = 1;
    MEM8(0x59CF58u + o * 0x68u) = 1;
}
/* rollback.234: the netplay room's Press Start shortcut (menu_shortcut.c)
 * on the main menu's page (0) and the Singles/Tag page (2). Both are
 * cdecl with the menu object at [esp+4]. */
void sub_000D4A50_gen(void);
void sub_000D4A50(void)
{
    menu_press pr;
    menu_shortcut_page0(MEM32(esp + 4), &pr);
    sub_000D4A50_gen();
    menu_shortcut_end(&pr);
}
void sub_000D4B90_gen(void);
void sub_000D4B90(void)
{
    menu_press pr;
    menu_shortcut_page2(MEM32(esp + 4), &pr);
    sub_000D4B90_gen();
    menu_shortcut_end(&pr);
}
void sub_000D8CE0_gen(void);
void sub_000D8CE0(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    uint32_t chooser = eax, list = MEM32(esp + 4);
    uint8_t mode = MEM8(0x596A33u);
    sub_000D8CE0_gen();
    /* rollback.160: off unless DOA3_COOP_SELECT=1. With the partner in the
     * controller list the select screen let both cursors drive the first
     * pick and nobody pick the second (rb158/159, Matt's tests). The
     * partner now takes over in the fights only (training_dummy.c), and
     * the chooser picks both, as in Tag Sparring. Kept for the research
     * into the select's own two-player path. */
    /* rollback.170: on again (DOA3_COOP_SELECT=0 turns it off), with the
     * select's slot lookups made to follow the controller's own slot
     * (0xCCEF0 / 0xCCFE0 below). */
    /* rollback.174: Tag Sparring too. Sparring's Singles/Tag choice goes
     * through the same menu as Time Attack's (0xD9390, which takes the
     * chooser from +0x234/+0x235 that 0xD9C70 sets for Sparring) and then
     * here; rb171-173 hooked the Watch menu (0xD9CE0) and 0xD9880. */
    if (coop_select_on() && coop_session() && MEM8(0xC59866u) &&
        (mode == 3 || mode == 5 || mode == 11 || mode == 7) && chooser < 2u)
        coop_join(list, chooser, mode == 3 ? "Time Attack" : mode == 5 ? "Survival" : "Sparring");
    else if (coop_select_on() && coop_session() && !MEM8(0xC59866u) && mode == 7 && chooser < 2u)
        coop_join_dummy(list, chooser);
    else
        s_coop_dummy_rec = 0;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
static void coop_join(uint32_t list, uint32_t chooser, const char *what)
{
    uint32_t rec = list + chooser * 0x38u + 0x10u;
    /* rollback.179: back to Tag Sparring's select from the pause goes
     * through the Singles/Tag setup again (Matt's rb178 log: a second join,
     * no 0xCAAA0), and 0xCA620 takes the chooser's first pick from its
     * entry's +0x24, which holds its last pick, the opponent. On a second
     * join with the same record, put the fight's own character back
     * (0x59CF44 / 0x5A2620, side * 5) with its cursor (+0x26, from
     * 0x9B7688 as 0xCAAA0 does). */
    if (what[0] == 'S' && rec == s_coop_chooser_rec) {
        uint32_t side = MEM8(list + chooser * 0x38u + 0x2Au) & 1u;
        uint8_t ch = MEM8(0x59CF44u + side * 5u);
        if (ch < 0x19u) {
            uint8_t cur = MEM8(0x9B7688u + ch);
            if ((int)cur > (int)MEM32(0x29CB14u) - 1) cur = 0;
            MEM8(rec + 0x14u) = ch;
            MEM8(rec + 0x15u) = MEM8(0x5A2620u + side * 5u);
            MEM8(rec + 0x16u) = cur;
            fprintf(stderr, "[COOP] back to the Sparring select: the chooser on character %02X costume %u (cursor %u)\n",
                    ch, MEM8(rec + 0x15u), cur);
            fflush(stderr);
        }
    }
    s_coop_chooser_rec = rec;                                 /* rollback.177 */
    s_coop_chooser_side = (uint8_t)(MEM8(list + chooser * 0x38u + 0x2Au) & 1u);
    {
        uint32_t other = chooser ^ 1u;
        uint8_t side = MEM8(list + chooser * 0x38u + 0x2Au);
        if (side < 2 && (MEM32(0x73C8C8u) & (1u << other))) {
            MEM8(list + other * 0x38u + 0x23u) = 1;
            MEM8(0xC5985Cu + other) = 1;
            /* +0x2A is the controller's slot 0-3 (Tag Battle's 0xD8B50 copies
             * the team screen's 0x9B7D49 there): 0/1 the sides' first
             * fighters, 2/3 their partners. rb158 put the side there, so
             * both cursors drove the first pick (Matt's test). */
            MEM8(list + other * 0x38u + 0x2Au) = (uint8_t)(side + 2u);
            MEM8(0x30E3F6u + side) = (uint8_t)other;
            MEM8(0x9B7D48u + other * 2u) = MEM8(0x29B790u + side + 2u);
            MEM8(0x9B7D49u + other * 2u) = (uint8_t)(side + 2u);   /* rollback.170: as Tag Battle's team screen */
            MEM8(0x596A40u + side) = 1;
            fprintf(stderr, "[COOP] %s Tag: controller %u joins controller %u on side %u as the partner (slot %u)\n",
                    what, other + 1u, chooser + 1u, side, side + 2u);
            fflush(stderr);
        } else {
            fprintf(stderr, "[COOP] %s Tag: no partner (controller %u %s, side %u)\n",
                    what, other + 1u,
                    (MEM32(0x73C8C8u) & (1u << other)) ? "connected" : "not connected", side);
            fflush(stderr);
        }
    }
}
/* rollback.167: the character select again from the pause (0xCAAA0): a
 * Co-Op Time Attack / Survival Tag side goes back to one controller first
 * (training_dummy.c). */
void sub_000CAAA0_gen(void);
void sub_000CAAA0(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    /* rollback.170: with the partner's own pick on, the select runs Tag
     * Battle's two-human path again from the pause */
    {   static int s_n;   /* rollback.180: is this the way back? */
        if (s_n < 10) { s_n++; fprintf(stderr, "[COOP] 0xCAAA0: game mode %u battle mode %u tag %u two %u %u\n",
            MEM8(0x5A2858u), MEM8(0x596A33u), MEM8(0xC59866u), MEM8(0x596A40u), MEM8(0x596A41u)); fflush(stderr); } }
    if (!coop_select_on()) training_coop_select_reset();
    else {
        /* rollback.176: Co-Op Tag Sparring. With the two-humans flag, 0xCAAA0
         * takes each claimed controller's last pick (its entry's +0x24 char,
         * +0x25 costume) for its own slot; the chooser's last pick is the
         * opponent, so its first fighter came back as the opponent (Matt).
         * Put the chooser's own pick (0x588838 / 0x5A26F8 at side * 5) back
         * in its entry first. */
        uint32_t list = MEM32(esp + 4);
        uint8_t m = MEM8(0x596A33u);
        uint8_t gm = MEM8(0x5A2858u);
        (void)m;
        /* rollback.178: no IsTagMode / battle-mode test: going back from the
         * pause the battle mode reads 7 (Matt's rb176 log) */
        (void)gm;
        /* rollback.180: the game mode reads 1 (menus) there; go by the
         * battle mode (7 or 11) and the side's two-humans flag */
        if (coop_session() && (m == 11 || m == 7) && s_coop_chooser_rec &&
            MEM8(0x596A40u + s_coop_chooser_side) &&
            s_coop_chooser_rec >= list + 0x10u && s_coop_chooser_rec < list + 0x10u + 4u * 0x38u) {
            /* rollback.177: the chooser's slot back on its own side (it was
             * moved to the opponent's), and its own pick from the fight's
             * 0x59CF44 / 0x5A2620 (0x588838 is already overwritten here:
             * Matt's rb176 log) */
            uint32_t e = s_coop_chooser_rec - 0x10u, side = s_coop_chooser_side;
            MEM8(e + 0x2Au) = (uint8_t)side;
            MEM8(e + 0x24u) = MEM8(0x59CF44u + side * 5u);
            MEM8(e + 0x25u) = MEM8(0x5A2620u + side * 5u);
            if (MEM8(e + 0x24u) < 0x19u) {
                uint8_t cur = MEM8(0x9B7688u + MEM8(e + 0x24u));
                if ((int)cur > (int)MEM32(0x29CB14u) - 1) cur = 0;
                MEM8(e + 0x26u) = cur;
            }
            /* rollback.181: the costume shown is the per-cursor index at
             * rec[cursor], which still held the opponent's hover there
             * (Matt: Kasumi came back in costume 3, the opponent's) */
            if (s_coop_own_char != 0xFF && s_coop_own_cursor < 0x20u) {
                MEM8(e + 0x26u) = s_coop_own_cursor;
                MEM8(s_coop_chooser_rec + s_coop_own_cursor) = s_coop_own_costume;
            }
            fprintf(stderr, "[COOP] back to the Sparring select: the chooser's cursor on character %02X costume %u\n",
                    MEM8(e + 0x24u), MEM8(e + 0x25u));
            fflush(stderr);
        }
    }
    {   /* rollback.184: Co-Op Sparring (singles) */
        uint32_t list = MEM32(esp + 4);
        int dummy = coop_select_on() && coop_session() && MEM8(0x596A33u) == 7 && !MEM8(0xC59866u) && s_coop_dummy_rec;
        if (dummy) coop_dummy_reapply(list);
        sub_000CAAA0_gen();
        if (dummy) {
            coop_dummy_reapply(list);
            fprintf(stderr, "[COOP] back to the Sparring select: controller %u on side %u, the dummy's player on side %u (ports %u %u %u %u)\n",
                    (unsigned)((s_coop_chooser_rec - list - 0x10u) / 0x38u) + 1u, s_coop_chooser_side, s_coop_chooser_side ^ 1u,
                    MEM8(0x30E3F4u), MEM8(0x30E3F5u), MEM8(0x30E3F6u), MEM8(0x30E3F7u));
            fflush(stderr);
        }
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.186: Co-Op Singles Sparring, the pause menu. Its controller
 * 0xC58E17 is set to whoever paused (0x596A24) only with the tag flag and
 * the side's two-humans flag; otherwise it stays on the human side's
 * player, so the dummy's player could pause (rb185) but not drive the
 * menu (Matt). On opening, hand it to the player who paused; on closing,
 * put it back. */
static int coop_singles_sparring(void)
{
    return coop_select_on() && coop_session() && MEM8(0x596A33u) == 7 && !MEM8(0xC59866u) && s_coop_dummy_rec;
}
void sub_001895D0_gen(void);
void sub_001895D0(void)
{
    static int s_saved;
    static uint8_t s_old;
    int opening = MEM8(0xC58E3Au) == 0;
    sub_001895D0_gen();
    if (opening && MEM8(0xC58E3Au) && coop_singles_sparring() && MEM8(0x596A24u) < 2u &&
        MEM8(0x596A24u) != MEM8(0xC58E17u)) {
        s_old = MEM8(0xC58E17u);
        s_saved = 1;
        MEM8(0xC58E17u) = MEM8(0x596A24u);
        fprintf(stderr, "[COOP] Sparring pause: the menu on the Player %u controller (was %u)\n",
                MEM8(0xC58E17u) + 1u, s_old + 1u);
        fflush(stderr);
    } else if (s_saved && (eax & 1u) && !MEM8(0xC58E3Au)) {
        MEM8(0xC58E17u) = s_old;
        s_saved = 0;
    }
}
/* rollback.186: the stage select's controller (list +0x233), chosen by
 * 0xD7660: with both fighters human it takes side 1's port (Versus), so in
 * Co-Op Singles Sparring the right side's player picked the stage whoever
 * chose (Matt). The chooser picks it, as the mode does with one player. */
void sub_000D7660_gen(void);
void sub_000D7660(void)
{
    uint32_t list = esi;
    /* rollback.187: Co-Op Tag Sparring too (Matt: Player 1 picked the
     * stage whoever chose; with the dummy's side not human 0xD7660 takes
     * the first claimed controller) */
    int tag = coop_select_on() && coop_session() && MEM8(DOA3_VA(0xC59866u)) &&
              (MEM8(DOA3_VA(0x596A33u)) == 7 || MEM8(DOA3_VA(0x596A33u)) == 11);
    d2s_stage_list_refresh();   /* 2026-12-23: the DOA2U stage switch, changed since the mode was entered */
    CALL_GEN(000D7660, 000D7720);
    if ((coop_singles_sparring() || tag) && s_coop_chooser_rec >= list + 0x10u &&
        s_coop_chooser_rec < list + 0x10u + 4u * 0x38u) {
        uint8_t c = (uint8_t)((s_coop_chooser_rec - list - 0x10u) / 0x38u);
        if (MEM8(list + 0x233u) != c) {
            fprintf(stderr, "[COOP] Sparring stage select: the chooser's Player %u controller (was %u)\n",
                    c + 1u, MEM8(list + 0x233u) + 1u);
            fflush(stderr);
        }
        MEM8(list + 0x233u) = c;
    }
}
/* rollback.187: Co-Op Singles Sparring, the human side. The select's setup
 * (0xCA620) takes the human side 0x598AF2 (and 0x5A0CD7) as "side 0 is not
 * human", which with both records active is always side 0. The fight's
 * start (0xD5570) then makes the other side the dummy and Sparring's setup
 * (0x1894B0) puts the menu and the input display (0xC58E17) on side 0's
 * player: with Player 2 choosing, the input display showed Player 1's
 * controller (Matt). The chooser's side is the human side, as when one
 * player chooses. */
void sub_000CA620_gen(void);
void sub_000CA620(void)
{
    sub_000CA620_gen();
    if (coop_singles_sparring() && s_coop_chooser_side < 2u && MEM8(0x598AF2u) != s_coop_chooser_side) {
        fprintf(stderr, "[COOP] Sparring: the human side is the chooser's, side %u (was %u)\n",
                s_coop_chooser_side, MEM8(0x598AF2u));
        fflush(stderr);
        MEM8(0x598AF2u) = s_coop_chooser_side;
        MEM8(0x5A0CD7u) = s_coop_chooser_side;
    }
}
/* rollback.176: Co-Op Sparring, the reset on BACK (0x189590, each frame
 * outside the pause): it reads BACK from the Sparring menu's controller
 * 0xC58E17, which the pause sets to whoever paused (0x1895D0, with the
 * two-humans flag), so after a pause only that player could reset (Matt).
 * In a Co-Op Sparring, a BACK from either player now counts: the call
 * runs with 0xC58E17 on the player who pressed it. */
void sub_00189590_gen(void);
void sub_00189590(void)
{
    uint8_t m = MEM8(0x5A2858u);
    if (coop_session() && (m == 7 || m == 11)) {
        uint8_t own = MEM8(0xC58E17u), p;
        for (p = 0; p < 2u; p++) {
            if (p != own && (MEM8(0x73C8D8u + p * 0x2Cu) & 0x20) && !(MEM8(0x73C8D8u + own * 0x2Cu) & 0x20)) {
                MEM8(0xC58E17u) = p;
                sub_00189590_gen();
                MEM8(0xC58E17u) = own;
                return;
            }
        }
    }
    sub_00189590_gen();
}
void sub_000851A0_gen(void);
void sub_000851A0(void) { if (!xbox_fiber_run_restorable_task(0x851A0)) sub_000851A0_gen(); }

/* Observe the actual collision pass after its existing game logic completes.
 * The helper never touches guest registers, x87 state, or guest memory. */
void sub_0007F1A0_gen(void);
void sub_0007F1A0(void)
{
    CALL_GEN(0007F1A0, 0007F060);
    combat_debug_capture();
}

void sub_000B7180_gen(void);
void sub_000B9980_gen(void);
void sub_000B7180(void)
{
    CombatContact contact = combat_debug_contact_begin();
    CALL_GEN(000B7180, 000B73C0);
    combat_debug_contact_end(contact);
}
void sub_000B9980(void)
{
    CALL_GEN(000B9980, 000B9BC0);
    { extern void doa3_perf_logic_sample(void); doa3_perf_logic_sample(); }
    combat_debug_logic_tick();
    { extern void training_fight_tick(void); training_fight_tick(); }   /* rollback.430 */
}

/* Observe stage-object geometry only when the game queries it. Do not call
 * the guest helpers from the overlay: some stage implementations update state. */
void sub_000E8E60_gen(void);
void sub_000E8F60_gen(void);
static float s_prop_aim[2];      /* FindStagePropTarget's point (x, z) while it runs */
static int s_prop_aiming;
void sub_000DCCA0_gen(void);
void sub_000DCCA0(void)          /* (angle *, distance *, x, z, ...): 2026-12-24, turned props */
{
    s_prop_aim[0] = MEMF(esp + 0xCu);
    s_prop_aim[1] = MEMF(esp + 0x10u);
    s_prop_aiming = 1;
    CALL_GEN(000DCCA0, 000DCD30);
    s_prop_aiming = 0;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_000E8E60(void)
{
    unsigned index = ecx, output = eax;
    if (d2s_prop_collider(index, output)) {   /* rollback.480: an imported stage's props (d2s.c); the default axis as the original */
        MEM32(output + 0x28) = 0; MEM32(output + 0x2C) = MEM32(output + 0x14); MEM32(output + 0x30) = 0;
        if (s_prop_aiming && eax) {   /* the oval's radius along the line to the point, as a circle's */
            uint32_t yaw = d2s_prop_yaw(index);
            if (yaw) {
                float a = atan2f(MEMF(output) - s_prop_aim[0], MEMF(output + 8u) - s_prop_aim[1]) - (float)yaw * 9.58738e-05f;
                float x = sinf(a) * MEMF(output + 0x10u), z = cosf(a) * MEMF(output + 0x18u);
                MEMF(output + 0x10u) = MEMF(output + 0x18u) = sqrtf(x * x + z * z);
            }
        }
        esp += 4;
    } else CALL_GEN(000E8E60, 000E8DF0);
    combat_debug_hazard_object(index, output, eax != 0);
}
/* rollback.480: DOA3's stage props for the imported stages (d2s.c, each
 * stage's D2SProps): the count (0xE8DC0), the inactive test (0xE8F60, EAX
 * the prop) and the impact (0xE8FD0, EAX the prop, ECX the fighter); a hit
 * prop's wall type (0xDCED0, 0xDDDF0: 0x18 for the prop stages, 0xB for the
 * others) as Forest's trees. Once probed (recomp_probes.c): the scheduling
 * point kept. */
void sub_000E8DC0_gen(void);
void sub_000E8FD0_gen(void);
void sub_000DCED0_gen(void);
void sub_000DDDF0_gen(void);
void sub_000E8DC0(void)
{
    int n = d2s_prop_count();
    if (n >= 0) { eax = (uint32_t)n; esp += 4; return; }
    CALL_GEN(000E8DC0, 000E8D50);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_000E8FD0(void)
{
    if (d2s_prop_impact(eax, ecx)) { eax = 0; esp += 4; return; }
    CALL_GEN(000E8FD0, 000E8F60);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* 2026-12-24: a turned prop (D2SProps.yaw; DOA2U's collider has a Y turn,
 * DOA3's an oval along the axes): the fighter's step (ESI from, EDI to)
 * turned into the prop's frame round its centre for the oval's test, the
 * angle found turned back. */
void sub_000DCED0(void)
{
    uint32_t yaw = d2s_prop_yaw(ebx);
    if (yaw) {
        uint32_t from = esi, to = edi, ang = MEM32(esp + 4u), out = esp - 0x100u, keep[4], prop = ebx, r;
        float s = sinf((float)yaw * 9.58738e-05f), c = cosf((float)yaw * 9.58738e-05f), cx, cz;
        int k;
        esp -= 0x140u;
        ecx = prop; eax = out;
        PUSH32(esp, 0); sub_000E8E60();
        esp += 0x140u;
        cx = MEMF(out); cz = MEMF(out + 8u);
        keep[0] = MEM32(from); keep[1] = MEM32(from + 8u); keep[2] = MEM32(to); keep[3] = MEM32(to + 8u);
        for (k = 0; k < 2; k++) {
            uint32_t p = k ? to : from;
            float x = MEMF(p) - cx, z = MEMF(p + 8u) - cz;
            MEMF(p) = x * c - z * s + cx;
            MEMF(p + 8u) = x * s + z * c + cz;
        }
        esi = from; edi = to; ebx = prop;
        CALL_GEN(000DCED0, 000DCF60);
        r = eax;
        MEM32(from) = keep[0]; MEM32(from + 8u) = keep[1]; MEM32(to) = keep[2]; MEM32(to + 8u) = keep[3];
        if (r) MEM32(ang) += yaw;
        eax = r;
    } else CALL_GEN(000DCED0, 000DCF60);
    if (eax == 0xBu && d2s_props_on()) eax = 0x18u;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_000DDDF0(void)
{
    CALL_GEN(000DDDF0, 000DDE80);
    if (eax == 0xBu && d2s_props_on()) eax = 0x18u;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.480: a fighter's shadow volume put onto its plane (0x51790, the
 * default projection of 0x513A0: x / z along the light to the plane
 * 0x587E8C = ground + 0.2, y 0x587E64 = plane - 0.01; EDI the fighter's
 * skeleton, +0xB0 / +0xB8 bone 2's x / z). Over an imported stage's
 * deformable snow, the plane is the snow's (d2s_deform_surface), not the
 * ground the fighters stand on 0.14-0.2 below it. */
void sub_00051790_gen(void);
void sub_00051790(void)
{
    float y;
    if (d2s_deform_surface(MEMF(edi + 0xB0u), MEMF(edi + 0xB8u), &y)) {
        uint32_t p = MEM32(DOA3_VA(0x587E8Cu)), q = MEM32(DOA3_VA(0x587E64u));
        MEMF(DOA3_VA(0x587E8Cu)) = y + 0.2f;
        MEMF(DOA3_VA(0x587E64u)) = y + 0.2f - 0.01f;
        CALL_GEN(00051790, 00051770);
        MEM32(DOA3_VA(0x587E8Cu)) = p; MEM32(DOA3_VA(0x587E64u)) = q;
    } else CALL_GEN(00051790, 00051770);
}
/* Koku An's fall from the walkway (kokuan.c nk_fall_*): the walkway's
 * paper panels are DOA3 wall type 0x18, which DOA3 turns into the
 * over-the-wall fall (splat state 4, ClassifyWallSplatOnWallHit 0xA8EC0)
 * only where 0xABAE0 / 0xABB80 approve the stage (AL / CL the stage id):
 * Koku An's area 0 is approved here. StartWallSplatReactions (0xA7990)
 * handles state 4 only for DOA3's own tiers: while a Koku An fighter is in
 * it, the call runs as Lorelei's (stage bank 0x34, StageMode 0), whose
 * branch starts the fall (0x9B26BC, DOA2U's FallingState FALLING), turns
 * the fighter within 30 degrees of the wall and plays row 1 of the splat
 * moves (0x2D3C50, Lorelei's flip over the rail). DOA2U's Koku An plays
 * row 2 there (StartWallSplatReactions 0x107550: the knock goes on, the
 * fighter carried through the paper by it), so row 1 holds row 2's moves
 * (0x2D3C58) during the call. DOA2U's Koku An case first gives a fighter
 * thrown toward a wall at its side (0x9B2568 with 0x9B2890 set) row 5 and
 * no fall; DOA3 kept that case under DOA2U's stage id (0x13, StageMode 0),
 * so such a call runs as stage 0x13. The ground switch is the host's
 * (nk_fall_frame). */
void sub_000ABAE0_gen(void);
void sub_000ABAE0(void)
{
    if (LO8(eax) == 0x57u && nk_fall_allowed()) { SET_LO8(eax, 1); esp += 4; return; }
    /* rollback.486: the other imported stages by DOA2U's own group (0x101B80) */
    if (d2s_fall_over_stage(LO8(eax))) { SET_LO8(eax, 1); esp += 4; return; }
    /* rollback.492: and DOA2U's danger-wall group (0x101B10): DOA2U gives
     * state 4 for a triggered splat on a fall-over wall (0x103E30) and keeps
     * it on that group (0x107B60); DOA3 gives it on 0xC / 0xD / 0x18 walls of
     * the stages approved here (its own Danger Zone 0x3D). Off 0xA7990's fall
     * cases (Lorelei, DOATEC inside, Azuchi castle, 0x13) state 4 is DOA3's
     * danger-wall hit: the splat and 0x2D3B60's extra damage, no fall. The
     * stages' wall events (Cyclotron's, Danger Zone's explosions) poll it. */
    if (d2s_danger_stage_id(LO8(eax))) { SET_LO8(eax, 1); esp += 4; return; }
    CALL_GEN(000ABAE0, 000ABC20);
}
/* 2026-12-12, the imported stages' camera walls. QueryNearestWallForBoundary
 * (0xDC7D0, EAX the query, +0xC its type) is DOA2U's QueryNearestWall
 * (0x145750). Its type 2 is the camera's in both games (DOA3: only the
 * camera code 0x22520-0x35500 asks for it; DOA2U: ConstrainCameraToStage
 * 0x39390, the camera scripts and the win-pose orbit), and both skip a set
 * of wall types there: DOA2U's IsWallSkippedByQuery2 (0x33BC0) <= 0xE,
 * 0x10, 0x12, 0x14, 0x16, 0x17, 0x1A, 0x1C, 0x1F, 0x21, 0x22; DOA3's <= 7,
 * 8, 0xA, 0xC, 0xE, 0x10, 0x14, 0x16. The DOA3 type the converter picks
 * for the fighters can flip that (Koku An's walkway panels: DOA2U 0x14, no
 * camera wall, became 0x18, a camera wall). So on an imported stage, for
 * a type 2 query, a wall whose DOA2U type (kept in +7 by the converter)
 * the DOA2U camera treats otherwise takes a DOA3 type with DOA2U's
 * answer for the call (9 seen, 8 skipped), and gets its own back after.
 * The camera reads only "type < 8" (no wall) from the result. */
static int cam2u_sees(uint8_t t)
{
    return t > 0xE && t != 0x10 && t != 0x12 && t != 0x14 && t != 0x16 && t != 0x17 &&
           t != 0x1A && t != 0x1C && t != 0x1F && t != 0x21 && t != 0x22;
}
static int cam3_sees(uint8_t t)
{
    return t > 7 && t != 8 && t != 0xA && t != 0xC && t != 0xE && t != 0x10 && t != 0x14 && t != 0x16;
}
void sub_000DC7D0_gen(void);
void sub_000DC7D0(void)
{
    enum { MAX_SWAP = 4096 };
    static uint32_t s_at[MAX_SWAP];
    static uint8_t s_was[MAX_SWAP];
    uint32_t defs, n, i, k = 0;
    if (MEM32(eax + 0xCu) != 2u || d2s_current() < 0) { CALL_GEN(000DC7D0, 000DC860); return; }
    defs = MEM32(DOA3_VA(0x9B8104u)); n = MEM32(DOA3_VA(0x9B810Cu));
    if (!defs || (int32_t)n <= 0) { CALL_GEN(000DC7D0, 000DC860); return; }
    for (i = 0; i < n && k < MAX_SWAP; i++) {
        uint32_t w = defs + i * 8u;
        uint8_t t3 = MEM8(w + 6u);
        int want = cam2u_sees(MEM8(w + 7u));
        if (t3 == 0xFEu || want == cam3_sees(t3)) continue;
        s_at[k] = w; s_was[k] = t3; k++;
        MEM8(w + 6u) = want ? 9u : 8u;
    }
    CALL_GEN(000DC7D0, 000DC860);
    while (k--) MEM8(s_at[k] + 6u) = s_was[k];
}
/* rollback.486, the imported stages' shared hooks (d2s.c):
 * 0xD83B0, the Stage Select variant arrows (the arg the Stage Select state
 * 0x9B79C0, its cursor at +0x1EA): the variant of position p is state + p,
 * 16 bytes before the players' blocks at +0x10; past them (imported rows,
 * which have no variants) nothing changes (EAX 0). The readers of the
 * array take variant 0 there (gen hand edits at 0xD267B, 0xD2862, 0xD28D2,
 * 0xD586D, 0xD79C5). */
void sub_000D83B0_gen(void);
void sub_000D83B0(void)
{
    /* rollback.487: an imported row's variants are the host's (d2s.c: Miyama's
     * seasons), whatever its list position; DOA3's rows as before */
    int pos = (int8_t)MEM8(MEM32(esp + 4) + 0x1EA), s = d2s_select_stage_at(pos);
    if (s != -2) {
        int moved = d2s_select_variant_arrows(s, MEM8(eax * 8u + DOA3_VA(0x9B7C10u)));
        if (moved) { MEM8(DOA3_VA(0x9B78F0u)) = 1; MEM32(DOA3_VA(0x9B78D8u)) = 0; }
        eax = (uint32_t)moved; esp += 4; return;
    }
    d2s_select_row_seen(pos);
    if (pos >= 0x10) { eax = 0; esp += 4; return; }
    CALL_GEN(000D83B0, 000D8470);
}
/* rollback.491: 0xD3590, Stage Select's preview switch, runs once the
 * requested id (0x9B78A6) is loaded in a slot and switches to it only when
 * the id differs from g_bSelectedStage (0x5A2608): a new look of the same
 * id (Miyama's seasons) was loaded and never shown. After a variant move
 * the shown id is forgotten once, so the switch happens. */
void sub_000D3590_gen(void);
void sub_000D3590(void)
{
    if (d2s_select_variant_take_pending(MEM8(DOA3_VA(0x9B78A6u)))) MEM8(DOA3_VA(0x5A2608u)) = 0xFFu;
    CALL_GEN(000D3590, 000D3650);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.495: 0x51150 (cdecl, the light vector 0x587E7C), the shadow
 * pass's opacity (0x587E68, returned in EAX; the pass draws below 0xFD) and
 * light: for imported ids DOA3's switch has no case and eases to 200, near
 * solid; d2s_shadow puts DOA2U's stage row in (0x6E29E8). */
void sub_00051150_gen(void);
void sub_00051150(void)
{
    int a;
    CALL_GEN(00051150, 00051130);
    if ((a = d2s_shadow()) >= 0) eax = (uint32_t)a;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.495: 0xE8290, DOA3's StageWorkReset (the stage task 0xE8030 on
 * a stage / slot change or 0x599878). Outside a fight it runs only its
 * per-stage init switch, which has no case for the imported stages: they
 * restart here as DOA2U's scroll restarts each stage it shows
 * (d2s_stage_work_reset). */
void sub_000E8290_gen(void);
void sub_000E8290(void)
{
    CALL_GEN(000E8290, 000E8220);
    d2s_stage_work_reset();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.487: 0xCD760 / 0xCD790 (AL the list position): can the variant
 * move left / right; an imported row's from its host variants (they were
 * DOA3's rows +1 / +3 against +2: never for an imported row) */
void sub_000CD760_gen(void);
void sub_000CD760(void)
{
    int s = d2s_select_stage_at(LO8(eax));
    if (s != -2) { eax = s >= 0 && d2s_variant_can_step(s, -1); esp += 4; }
    else CALL_GEN(000CD760, 000CD800);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_000CD790_gen(void);
void sub_000CD790(void)
{
    int s = d2s_select_stage_at(LO8(eax));
    if (s != -2) { eax = s >= 0 && d2s_variant_can_step(s, 1); esp += 4; }
    else CALL_GEN(000CD790, 000CD830);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* 0x104090 is Lorelei's replay writer (its windows' bits into the record,
 * called only from Lorelei's update 0xFEA30), not every stage's: the
 * imported stages' save is in d2s_draw_current (2026-12-22; this hook never
 * ran for them). Kept as a pass-through. */
void sub_00104090_gen(void);
void sub_00104090(void)
{
    sub_00104090_gen();
}
/* ReplayPlayFrame 0x99D00: the played frame's stage state back */
void sub_00099D00_gen(void);
void sub_00099D00(void)
{
    CALL_GEN(00099D00, 00099E50);
    d2s_replay_load();
}
/* Ground::SampleHeight 0xDBE20 (cdecl x, z; ST0): the stage's own when it
 * has one (GuestStage.height; it must not call d2s_ground_height) */
void sub_000DBE20_gen(void);
void sub_000DBE20(void)
{
    float y;
    if (d2s_height(MEMF(esp + 4), MEMF(esp + 8), &y)) {
        g_fp_stack[--g_fp_top & 7] = (double)y;
        esp += 4;
        return;
    }
    CALL_GEN(000DBE20, 000DBEB0);
}
/* 0xABB40 (AL the stage id), from FUN_000AAF10: a wall throw into a 0xC /
 * 0xD / 0x18 wall (the wall-throw table 0x21E3F8, FUN_000AD790) gets the
 * splat trigger 0x9B2898, and then the fall (0xA6D90 sets 0x9B26F0,
 * 0xA8EC0 state 4), only on the stages it approves. DOA2U's 0x106050 asks
 * IsStageFallOverWallAllowed (0x101B80), which approves Koku An's
 * SubStageID 0: so is stage 0x57's area 0 here. 0x106050 also asks
 * CheckSecondaryFallOverStage (0x101C00), whose group is this function's own
 * (DOA3's 0x37 / 0x40 / 0x43 / 0x4C): an imported stage in it (Yozakura,
 * Koku An's courtyard: d2s_secondary) is approved as well. 2026-12-24: so are
 * the other stages 0x101B80 approves (Aerial Gardens' railings, ...): a wall
 * throw into a fall-over wall goes over it. */
void sub_000ABB40_gen(void);
void sub_000ABB40(void)
{
    if ((LO8(eax) == 0x57u && nk_fall_allowed()) || d2s_secondary() || d2s_fall_over_stage(LO8(eax))) { SET_LO8(eax, 1); esp += 4; return; }
    CALL_GEN(000ABB40, 000ABC80);
}
void sub_000A7990_gen(void);
/* 2026-12-20, the heavy landing after a fall through a wall. Lorelei's
 * branch of 0xA7990 sets 0x9B2730 (DOA2U 0xDF3C60: the fall's move is
 * chosen) after its splat move, so BeginAirborneStageFall 0xA92C0 later
 * keeps that move and gives no stage-fall reaction (0x2D3CB0: 0x423E..0x4241,
 * end states 0x55..0x58, which land into the heavy slam 0x4242..0x4245).
 * DOA2U's StartWallSplatReactions 0x107550 sets the flag only on rows 1
 * (Opera, Demon's Church's upper) and 8 (Burai Zenin there); row 2's knock
 * (0x18C / 0x18D / 0x176 / 0x177 = DOA3 0x41AC / 0x41AD / 0x4196 / 0x4197,
 * end states 0x0E / 0x14 / 0x5B / 0x5C, an ordinary landing) leaves it
 * clear, so the fighter still gets 0x107F20's fall reaction (0x20D..0x210)
 * once over the danger floor. Measured on Koku An (DOA3_NK_HIT): a throw
 * through panel 0 kept 0x41AD and landed in 0x4215 (AnimDef 0x203C, 17
 * frames); one through the open space got 0x423E and landed in 0x4242
 * (0x226D, 47 frames). So on row 2 the flags this call set are cleared. */
static void a7990_row(int row)
{
    uint8_t was[2];
    uint32_t f;
    was[0] = MEM8(DOA3_VA(0x9B2730u)); was[1] = MEM8(DOA3_VA(0x9B2731u));
    CALL_GEN(000A7990, 000A7AD0);
    if (row != 2) return;
    for (f = 0; f < 2; f++)
        if (!was[f] && MEM8(DOA3_VA(0x9B2730u) + f) == 1u) MEM8(DOA3_VA(0x9B2730u) + f) = 0;
}
static void a7990_body(void);
/* 2026-12-20, DOA2U's vault over a 0x22 wall (splat row 9, d2s_vault.c):
 * marked FALLING before the call, so DOA3's turn to the wall and wall-point
 * snap are skipped as in DOA2U's 0x107550; its move after (over the row 0 /
 * 7 / close splat DOA3 chose, with DOA3's own 0x36 and orientation) */
void sub_000A7990(void)
{
    int v0 = d2s_vault_check(0), v1 = d2s_vault_check(1), stair = d2s_tumble_ready() && d2s_stair_now();
    uint8_t w0 = MEM8(DOA3_VA(0x59CF98u)), w1 = MEM8(DOA3_VA(0x59D000u));
    if (stair) {   /* 2026-12-24, DOA2U 0x107550: no splat (states 1 / 4) in a stair area (d2s_tumble.c) */
        if (w0 == 1u || w0 == 4u) MEM8(DOA3_VA(0x59CF98u)) = 0;
        if (w1 == 1u || w1 == 4u) MEM8(DOA3_VA(0x59D000u)) = 0;
    }
    a7990_body();
    if (v0) d2s_vault_start(0);
    if (v1) d2s_vault_start(1);
    if (stair) { MEM8(DOA3_VA(0x59CF98u)) = w0; MEM8(DOA3_VA(0x59D000u)) = w1; }
}
static void a7990_body(void)
{
    uint32_t bank = DOA3_VA(0x59D084u) + MEM8(DOA3_VA(0xC59865u)), id = MEM8(bank), mode = MEM8(DOA3_VA(0x591F50u));
    uint32_t row1[2], f;
    int row;
    if (!nk_fall_reactions()) {
        /* rollback.495: the other imported stages DOA2U's 0x101B80 approves
         * (Aerial Gardens' ring railing, ...): the same Lorelei branch with
         * DOA2U's row for the stage in row 1's place (d2s.c) */
        row = d2s_fall_reaction_row();
        if (!row) { CALL_GEN(000A7990, 000A7AD0); return; }
        MEM8(bank) = 0x34u; MEM8(DOA3_VA(0x591F50u)) = 0;
        row1[0] = MEM32(DOA3_VA(0x2D3C50u)); row1[1] = MEM32(DOA3_VA(0x2D3C54u));
        if (row != 1) { MEM32(DOA3_VA(0x2D3C50u)) = MEM32(DOA3_VA(0x2D3C48u) + (uint32_t)row * 8u); MEM32(DOA3_VA(0x2D3C54u)) = MEM32(DOA3_VA(0x2D3C4Cu) + (uint32_t)row * 8u); }
        a7990_row(row);
        MEM32(DOA3_VA(0x2D3C50u)) = row1[0]; MEM32(DOA3_VA(0x2D3C54u)) = row1[1];
        MEM8(bank) = (uint8_t)id; MEM8(DOA3_VA(0x591F50u)) = (uint8_t)mode;
        return;
    }
    for (f = 0; f < 2; f++)
        if (MEM8(DOA3_VA(0x59CF98u) + f * 0x68u) == 4u && MEM8(DOA3_VA(0x9B2568u) + f) == 1u && MEM8(DOA3_VA(0x9B2890u) + f) != 0u) {
            MEM8(bank) = 0x13u; MEM8(DOA3_VA(0x591F50u)) = 0;
            CALL_GEN(000A7990, 000A7AD0);
            MEM8(bank) = (uint8_t)id; MEM8(DOA3_VA(0x591F50u)) = (uint8_t)mode;
            return;
        }
    MEM8(bank) = 0x34u; MEM8(DOA3_VA(0x591F50u)) = 0;
    row1[0] = MEM32(DOA3_VA(0x2D3C50u)); row1[1] = MEM32(DOA3_VA(0x2D3C54u));
    MEM32(DOA3_VA(0x2D3C50u)) = MEM32(DOA3_VA(0x2D3C58u)); MEM32(DOA3_VA(0x2D3C54u)) = MEM32(DOA3_VA(0x2D3C5Cu));
    a7990_row(2);
    MEM32(DOA3_VA(0x2D3C50u)) = row1[0]; MEM32(DOA3_VA(0x2D3C54u)) = row1[1];
    MEM8(bank) = (uint8_t)id; MEM8(DOA3_VA(0x591F50u)) = (uint8_t)mode;
}
/* The other fighter's jump down. FUN_000A6F80 (DOA2U 0x1027B0, both called
 * each frame once the tier is switched) starts move 0x39 and first puts the
 * jumper at the point 0x9B26C4 (DOA2U 0xDF3BF8) when 0x9B2832 (0xDF3DBA) is
 * set; DOA3 knows that point only for its own stages. DOA2U's Koku An takes
 * it from its jump anchors (0x1E92C0: the one of the side's table nearest
 * the fall's start): kokuan.c nk_jump_anchor. Then FUN_000A2AF0 (DOA2U's
 * InitStageTransitionJump 0xF39E0, the same code) aims the jump at the
 * faller's landing 0x5CE8CC (AirTargetPositions 0x8A98DC), which DOA3's
 * transition phase 2 predicts (0xA1F00, DOA2U 0xF63F0) after the switch
 * (0xA8510 below). Its wall rule for Koku An (QueryNearestWall,
 * the jump turned off the wall within 60 degrees) tests DOA2U's stage id
 * 0x13 in DOA3 too, so the bank holds 0x13 for the call. */
void sub_000A6F80_gen(void);
void sub_000A6F80(void)
{
    uint32_t j = eax, wait = (uint32_t)d2s_tumble_jump(j);
    eax = j;
    if (wait) { esp += 4; return; }   /* 2026-12-24: on a stair, not before the tumbler is near the foot */
    /* 2026-12-25: jump anchors (DOA2U 0x14B010 / 0x1027B0) now run inside
     * sub_000A6F80_gen at loc_000A7180 once j passes all jump-readiness checks */
    CALL_GEN(000A6F80, 000A70C0);
}
/* rollback.487: PredictStageFallLanding (0xA1F00, EAX the faller): then the
 * imported stage's landing point (DOA2U FUN_0014AF60; d2s_tiers.c). DOA2U
 * asks for it before the common prediction, which also moves a fighter off
 * a wall near its landing: d2s_landing_pre keeps the state to start from */
void sub_000A1F00_gen(void);
void sub_000A1F00(void)
{
    uint32_t f = eax;
    d2s_landing_pre();
    CALL_GEN(000A1F00, 000A2050);
    { uint32_t r[3] = { eax, ecx, edx }; d2s_landing(f); if (f < 2) d2s_tumble_landing_point(f); eax = r[0]; ecx = r[1]; edx = r[2]; }
}
void sub_000A2AF0_gen(void);
void sub_000A2AF0(void)
{
    uint32_t f = MEM32(esp + 4u) & 1u, bank = DOA3_VA(0x59D084u) + MEM8(DOA3_VA(0xC59865u)), id = MEM8(bank);
    if (!nk_transition_active()) { CALL_GEN(000A2AF0, 000A2C40); return; }
    float vy_k = d2s_jump_vy_scale(), saved_vy = 0.0f;
    if (vy_k != 0.0f) { saved_vy = MEMF(DOA3_VA(0x250EECu)); MEMF(DOA3_VA(0x250EECu)) = vy_k; }
    if (!nk_transition_active()) {
        CALL_GEN(000A2AF0, 000A2C40);
        if (vy_k != 0.0f) MEMF(DOA3_VA(0x250EECu)) = saved_vy;
        return;
    }
    if (d2s_test() && MEM8(DOA3_VA(0x59CF58u) + f * 0x68u + 0x33u) == 1u && MEM16(DOA3_VA(0x59CF58u) + f * 0x68u + 0x2Eu) == 0x39u) {
        static uint32_t s_logged_for;   /* once a jump */
        uint32_t t = DOA3_VA(0x5CE8CCu) + (f ^ 1u) * 0x10u, key = MEM32(t) ^ MEM32(t + 8u);
        if (key != s_logged_for) {
            s_logged_for = key;
            fprintf(stderr, "[KOKUAN] jump: fighter %u aims at fighter %u's landing %.2f %.2f %.2f (0x5CE8CC)\n",
                    f, f ^ 1u, MEMF(t), MEMF(t + 4u), MEMF(t + 8u));
            fflush(stderr);
        }
    }
    MEM8(bank) = 0x13u;
    CALL_GEN(000A2AF0, 000A2C40);
    MEM8(bank) = (uint8_t)id;
    if (vy_k != 0.0f) MEMF(DOA3_VA(0x250EECu)) = saved_vy;
}
/* ApplyStageTierSwitch (0xA8510, from ProcessStageTransition 0xA72A0 once the
 * faller found by DetectStageFall 0xA77B0 is down to its ground: DOA2U's
 * FUN_00102DC0 from 0x108200): on Koku An's walkway the switch to the
 * courtyard (kokuan.c nk_tier_switch); DOA3's own has no row for the stage. */
void sub_000A8510_gen(void);
void sub_000A8510(void)
{
    int stair = d2s_stair_now();
    uint32_t f = eax;
    if (nk_tier_switch()) { esp += 4; return; }
    d2s_landing_rebase(0);
    CALL_GEN(000A8510, 000A8650);
    d2s_landing_rebase(1);
    if (d2s_stair_throw()) {   /* 2026-12-24, DOA2U 0x108200: a stage-fall throw does not stop on a stair */
        eax = f;
        d2s_landing_rebase(0);
        PUSH32(esp, 0); CALL_GEN(000A8510, 000A8650);
        d2s_landing_rebase(1);
    }
    if (stair) { uint32_t r[3] = { eax, ecx, edx }; d2s_tumble_switched(); eax = r[0]; ecx = r[1]; edx = r[2]; }   /* 2026-12-24: out of a stair area (d2s_tumble.c) */
}
/* DetectStageFall (0xA77B0, one argument): DOA2U's 0x107FD0 ends with a case
 * DOA3 dropped, a passage the faller goes through without landing (Dragon
 * Hill's shaft): d2s_tiers.c d2s_pass_through. */
void sub_000A77B0_gen(void);
void sub_000A77B0(void)
{
    CALL_GEN(000A77B0, 000A78F0);
    if (d2s_pass_through()) {
        uint32_t r[3] = { eax, ecx, edx }, f = MEM8(DOA3_VA(0x59301Cu)) & 1u, o = f ^ 1u;
        eax = f;
        PUSH32(esp, 0); sub_000A8510();
        MEMF(DOA3_VA(0x5CE7D8u) + f * 4u) = 0.0f; MEMF(DOA3_VA(0x5CE764u) + f * 4u) = 0.0f;   /* the air velocity x, z */
        MEM8(DOA3_VA(0xC59862u)) = 1;
        if (MEM8(DOA3_VA(0x59CF58u) + o * 0x68u + 0x50u) == 1u) { MEMF(DOA3_VA(0x5CE7D8u) + o * 4u) = 0.0f; MEMF(DOA3_VA(0x5CE764u) + o * 4u) = 0.0f; }
        eax = r[0]; ecx = r[1]; edx = r[2];
    }
}
/* The stage transition camera (state 6, EAX the camera), entered at the tier
 * switch: on every imported stage DOA2U's scripted fall shots (its state 0x1B,
 * ProcessScriptedStageCamera 0x32A90) instead of DOA3's (d2s_tiers.c); a
 * stage-fall throw keeps DOA3's. */
void sub_00021DD0_gen(void);
void sub_00021DD0(void)
{
    if (d2s_fall_camera(eax) /* rollback.487 */) { esp += 4; return; }
    CALL_GEN(00021DD0, 00021D00);
}
void sub_000E8F60(void)
{
    unsigned index = eax;
    uint32_t r;
    if (d2s_prop_disabled(index, &r)) { eax = r; esp += 4; }
    else CALL_GEN(000E8F60, 000E8EF0);
    combat_debug_hazard_disabled(index, eax != 0);
}

/* FREE_CAMERA_HOOK_BEGIN
 * 3.1 camera slots: base 4DAE90, stride C80; eye A8, target B8,
 * view 150, projection 190, combined 1D0. Reuse the game's builder so
 * its handedness, projection, angle-based culling and reflection globals agree.
 * Restore the source camera after activation: scripts keep their normal camera
 * trajectory and disabling free camera resumes it without feeding back our pose.
 */
void sub_00027720_gen(void);
void sub_00029E30_gen(void);
static void vp169_build(uint32_t camera);
/* rollback.199: the hidden 16:9 camera (netplay at 4:3).
 * At 4:3 the camera task (CameraRoutine, 0x235B0) runs with the
 * widescreen bit (0xA48CDC bit 0) off, which picks other distance
 * constants (0x2D520, 0x2E4F0, 0x375F0...): the camera sits farther back
 * (rb139: slot 0's eye 10.12 from the target against 7.58). The raw tag's
 * exit test reads the camera through sub_000A3E70 (rb138: the 16:9 twin
 * of the view-projection), so a 4:3 game still parted from 16:9 there.
 * Now, in netplay at 4:3, each camera task frame first runs once more on
 * a hidden copy of the camera state with the widescreen bit on: that copy
 * evolves as a 16:9 game's camera does, and sub_00029E30 builds the twin
 * from it. Drawing keeps the native 4:3 camera.
 * The camera state is the camera block 0x4DAE70..0x4E0340 (slots, the
 * ids list, the task's flags), the presentation values 0x375F0 writes
 * (0x5A8D8C..0x5A8DA8), 0xC5924C, 0xC59414 and the camera task's random
 * state (0xCC0018). Writes from outside the task (round starts, scripted
 * shots) reach the copy too: the bytes that changed since the end of the
 * last camera frame are copied into it before it runs.
 * The copy and the last frame's state live below the main stack
 * (0xCC1000, 0xCC6800), so a rollback restores them with the rest. */
#define HCAM_MARK  0x00CC0FF0u
#define HCAM_S     0x00CC1000u
#define HCAM_P     0x00CC6800u
static const uint32_t s_hcam_rng[][2] = {
    { 0x4DAE70u, 0x4E0340u }, { 0x5A8D8Cu, 0x5A8DA8u }, { 0xC5924Cu, 0xC59250u },
    { 0xC59414u, 0xC59418u }, { 0xCC0018u, 0xCC001Cu },
};
#define HCAM_N (sizeof s_hcam_rng / sizeof s_hcam_rng[0])
static unsigned hcam_size(void)
{
    unsigned i, n = 0;
    for (i = 0; i < HCAM_N; i++) n += s_hcam_rng[i][1] - s_hcam_rng[i][0];
    return n;
}
static void hcam_pack(unsigned char *dst)
{
    unsigned i;
    for (i = 0; i < HCAM_N; i++) {
        unsigned n = s_hcam_rng[i][1] - s_hcam_rng[i][0];
        memcpy(dst, (const void *)XBOX_PTR(s_hcam_rng[i][0]), n);
        dst += n;
    }
}
static void hcam_unpack(const unsigned char *src)
{
    unsigned i;
    for (i = 0; i < HCAM_N; i++) {
        unsigned n = s_hcam_rng[i][1] - s_hcam_rng[i][0];
        memcpy((void *)XBOX_PTR(s_hcam_rng[i][0]), src, n);
        src += n;
    }
}
static int s_hcam_in;
/* rollback.202: the widescreen bit forced on for the game's own camera
 * pass (its real value kept here meanwhile), and the drawing camera
 * swapped in from the camera task's end to the frame's end */
static int s_force_wide, s_draw_swapped, s_draw_ready;
static int s_view_flag_set;   /* rollback.379: doa3_stage_view_flag */
static uint8_t s_mode_real;
static int hcam_on(void)
{
    extern int netboot_active(void);
    return netboot_active() && !((s_force_wide ? s_mode_real : MEM8(0xA48CDCu)) & 1u);
}
void sub_000237E0_gen(void);
void sub_00023F80(void); void sub_00023BA0(void); void sub_00023C90(void); void sub_00028AF0(void);
void sub_00026DD0(void); void sub_00026E50(void); void sub_000244C0(void); void sub_00026510(void);
void sub_00027100(void); void sub_0002CC10(void); void sub_000268D0(void); void sub_000271E0(void);
void sub_000273F0(void); void sub_00027720(void); void sub_00027B00(void); void sub_00027CC0(void);
/* one frame of CameraRoutine's loop (0x235C0..0x2376F), as the gen code
 * runs it, without the yield */
static void hcam_iteration(void)
{
    uint32_t id_ptr;
    edi = 0x4DAE90u;
    PUSH32(esp, 0); sub_000237E0_gen();
    {
        uint8_t a = MEM8(0x596AA5u), c = MEM8(0x4E0290u);
        if (!a && !c) MEM8(0x4E023Fu) = c;
        else {
            uint8_t m = MEM8(0x596A33u);
            if ((m == 0x11 || m == 0x12 || m == 0xE || m == 0xF) && MEM8(0x596A37u) == 3 &&
                !MEM8(0x5A27A0u) && !c)
                MEM8(0x4E023Fu) = c;
            else { MEM8(0x4E023Fu) = 1; MEM8(0x4E0290u) = 0; }
        }
    }
    {   /* the angle and distance between the fighters (0x23626..0x23679) */
        double dx = (double)MEMF(0x59CFC4u) - (double)MEMF(0x59CF5Cu);
        double dz = (double)MEMF(0x59CFCCu) - (double)MEMF(0x59CF64u);
        double ang = atan2(-dz, dx) * (double)MEMF(0x250F18u);
        int64_t t = (int64_t)ang;
        MEM32(0x5A2604u) = (uint32_t)t;
        MEM16(0x5A2606u) = 0;
        MEMF(0x598C74u) = (float)sqrt(dz * dz + dx * dx);
    }
    PUSH32(esp, 0x4DAE90u);
    PUSH32(esp, 0); sub_00023F80();
    esp += 4;
    for (id_ptr = 0x4E0228u; id_ptr < 0x4E023Cu; id_ptr += 4) {
        uint32_t cam = 0x4DAE90u + (uint32_t)((int32_t)MEM32(id_ptr) * 0xC80);
        ebx = id_ptr; esi = cam;   /* as in the loop, for callees that read them */
        if (!MEM8(cam + 0xABC)) continue;
        PUSH32(esp, cam); PUSH32(esp, 0); sub_00023BA0();
        PUSH32(esp, cam); PUSH32(esp, 0); sub_00023C90();
        esp += 8;
        if (MEM8(cam + 0xACA)) {
            PUSH32(esp, 0); sub_00028AF0();
            eax = cam; PUSH32(esp, 0); sub_00026DD0();
            if (!MEM8(0x4E023Fu)) { eax = cam; PUSH32(esp, 0); sub_00026E50(); }
        } else {
            PUSH32(esp, cam); PUSH32(esp, 0); sub_000244C0();
            esp += 4;
            PUSH32(esp, 0); sub_00026510();
            if (MEM8(0x4E023Fu) && MEM8(cam + 0xABF) != 0x11) {
                ecx = cam; PUSH32(esp, 0); sub_00027100();
                eax = cam; PUSH32(esp, 0); sub_00026DD0();
            } else {
                eax = cam; PUSH32(esp, 0); sub_0002CC10();
                PUSH32(esp, cam); PUSH32(esp, 0); sub_000268D0();
                esp += 4;
                ecx = cam; PUSH32(esp, 0); sub_00027100();
                eax = cam; PUSH32(esp, 0); sub_00026DD0();
                eax = cam; PUSH32(esp, 0); sub_00026E50();
            }
            edi = cam; PUSH32(esp, 0); sub_000271E0();
            PUSH32(esp, cam); PUSH32(esp, 0); sub_000273F0();
            esp += 4;
        }
        eax = cam; PUSH32(esp, 0); sub_00027720();
        ecx = cam; PUSH32(esp, 0); sub_00027B00();
    }
    PUSH32(esp, 0x4DAE90u); PUSH32(esp, 0); sub_00027CC0();
    esp += 4;
}
static unsigned char s_hcam_r0[0x5600];
static void act_copy(unsigned char *buf, int save);
/* rollback.208: the hidden pass leaves nothing behind outside the camera
 * state: the activation its sub_00027CC0 ends with (eye, view,
 * view-projection, the mirror flag 0x5A2817, the device transforms...) is
 * put back after it, so the game's 16:9 camera pass that follows sees its
 * own last frame's. (rb208-rb213 runs: with it, the 4:3 game's camera
 * equals 16:9's whenever no drawing step uses the 4:3 camera.) */
static void hcam_run(void)
{
    uint32_t regs[] = { eax, ecx, edx, ebx, esi, edi, esp, g_seh_ebp };
    double fp[8];
    int top = g_fp_top;
    unsigned i, n = hcam_size();
    unsigned char *S = (unsigned char *)XBOX_PTR(HCAM_S), *P = (unsigned char *)XBOX_PTR(HCAM_P);
    uint8_t mode = MEM8(0xA48CDCu);
    memcpy(fp, g_fp_stack, sizeof fp);
    hcam_pack(s_hcam_r0);
    if (MEM32(HCAM_MARK) != 0x4D414348u) {
        memcpy(S, s_hcam_r0, n);
        memcpy(P, s_hcam_r0, n);
        MEM32(HCAM_MARK) = 0x4D414348u;   /* 'HCAM' */
        fprintf(stderr, "[HCAM] the hidden 16:9 camera starts (%u bytes of camera state)\n", n);
        fflush(stderr);
    } else {
        /* what changed outside the camera task since its last frame */
        for (i = 0; i < n; i++) if (s_hcam_r0[i] != P[i]) S[i] = s_hcam_r0[i];
    }
    {
        static unsigned char act[0x800];
        act_copy(act, 1);
        hcam_unpack(S);
        MEM8(0xA48CDCu) = mode;   /* rollback.202: the drawing camera, at the real aspect */
        s_hcam_in = 1;
        hcam_iteration();
        s_hcam_in = 0;
        MEM8(0xA48CDCu) = mode;
        hcam_pack(S);
        hcam_unpack(s_hcam_r0);
        act_copy(act, 0);
    }
    eax = regs[0]; ecx = regs[1]; edx = regs[2]; ebx = regs[3];
    esi = regs[4]; edi = regs[5]; esp = regs[6]; g_seh_ebp = regs[7];
    memcpy(g_fp_stack, fp, sizeof fp);
    g_fp_top = top;
}
/* rollback.202: the arrangement turned around. rb201 session (Matt 16:9,
 * Gultigargar 4:3), replayed at both: identical until frame 26103, where
 * the 4:3 camera swung to the other side of the fighters after a wall hit
 * and Matt's 33P became 11P on Gultigargar's side. SetPlayerAngle sets
 * each fighter's display direction (which way forward is) from
 * 0x5A2817, the active camera's mirror flag (slot +0xAD4, copied by
 * sub_00029E30), and checks the slot itself; 0x5A2817 alone is read in
 * some 60 places. So now the game's own camera is the 16:9 one: its task
 * runs with the widescreen bit forced on and its state stays in place for
 * everything the game does. The 4:3 camera is the hidden copy (0xCC1000),
 * run first each camera frame at the real aspect; from the camera task's
 * end (its activation, sub_00027CC0) to the frame's end
 * (d3d4134_frame_done) it is swapped in and activated again for the
 * drawing tasks after it (0xC 0x1C60AB, 0xD 0xE8030, 0xE 0x49790, 0xF
 * 0x691F0); at the frame's end the game's camera and what sub_00029E30
 * wrote are put back, before the next frame's game tasks and before the
 * rollback's frame boundary. */
static const uint32_t s_act_rng[][2] = {
    { 0x59C5B4u, 0x59C5B8u }, { 0x5A27BCu, 0x5A27C0u }, { 0x596AD8u, 0x596ADCu },
    { 0x5A26C4u, 0x5A26C8u }, { 0x591F58u, 0x591F5Cu }, { 0x5964F4u, 0x5964F8u },
    { 0x5A0CC0u, 0x5A0CC4u }, { 0x5964ACu, 0x5964B0u }, { 0x5A2720u, 0x5A2724u },
    { 0x5A2817u, 0x5A2818u }, { 0x593016u, 0x593017u }, { 0x598B1Cu, 0x598B20u },
    { 0x596AC8u, 0x596AC9u }, { 0x598B30u, 0x598B70u }, { 0x5A2680u, 0x5A26C0u },
    { 0x598C30u, 0x598C70u }, { 0x5964B0u, 0x5964F0u }, { 0x596494u, 0x596498u },
    { 0x596990u, 0x596994u }, { 0x596A4Cu, 0x596A50u }, { 0x598AF4u, 0x598AF8u },
    { 0x591FACu, 0x591FB0u }, { 0x5A25D8u, 0x5A25DCu }, { 0x4E023Cu, 0x4E0240u },
    /* rollback.209: the device's view matrix 0xA49220 (the visibility test
     * sub_0017D7B0 works in its view space; some 5000 places read it), the
     * matrices at 0xA493F0..0xA4946F and the transform scratch at
     * 0x1EB810..0x1EBCAB, which the activation writes too */
    { 0xA49220u, 0xA49260u }, { 0xA493F0u, 0xA49470u },
    { 0x1EB810u, 0x1EB850u }, { 0x1EBAF0u, 0x1EBB50u }, { 0x1EBC70u, 0x1EBCB0u },
};
static unsigned char s_hcam_logic[0x5600], s_hcam_act[0x800];
static void act_copy(unsigned char *buf, int save)
{
    unsigned i, at = 0;
    for (i = 0; i < sizeof s_act_rng / sizeof s_act_rng[0]; i++) {
        unsigned n = s_act_rng[i][1] - s_act_rng[i][0];
        if (save) memcpy(buf + at, (const void *)XBOX_PTR(s_act_rng[i][0]), n);
        else memcpy((void *)XBOX_PTR(s_act_rng[i][0]), buf + at, n);
        at += n;
    }
}
void sub_00029E30(void);
/* rollback.207: the drawing steps keep the game's camera block and get only
 * what sub_00029E30 makes from the 4:3 slot (the activation globals: eye,
 * view, view-projection, angles, the mirror flag, and the device
 * transforms); the step's end puts the game's activation back. (rb206
 * swapped the whole block for the drawing steps and copied their writes
 * back; rb215 removes that way and DOA3_HCAM_MODE.) */
extern uint32_t xbox_fiber_current_task(void);
static void hcam_draw_begin(void)
{
    uint32_t regs[] = { eax, ecx, edx, ebx, esi, edi, esp, g_seh_ebp };
    double fp[8];
    int top = g_fp_top;
    memcpy(fp, g_fp_stack, sizeof fp);
    hcam_pack(s_hcam_logic);
    act_copy(s_hcam_act, 1);
    hcam_unpack((const unsigned char *)XBOX_PTR(HCAM_S));
    s_draw_swapped = 1;
    ebx = (uint32_t)(int32_t)(int8_t)MEM8(0x4E023Eu);   /* the slot the game just activated */
    PUSH32(esp, 0); sub_00029E30();
    hcam_unpack(s_hcam_logic);   /* rollback.207: the game's camera block back at once */
    eax = regs[0]; ecx = regs[1]; edx = regs[2]; ebx = regs[3];
    esi = regs[4]; edi = regs[5]; esp = regs[6]; g_seh_ebp = regs[7];
    memcpy(g_fp_stack, fp, sizeof fp);
    g_fp_top = top;
}
void hcam_frame_end(void)
{
    s_view_flag_set = 0;   /* rollback.379 */
    if (!s_draw_swapped) return;   /* (s_draw_ready is cleared at the frame's end, d3d4134_frame_done) */
    act_copy(s_hcam_act, 0);
    s_draw_swapped = 0;
}
/* rollback.203: only in a battle (game mode 0x5A2858 >= 2). rb202 ran it
 * everywhere and swapped the drawing camera in from the camera task's end
 * to the frame's end, which in the menus covered game tasks too: Matt's
 * replay stuck at Press Start, then the menus ran ahead of the inputs.
 * Now the swap brackets only the battle drawing task's frame (0x49790:
 * sub_000498E0 .. sub_00049AE0); the menus run as before rollback.199 (the
 * rb199-rb201 replays matched there at every aspect). Whether the last
 * camera frame was a battle one is kept in guest RAM (HCAM_MARK + 4, rolled
 * back with the rest); entering a battle starts the 4:3 copy afresh. */
static int hcam_battle(void)
{
    return hcam_on() && MEM8(0x5A2858u) >= 2;
}
void hcam_frame_done(void) { s_draw_ready = 0; }
void sub_000237E0(void)
{
    if (!s_hcam_in) {
        hcam_frame_end();   /* not expected: the drawing task's end does it */
        if (hcam_battle()) {
            if (MEM32(HCAM_MARK + 4u) != 1u) MEM32(HCAM_MARK) = 0;   /* a new battle: the copy starts afresh */
            MEM32(HCAM_MARK + 4u) = 1u;
            hcam_run();         /* the drawing camera's frame, at the real aspect */
            s_mode_real = MEM8(0xA48CDCu);
            MEM8(0xA48CDCu) = (uint8_t)(s_mode_real | 1u);   /* the game's camera: 16:9 */
            s_force_wide = 1;
        } else if (hcam_on()) {
            MEM32(HCAM_MARK + 4u) = 0;
        }
    }
    sub_000237E0_gen();
}
void sub_00027CC0_gen(void);
void sub_00027CC0(void)
{
    sub_00027CC0_gen();   /* ends with the activation (sub_00029E30) */
    if (s_hcam_in) return;
    if (s_force_wide) {
        MEM8(0xA48CDCu) = s_mode_real; s_force_wide = 0;
        if (MEM32(HCAM_MARK) == 0x4D414348u) {
            hcam_pack((unsigned char *)XBOX_PTR(HCAM_P));   /* the state at the end of this camera frame */
            {   /* rollback.325: the 4:3 camera on the game camera's side.
                 * The game reads "forward" from its camera's mirror flag
                 * (0x5A2817, the active slot's +0xAD4: SetPlayerAngle);
                 * the 4:3 copy can swing round the fighters on its own
                 * (Matt 16:9 and Gultigargar 4:3, co-op survival: at the
                 * tag-in his view went to the other side, his 9K came out
                 * 7K). When the copy's active slot mirrors differently, it
                 * restarts from the game camera's state (it then pulls back
                 * to its 4:3 distance as before). Both are in guest RAM,
                 * so a rollback repeats it. */
                unsigned char *S = (unsigned char *)XBOX_PTR(HCAM_S);
                const unsigned char *P = (const unsigned char *)XBOX_PTR(HCAM_P);
                int8_t sid = (int8_t)S[0x4E023Eu - 0x4DAE70u];
                if (sid >= 0 && sid < 5) {
                    uint8_t smir = S[0x4DAE90u + (uint32_t)sid * 0xC80u + 0xAD4u - 0x4DAE70u];
                    if (smir != MEM8(0x5A2817u)) {
                        static unsigned s_n;
                        memcpy(S, P, hcam_size());
                        if (s_n++ < 20) {
                            fprintf(stderr, "[HCAM] frame %u: the 4:3 camera mirrored %u, the game's %u: restarted on the game's\n",
                                    g_doa3_frames_presented, smir, MEM8(0x5A2817u));
                            fflush(stderr);
                        }
                    }
                }
            }
            /* rollback.205: the drawing tasks after it swap the 4:3
             * camera in for their own step only (hcam_task_begin / _end) */
            s_draw_ready = 1;
        }
    }
}
/* rollback.203: the battle drawing task's frame */
void sub_000498E0_gen(void);
void sub_00049AE0_gen(void);
/* rollback.205: rb204 (the 4:3 camera from the camera task's end to the
 * frame's end, in a battle) drew right but leaked into the game: the
 * 4:3 replay's game camera parted from 16:9's at frame 1195 (eye height
 * 1.849 against 1.799) and player 2 for frames 1346..1375. One of the tasks
 * after the camera does more than draw. Now each drawing task swaps the
 * 4:3 camera in for its own step only (xbox_fiber.c's restorable task loop
 * calls hcam_task_begin / hcam_task_end around each step) for all four
 * drawing tasks (rollback.206): 1 = 0x1C60AB (0xC), 2 = 0xE8030 (0xD),
 * 4 = 0x49790 (0xE, the 3D scene), 8 = 0x691F0 (0xF, 2D). */
static unsigned hcam_task_mask(void) { return 0xFu; }
static unsigned hcam_task_bit(uint32_t routine)
{
    switch (routine) {
    case 0x1C60ABu: return 1u;
    case 0x0E8030u: return 2u;
    case 0x049790u: return 4u;
    case 0x0691F0u: return 8u;
    }
    return 0;
}
/* rollback.211: the stage effects' lightning (sub_0014D530, run by the
 * drawing task 0x1C60AB) draws the game's own random numbers, and how many
 * depends on the camera: sub_0014FAA0 and sub_0014FF70 test the target's
 * height (0x591F58 > 4.0) before a rand() that short-circuits the second,
 * then pick the flash's direction from the eye and target and request the
 * camera effect (sub_0002A020: slot +0x923). rb210 (DOA3_WATCH on the rb206
 * session at 4:3): the request at frame 14314 came from 0x14FAA0 <-
 * 0x1C6690, with the 4:3 activation in place; a 16:9 game made no request,
 * and its random numbers parted there (the shake at 14316, another intro
 * shot at 16196). These two now run on the game's activation (the 16:9
 * one) while the 4:3 one is swapped in. */
static void hcam_with_game_act(void (*fn)(void))
{
    static unsigned char now43[0x800];
    if (!s_draw_swapped) { fn(); return; }
    act_copy(now43, 1);
    act_copy(s_hcam_act, 0);
    fn();
    act_copy(now43, 0);
}
/* rollback.213: the stage's wind-blown particles draw from the drawing
 * random state, like particle drawing (rb126). DOA3_RAND_TRACE on the rb206
 * session's replay (16:9 against 4:3): the game's random numbers first
 * parted at frame 14143, where a 16:9 game spawned a particle
 * (sub_000E1830, 14 calls) and the 4:3 one did not. sub_000E24B0 (from
 * 0x1C6690, in the stage's drawing task) draws a rand() each frame, skips
 * 4 in 5 frames when the camera looks along the wind, and spawns only with
 * fewer than 0x31 - 0x9BAF48 particles alive, which follows what each
 * screen's particle drawing did. The particles are only drawn; their
 * random numbers now leave the game's alone. (rb212 ran it on the 16:9
 * activation instead: not enough, and rb215 drops that.) This changes the
 * game's random numbers on such stages at every aspect ratio, so replays
 * recorded before rb213 there stop following their session. */
void sub_000E24B0_gen(void);
void sub_000E24B0(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    extern int xbox_fiber_current(void);
    int f = xbox_fiber_current();
    if (f >= 0 && f < 64) s_rand_draw_depth[f]++;
    sub_000E24B0_gen();
    if (f >= 0 && f < 64) s_rand_draw_depth[f]--;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.404: four stage effect callbacks of the drawing task (run through
 * 0x1C6690 like sub_000E24B0): 0x161D30 (its particles respawn round the
 * camera target 0x5A26C4 / 0x5964F4 in 0x160DC0, a rand() each), 0x169800
 * (0x169560), 0x166F60 (0x1668E0, 0x1817C0) and 0x15F8B0 (0xE61E0, 256 a
 * frame). They run on the drawing camera, so how many numbers they draw
 * follows what each screen shows. Ant (16:9) and Gultigargar (4:3), rb400:
 * their rand() calls part in these every frame (DOA3_RAND_FROM 55200 on the
 * session's replay at both aspect ratios), and at the winner outro (frame
 * 55296) the pose pick (0x16F250 -> 0x16E740) drew from a different state:
 * different poses, out of sync. Their numbers now come from the drawing
 * state (rb126), so they leave the game's alone. */
#define RAND_DRAW_WRAP(va) \
    void sub_##va##_gen(void); \
    void sub_##va(void) \
    { \
        extern volatile int g_fib_slice_due; \
        extern void xbox_fiber_timeslice(void); \
        extern int xbox_fiber_current(void); \
        int f = xbox_fiber_current(); \
        if (f >= 0 && f < 64) s_rand_draw_depth[f]++; \
        sub_##va##_gen(); \
        if (f >= 0 && f < 64) s_rand_draw_depth[f]--; \
        if (g_fib_slice_due) xbox_fiber_timeslice(); \
    }
RAND_DRAW_WRAP(00161D30)
RAND_DRAW_WRAP(00169800)
RAND_DRAW_WRAP(00166F60)
RAND_DRAW_WRAP(0015F8B0)
/* rollback.406: and the leaves themselves, whoever calls them: the whole
 * session's trace (rb405, 16:9 against 4:3) parted first at frame 42329 in
 * 0x1668E0 called from 0x166BB0, a callback rb404 did not cover */
RAND_DRAW_WRAP(001668E0)
RAND_DRAW_WRAP(00160DC0)
RAND_DRAW_WRAP(00169560)
void sub_0014FAA0_gen(void);
void sub_0014FF70_gen(void);
/* rollback.245: Options > Video in netplay. The options cursor
 * (sub_000C37F0: Up / Down on any options page) skips the Video page's rows
 * 1 and 2 (page 0x9B3A10 == 5: landing on them goes to 0 going up, 3 going
 * down) unless 0xA48CDC bit 0, the widescreen flag, is set. A 16:9 game and
 * a 4:3 one then moved the cursor differently on the same inputs, and a
 * press on those rows changed a setting on one game only. In netplay the
 * cursor now reads the flag as 4:3 on every game (the rows still draw at
 * 16:9, but cannot be chosen). */
void sub_000C37F0_gen(void);
void sub_000C37F0(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    extern int netboot_active(void);
    if (netboot_active() && MEM8(0x9B3A10u) == 5 && (MEM8(0xA48CDCu) & 1)) {
        MEM8(0xA48CDCu) &= (uint8_t)~1u;
        sub_000C37F0_gen();
        MEM8(0xA48CDCu) |= 1u;
    } else sub_000C37F0_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.243: the stage's layer flags. sub_00154C00 (from the stage
 * function sub_00153F60, in the drawing task 0x1C60AB) fades the stage
 * geometry between camera and fighters, then sets 0xA3FCF0 from the eye's
 * x (0x59C5B4 against 0x2513F0 and 5.0) and 0xA3FCF1 from its z (0x596AD8
 * 2 below 0x251934, else 1 from 0x251930 up, else 0; 0 while 0xA4168C). The rest of the stage
 * function updates and draws only the layers those flags pick, and some of
 * those updates draw the game's random numbers: the path object
 * sub_00157640 (state 0xA35850..) is skipped while 0xA3FCF1 is 2. rb240
 * session 2 (Matt 16:9, Gultigargar 4:3), replayed at both with rb242's
 * [STAGE] lines: the object stood still for frames 7347..7379 at 16:9 and
 * 7347..7384 at 4:3 (the 4:3 eye farther back), so its rand() every 256
 * updates came 5 frames later at 4:3 (7396 against 7401), and fight 3's
 * CPU took another branch (fight checks from poll 7730). Under the hidden
 * camera the two flags are now set again from the game's activation (the
 * 16:9 eye) after the fade, which keeps the 4:3 view. */
void sub_00154C00_gen(void);
static void stage_layer_flags(void)
{
    float x = MEMF(0x59C5B4u), z = MEMF(0x596AD8u);
    uint8_t f0, f1;
    if (x < MEMF(0x2513F0u)) f0 = 1;
    else f0 = (x < MEMF(0x250EE8u)) ? 0 : 2;
    if (z < MEMF(0x251934u)) f1 = 2;
    else f1 = (z < MEMF(0x251930u)) ? 0 : 1;
    if (MEM32(0xA4168Cu)) f1 = 0;
    MEM8(0xA3FCF0u) = f0;
    MEM8(0xA3FCF1u) = f1;
}
/* rollback.379: the drawing view's own flags for the four wall pieces
 * sub_00153F60 draws or leaves out by them (table 0xA3F2C0 +0xCC/+0xD0 by
 * the eye's x, +0x4B4/+0x4B8 by its z; sub_0017D900 / sub_0017EA20 only
 * draw). rb243 gave the whole stage function the 16:9 eye's flags, so a 4:3
 * screen, whose camera sits farther back, kept drawing the wall its camera
 * had passed: Matt's rb378 session, Gultigargar at 4:3, the camera inside
 * the aquarium glass. The stage's updates still read the 16:9 flags (0xA3FCF0
 * / 0xA3FCF1); only these draw choices take the view's (patched reads in
 * gen/recomp_0005.c). */
static uint8_t s_view_flag[2];
uint8_t doa3_stage_view_flag(int which)
{
    if (s_view_flag_set && s_draw_swapped) return s_view_flag[which & 1];
    return MEM8(0xA3FCF0u + (uint32_t)(which & 1));
}
uint16_t doa3_stage_view_flags16(void)   /* rollback.380: both, as sub_00154EA0 reads them */
{
    return (uint16_t)(doa3_stage_view_flag(0) | (doa3_stage_view_flag(1) << 8));
}
void sub_00154C00(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    sub_00154C00_gen();
    s_view_flag[0] = MEM8(0xA3FCF0u); s_view_flag[1] = MEM8(0xA3FCF1u);
    s_view_flag_set = 1;
    if (s_draw_swapped) {
        static int s_n;
        uint8_t o0 = MEM8(0xA3FCF0u), o1 = MEM8(0xA3FCF1u);
        hcam_with_game_act(stage_layer_flags);
        if ((o0 != MEM8(0xA3FCF0u) || o1 != MEM8(0xA3FCF1u)) && s_n < 20) {
            extern unsigned g_doa3_frames_presented;
            s_n++;
            fprintf(stderr, "[HCAM] frame %u: stage layer flags %u/%u at this view (walls), %u/%u at 16:9 (the rest)\n",
                    g_doa3_frames_presented, o0, o1, MEM8(0xA3FCF0u), MEM8(0xA3FCF1u));
        }
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_0014FAA0(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    hcam_with_game_act(sub_0014FAA0_gen);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_0014FF70(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    hcam_with_game_act(sub_0014FF70_gen);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void hcam_task_begin(uint32_t routine)
{
    if (s_draw_ready && !s_draw_swapped && (hcam_task_bit(routine) & hcam_task_mask()) &&
        MEM32(HCAM_MARK) == 0x4D414348u && hcam_battle())
        hcam_draw_begin();
}
void hcam_task_end(uint32_t routine)
{
    (void)routine;
    hcam_frame_end();
}
void sub_000498E0(void)
{
    sub_000498E0_gen();
}
void sub_00049AE0(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    sub_00049AE0_gen();   /* rollback.204: the swap now lasts to the frame's end */
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* rollback.188: the free camera's pose stays in the camera slot until the
 * frame is presented (free_camera_frame_restore, from the present), not
 * just through this activation. Passes later in the frame that read the
 * slot itself (its eye, target or matrices) rather than the globals this
 * call sets -- Azuchi's reflection camera, Matt: it stayed on the normal
 * camera while Ice Cave's followed the free camera -- now see the free
 * camera too. The slot's eye and target are copies made each frame from the
 * camera's own state (0x26DD0: Position2 = Position, Target2 = Target), so
 * the scripted trajectory is not fed back; the restore at the present puts
 * the source values back before the next frame's update anyway. */
static int s_fc_pending;
static uint32_t s_fc_camera;
static unsigned char s_fc_backup[0x210 - 0xA8];
void free_camera_frame_restore(void)
{
    if (DOA3_IS_PAL()) {
        extern void eu_free_camera_frame_restore(void);
        eu_free_camera_frame_restore();
        return;
    }
    if (!s_fc_pending) return;
    memcpy((void *)XBOX_PTR(s_fc_camera + 0xA8), s_fc_backup, sizeof(s_fc_backup));
    s_fc_pending = 0;
}
void sub_00029E30(void)
{
    uint32_t camera;
    float eye[3], target[3], override_eye[3], override_target[3];
    unsigned char *backup = s_fc_backup;
    if (ebx >= 5) { sub_00029E30_gen(); return; }
    camera = 0x4DAE90u + ebx * 0xC80u;
    if (!MEM8(camera + 0xABC)) { sub_00029E30_gen(); return; }
    {   /* rollback.188 diagnostics: the camera slots a free-camera frame
         * activates (the first few frames after it is turned on) */
        static int s_was_on, s_frames;
        static unsigned s_frame;
        extern unsigned g_doa3_frames_presented;
        int on = free_camera_enabled();
        if (on && !s_was_on) s_frames = 0;
        s_was_on = on;
        if (on && s_frames < 6) {
            if (s_frame != g_doa3_frames_presented) { s_frame = g_doa3_frames_presented; s_frames++; }
            if (s_frames <= 5) {
                fprintf(stderr, "[FREECAM] frame %u: camera %u activated%s, eye %.2f %.2f %.2f\n",
                        g_doa3_frames_presented, ebx,
                        s_fc_pending && s_fc_camera == camera ? " again (free camera pose kept)" : "",
                        MEMF(camera + 0xA8), MEMF(camera + 0xAC), MEMF(camera + 0xB0));
                fflush(stderr);
            }
        }
    }
    if (s_fc_pending && s_fc_camera == camera) {
        /* activated again in the same frame: the slot still holds the
         * overridden pose/FOV and matrices; VP_LOGIC was already built from
         * the unmodified 16:9 game camera on the first activation. */
        sub_00029E30_gen();
        return;
    }
    if (s_fc_pending) free_camera_frame_restore();   /* another slot: put the first back */
    /* Build the 16:9 logic view-projection from the unmodified game camera
     * BEFORE any visual pose/FOV override (free camera or 16:10 Vert+). */
    if (!s_draw_swapped) vp169_build(camera);   /* rollback.202: the game's (16:9) camera only */
    for (int i = 0; i < 3; ++i) {
        eye[i] = MEMF(camera + 0xA8 + 4*i);
        target[i] = MEMF(camera + 0xB8 + 4*i);
    }
    int override_pose = free_camera_view(ebx, eye, target, override_eye, override_target);
    float original_fov = MEMF(camera + 0xD8);
    float fov = free_camera_projection_fov(ebx, original_fov);
    /* 16:10 is Vert+ relative to 16:9: expand vertical FOV in tangent space by
     * 10/9 so horizontal FOV matches 16:9 (zero left/right crop) while the
     * extra 16:10 height shows more vertically. Restored at the frame boundary
     * before the next frame's camera update and rollback snapshots. */
    if (video_get_aspect() == VIDEO_ASPECT_16_10 && fov > 0.001f && fov < 3.13f) {
        fov = 2.0f * atanf((10.0f / 9.0f) * tanf(fov * 0.5f));
    }
    /* rollback.488: an imported stage's camera shake (d2s_fx_shake.c: DOA2U's
     * ApplyCameraShakeChannels on this activation's pose, put back at the
     * present like the free camera's); not while the free camera flies */
    int shake_pose = 0;
    float shake_roll = MEMF(camera + 0xDC), shake_fov = 0.0f;
    if (!override_pose) {
        int d2s_current(void); int d2s_fx_shake_active(void);
        int d2s_fx_shake_pose(float eye[3], float target[3], float *roll, float *fov);
        if (d2s_current() >= 0 && d2s_fx_shake_active()) {
            memcpy(override_eye, eye, sizeof override_eye);
            memcpy(override_target, target, sizeof override_target);
            shake_pose = d2s_fx_shake_pose(override_eye, override_target, &shake_roll, &shake_fov);
        }
    }
    fov += shake_fov;
    if (!override_pose && !shake_pose && memcmp(&fov, &original_fov, sizeof(fov)) == 0) {
        sub_00029E30_gen();
        return;
    }
    memcpy(backup, (void *)XBOX_PTR(camera + 0xA8), sizeof(s_fc_backup));
    if (override_pose) {
        for (int i = 0; i < 3; ++i) {
            MEMF(camera + 0xA8 + 4*i) = override_eye[i];
            MEMF(camera + 0xB8 + 4*i) = override_target[i];
        }
        MEMF(camera + 0xDC) = free_camera_roll(); /* No scripted roll while flying; rollback.471: the free camera's own (LB / RB) */
    } else if (shake_pose) {
        for (int i = 0; i < 3; ++i) {
            MEMF(camera + 0xA8 + 4*i) = override_eye[i];
            MEMF(camera + 0xB8 + 4*i) = override_target[i];
        }
        MEMF(camera + 0xDC) = shake_roll;
    }
    /* Native builder uses tan(D8 * 0.5); D8 is vertical FOV in radians.
     * Rebuild projection and culling together, then restore scripted values. */
    MEMF(camera + 0xD8) = fov;
    {
        uint32_t regs[] = {eax, ecx, edx, ebx, esi, edi, esp, g_seh_ebp};
        double fp[8];
        int top = g_fp_top;
        uint16_t cw = g_x87_cw;
        memcpy(fp, g_fp_stack, sizeof(fp));
        /* 1.0.4: the projection's near plane is 0x598B2C (0.3; far at
         * 0x596A68); while flying, Photo Mode's Near clip replaces it for
         * this build only. */
        uint32_t near_saved = MEM32(0x598B2Cu);
        if (override_pose && free_camera_near_cm() < 30)
            MEMF(0x598B2Cu) = free_camera_near_cm() * 0.01f;
        eax = camera;
        PUSH32(esp, 0);
        sub_00027720_gen();
        MEM32(0x598B2Cu) = near_saved;
        eax = regs[0]; ecx = regs[1]; edx = regs[2]; ebx = regs[3];
        esi = regs[4]; edi = regs[5]; esp = regs[6]; g_seh_ebp = regs[7];
        memcpy(g_fp_stack, fp, sizeof(fp));
        g_fp_top = top; g_x87_cw = cw;
    }
    sub_00029E30_gen();
    s_fc_camera = camera;
    s_fc_pending = 1;   /* rollback.188: restored at the frame boundary */
}
/* FREE_CAMERA_HOOK_END */
#endif

/* ======================================================================
 * Shared helpers, carried over from upstream (version-neutral).
 * Used by main.c, the kernel bridge, fibers, NV2A, netplay and the UI.
 * ====================================================================== */

uint32_t doa3_dbg_read32(uint32_t va) { return MEM32(va); }

uint32_t doa3_dbg_read8(uint32_t va)  { return MEM8(va); }

static uint32_t s_wseed[64];

void doa3_worker_rand_seed(uint32_t seed)
{
    int i;
    for (i = 0; i < 64; i++) s_wseed[i] = (seed ^ (uint32_t)(i * 0x9E3779B1u)) | 1u;
}

void recomp_itail_fail_log(uint32_t va)
{
    static uint32_t seen[16];
    static int n = 0;
    for (int i = 0; i < n; i++) if (seen[i] == va) return;
    if (n < 16) {
        seen[n++] = va;
    }
}

/* Run the DPCs guest code queued with KeInsertQueueDpc (kernel_bridge.c),
 * once per frame from the present, at DISPATCH_LEVEL as on the Xbox. Raised
 * IRQL masks them: they wait until the code that raised it lowers it. (The
 * APU interrupt that used to come through here went with the APU: DirectSound
 * is high level now, recomp_dsound.c.) */
void doa3_deliver_dpcs(void)
{
    extern int xbox_kernel_pop_dpc(uint32_t *, uint32_t *, uint32_t *);
    extern recomp_func_t recomp_lookup(uint32_t xbox_va);
    extern recomp_func_t recomp_lookup_manual(uint32_t xbox_va);
    extern int xbox_kernel_interrupt_begin(void);
    extern void xbox_kernel_interrupt_end(void);
    extern unsigned char xbox_current_irql(void);
    extern unsigned char xbox_set_irql(unsigned char irql);
    uint32_t dpc, a1, a2;
    unsigned char irql0;
    /* Not nested in itself; the in-delivery flag is part of the interrupt
     * checkpoint (kernel_interrupt.c), so a rollback restores it too. */
    if (xbox_current_irql() >= 2 || !xbox_kernel_interrupt_begin()) return;
    irql0 = xbox_set_irql(2);
    while (xbox_kernel_pop_dpc(&dpc, &a1, &a2)) {
        uint32_t droutine = MEM32(dpc + 12), dctx = MEM32(dpc + 16);
        recomp_func_t fn = recomp_lookup_manual(droutine);
        if (!fn) fn = recomp_lookup(droutine);
        if (!fn) continue;
        {
            uint32_t saved_esp = esp;
            PUSH32(esp, a2);
            PUSH32(esp, a1);
            PUSH32(esp, dctx);
            PUSH32(esp, dpc);
            PUSH32(esp, 0);
            fn();
            esp = saved_esp;
        }
    }
    xbox_set_irql(irql0);
    xbox_kernel_interrupt_end();
}

volatile int g_doa3_post_movie = 0;

uint64_t doa3_guest_rdtsc(void)
{
    return xbox_det_rdtsc();
}


volatile int g_doa3_in_pump = 0;

Nv2aTargetsState g_doa3_targets;
int doa3_targets_capture(Nv2aTargetsState *out)
{ if (!out) return 0; *out=g_doa3_targets; return 1; }
static unsigned g_doa3_aa_shot;   /* frame to screenshot with its method trace (multisampled screens) */

uint32_t g_flg_a, g_flg_b;
int g_flg_w = 4, g_flg_test;

int rc_flg_cc(int cc)
{
    uint32_t mask = (g_flg_w == 1) ? 0xFFu : (g_flg_w == 2) ? 0xFFFFu : 0xFFFFFFFFu;
    uint32_t sign = (g_flg_w == 1) ? 0x80u : (g_flg_w == 2) ? 0x8000u : 0x80000000u;
    uint32_t a = g_flg_a & mask, b = g_flg_b & mask, r;
    int zf, sf, cf = 0, of = 0, pf, i, ones = 0;
    unsigned lo;

    if (g_flg_test) {
        r = (a & b) & mask;
    } else {
        r = (a - b) & mask;
        cf = (a < b);
        of = ((((a ^ b) & (a ^ r)) & sign) != 0);
    }
    zf = (r == 0);
    sf = ((r & sign) != 0);
    lo = (unsigned)(r & 0xFFu);
    for (i = 0; i < 8; i++) if (lo & (1u << i)) ones++;
    pf = ((ones & 1) == 0);

    switch (cc) {
    case 0:  return zf;                 /* je  */
    case 1:  return !zf;                /* jne */
    case 2:  return cf;                 /* jb  */
    case 3:  return !cf;                /* jae */
    case 4:  return cf || zf;           /* jbe */
    case 5:  return !cf && !zf;         /* ja  */
    case 6:  return sf != of;           /* jl  */
    case 7:  return sf == of;           /* jge */
    case 8:  return zf || (sf != of);   /* jle */
    case 9:  return !zf && (sf == of);  /* jg  */
    case 10: return sf;                 /* js  */
    case 11: return !sf;                /* jns */
    case 12: return of;                 /* jo  */
    case 13: return !of;                /* jno */
    case 14: return pf;                 /* jp  */
    case 15: return !pf;                /* jnp */
    default: return 0;
    }
}

uint32_t g_doa3_pb_base = 0, g_doa3_pb_end = 0;

static uint64_t g_icall_fail_logged = 0;

#define ICALL_CENSUS_MAX 256
static struct { uint32_t va; uint32_t hits; } g_icall_census[ICALL_CENSUS_MAX];
static int g_icall_census_n;

static int g_icall_census_overflow;

void recomp_icall_fail_log(uint32_t va)
{
    int new_target = 0;
    {   int i;
        for (i = 0; i < g_icall_census_n; i++)
            if (g_icall_census[i].va == va) { g_icall_census[i].hits++; break; }
        if (i == g_icall_census_n) {
            if (g_icall_census_n < ICALL_CENSUS_MAX) {
                new_target = 1;
                g_icall_census[g_icall_census_n].va = va;
                g_icall_census[g_icall_census_n].hits = 1;
                g_icall_census_n++;
            } else {
                g_icall_census_overflow = 1;
            }
        }
    }
    if (new_target) {
        /* An indirect call into nothing does nothing at all: name each new
         * target once (3.1: Sofdec's B-picture routines 0x20E200/0x20E290
         * were missing and every B-frame macroblock they own stayed blank). */
        fprintf(stderr, "[ICALL] no function at %08X (indirect call skipped; first time)\n", va);
        fflush(stderr);
    }
    if (g_icall_fail_logged < 200 || new_target) {
        if (va == 0) {
            void *bt[10]; int n = CaptureStackBackTrace(1, 10, bt, NULL);
        }
        g_icall_fail_logged++;
    }
}

/* ======================================================================
 * Version-specific hooks still to be re-derived for this XBE.
 * Upstream's 3.0 bodies are in reference/recomp_manual_30.c.
 * ====================================================================== */

static void doa3_port_todo_once(const char *what)
{
    fprintf(stderr, "[%s] %s: not ported to this XBE yet\n", DOA3_XBE_REGION, what);
}

#if defined(DOA3_XBE_ID_JAPAN)
/* The 4134 D3D device is static at 0x1EB3A0 (g_pDevice 0x1EDE80). Surface
 * pointers in it: +0x2070 render target, +0x2074 depth, +0x2078 buffer
 * count, +0x207C back buffer (the 2x2 supersampled one while multisampling),
 * +0x2080/+0x2084 the display buffers. Surface: +4 Data, +0xC Format,
 * +0x10 Size (width-1 bits 0-11, height-1 bits 12-23). Device flag +8 bit
 * 0x4000 = multisampled back buffer, resolved at Swap (sub_001E11A0). */
#define D3D31_DEV() MEM32(DOA3_D3D_PDEVICE_VA)

/* Guest display size: the display buffer's own surface size. On character
 * select the game turns on 2x2 supersampling and the back buffer becomes
 * 1440x960, while the 2D overlay keeps arriving in display pixels. */
int doa3_guest_display_size(unsigned *w, unsigned *h)
{
    uint32_t dev = D3D31_DEV(), s, sz, dw, dh;
    if (!dev) return 0;
    s = MEM32(dev + 0x2080);
    if (!s) return 0;
    sz = MEM32(s + 0x10);
    if (!sz) return 0;
    dw = (sz & 0xFFFu) + 1; dh = ((sz >> 12) & 0xFFFu) + 1;
    if (dw < 64u || dw > 4096u || dh < 64u || dh > 4096u) return 0;
    *w = dw; *h = dh;
    return 1;
}

/* While multisampling, Swap points the render target at the display buffer,
 * binds the supersampled back buffer as texture 0 and draws a filter quad
 * over the screen. The translator renders the back buffer straight into the
 * host swap chain, so that quad would sample guest memory nobody wrote (all
 * black) and cover the frame: character select came out black. This names
 * the surface such a draw samples so the translator can skip it. */
uint32_t doa3_aa_resolve_source(void)
{
    uint32_t dev = D3D31_DEV(), s;
    if (!dev || !(MEM32(dev + 8) & 0x4000u)) return 0;
    s = MEM32(dev + 0x207C);
    return s ? (MEM32(s + 4) & 0x03FFFFFFu) : 0;
}

/* D3DDevice_SetRenderTarget(pRenderTarget, pZBuffer), ret 8.
 * Records every surface the game renders into that is not one of the
 * device's own back/display buffers (the stage reflection targets), so the
 * translator sends those to an offscreen host target and later draws that
 * sample them read it. 3.0's equivalent hook is sub_001B1350. */
/* Offscreen SetRenderTarget calls so far (sub_001C1D0F below tells from it
 * whether a reflection capture happened). */
static unsigned g_doa3_offrt_sets;
void sub_001DC8E0_gen(void);
static uint32_t targets_read(void *opaque,uint32_t address)
{ (void)opaque; return MEM32(address); }
void sub_001DC8E0(void)
{
    uint32_t arg=MEM32(esp+4), dev=D3D31_DEV();
    if (DOA3_IS_PAL()) { extern void eu_sub_001DD220_gen(void); eu_sub_001DD220_gen(); }
    else sub_001DC8E0_gen();
    {   /* 1.0.4: count offscreen render-target sets for sub_001C1D0F */
        uint32_t t = (!arg && dev) ? MEM32(dev + 0x2070) : arg;
        if (dev && t >= 0x1000 && t < 0x08000000u && t != MEM32(dev + 0x207C) &&
            t != MEM32(dev + 0x2080) && t != MEM32(dev + 0x2084))
            g_doa3_offrt_sets++;
    }
    uint32_t added=nv2a_targets_update(&g_doa3_targets,dev,arg,targets_read,NULL);
    if (added) {
        uint32_t sz=MEM32(added+0x10), data=MEM32(added+4)&0x03FFFFFFu;
        fprintf(stderr,"[RTT] offscreen target #%u: surface %08X data %08X size %ux%u format %08X\n",
                g_doa3_offrt_n,added,data,(sz&0xFFFu)+1,((sz>>12)&0xFFFu)+1,MEM32(added+0xC));
    }
}

/* Zack's costume 3 reflection capture (1.0.4). sub_001C1D0F(character,
 * costume, slot) renders the stage into the 256x256 picture 0x5A2B30[slot]
 * that his metallic suit (character 0, costume 0x02) reflects. The task
 * loop 0x1C60AB calls it for both fighters every frame (through 0x1C5F54),
 * and it only renders when something changed:
 *   - 0x596A37 dropped to 0 (0x9B36A8 is last frame's "it was 0"); it is a
 *     fight phase, 0 for a moment at the start of a fight only,
 *   - 0x5C93AA rose (0x9B3710 is last frame's copy),
 *   - 0xC59865 changed (0x9B36A0 is last frame's copy),
 *   - or, in Team Battle only (mode 0x5A2858 == 10), a side's fighter
 *     changed (0x9B3717 / 0x9B371B).
 * Then it checks the slot's loaded model (0x861E0: 0x5B20B2 + slot*6).
 * A Survival opponent joins in the middle of the fight with 0x596A37 at 1
 * or 2 and none of the others, in the other slot (1 after 3, Matt's
 * 1.0.4.13 log), so his suit kept whatever picture that slot had (the Beach
 * by default). In Survival, a Zack in costume 3 in a slot that has not been
 * captured for him (a CPU's: for his place in the queue) is captured:
 * make last frame's copy of 0xC59865 differ for this call only (the loop
 * rewrites the copy right after), every frame until the capture happens
 * (the model check may hold it back for a while). */
/* Animated costume materials (1.0.4, DOA2 Ultimate costumes). DOA2U runs
 * a CAT section A type 11 every frame for each fighter (DOA2.xbe 0x5D0E0 /
 * 0x5D000): keyframed material colors over a cycle, written into every
 * material whose key matches. DOA3 has nothing like it. The converter
 * (doau2doa3.py) puts the keys in a GLW2 block and the pair (0x0B, offset
 * from section A) in section A's dispatch, which DOA3's own reader (0x491D0)
 * steps over; here the block is run for a costume slot, as DOA2U does:
 *   +0 'GLW2', +4 u8 keys, blend, cycle, targets, +8 u8 times[16] (percent
 *   of the cycle), +0x18 u32 target[] (XPR file offsets of the 17 colors,
 *   D A S E + power, at material record +0x24), then keys x 17 floats, then a u32
 * check naming the XPR (rb291, see below).
 * The timer is DOA2U's (5 units a frame over cycle * 30, from 0 when the
 * costume loads), one per slot, moved on once per live frame and not while
 * the game is paused (0x5A27A0 == 1: DOA2U's glow stops in the pause, Matt;
 * rb267 ran it from the frame count, which kept going), nor in a rollback's
 * resimulation (its frames ran live already). Slot s: 0x5A0CF0 + s * 0x1C holds the XPR (+0) and the CAT's
 * section A (+0x18), set by 0x8AA50 / 0x491D0. */
static float glow_f(uint32_t a) { union { uint32_t u; float f; } v; v.u = MEM32(a); return v.f; }
/* A recomp entry in a costume slot's CAT section A dispatch (as 0x491D0
 * walks it: types 1, 3 and 4 take a value; any other word is one dword):
 * 0x0B the animated material, 0x0D the stage reflection. 0 if none. */
static int slot_cat_entry(uint32_t slot, uint32_t type, uint32_t *value)
{
    uint32_t sa, p, n;
    if (slot >= 4) return 0;
    sa = MEM32(0x5A0CF0u + slot * 0x1Cu + 0x18u);
    if (sa < 0x1000u || sa >= 0x07F00000u) return 0;
    for (p = sa + 4, n = 0; n < 32; n++) {
        uint32_t ty = MEM32(p);
        if (!ty) break;
        if (ty == type) { *value = MEM32(p + 4); return 1; }
        p += (ty == 1 || ty == 3 || ty == 4) ? 8u : 4u;
    }
    return 0;
}
/* 2.0.1.13: the cycle's timer and the costume it belongs to are kept in
 * guest RAM (stack bottom, see sub_001C1D0F), stepped once per call (the
 * task loop's, one a frame for each slot) and so by a resimulation as well:
 * kept in C and stepped by presented frames outside resimulations, the
 * colours written into the XPR after a rollback were another frame's. */
#define GLOW_TOLD(s)  MEM32(0x00CC00E0u + (s) * 4u)
#define GLOW_TIMER(s) MEM32(0x00CC00F0u + (s) * 4u)
static void costume_glow(uint32_t slot)
{
    static uint32_t s_told[4];   /* log only */
    uint32_t xpr, sa, g = 0, rel = 0, i, nk, blend, cycle, nt, size, period, t, pct;
    float r[17], a[17], b[17];
    if (slot >= 4) return;
    xpr = MEM32(0x5A0CF0u + slot * 0x1Cu);
    sa = MEM32(0x5A0CF0u + slot * 0x1Cu + 0x18u);
    if (xpr < 0x1000u || xpr >= 0x07F00000u || sa < 0x1000u || sa >= 0x07F00000u) return;
    if (MEM32(xpr) != 0x30525058u) return;                       /* 'XPR0' */
    if (slot_cat_entry(slot, 0x0Bu, &rel)) g = sa + rel;
    if (!g || g >= 0x07F00000u || MEM32(g) != 0x32574C47u) return; /* 'GLW2' */
    nk = MEM8(g + 4); blend = MEM8(g + 5); cycle = MEM8(g + 6); nt = MEM8(g + 7);
    size = MEM32(xpr + 4);
    if (!nk || nk > 16 || !cycle || !nt) return;
    {   /* rb291: the block names its XPR (doa2u_convert.c glow_check: FNV-1a
         * over each target material's bounding sphere, record +0x10..+0x1F).
         * On a costume switch the next costume's XPR is read into the same
         * buffer while the slot still has this CAT; the keys went on being
         * written at this costume's offsets into it (aya18 -> COS.1: 28
         * materials' colors over aya02's records), its material binding
         * (0x87310) took the floats for texture numbers and read through
         * them far outside guest memory, and the audio mixer crashed
         * (Matt's costume-select crash, rb288-290). */
        uint32_t h = 0x811C9DC5u, k2, j;
        for (j = 0; j < nt; j++) {
            uint32_t off = MEM32(g + 0x18u + j * 4u);
            if (off < 0x24u || off + 0x44u > size) return;
            for (k2 = 0; k2 < 16; k2++) { h ^= MEM8(xpr + off - 0x14u + k2); h *= 0x01000193u; }
        }
        if (h != MEM32(g + 0x18u + nt * 4u + nk * 0x44u)) return;
    }
    period = cycle * 30u;
    if (GLOW_TOLD(slot) != xpr + g) {   /* a costume loaded into the slot: its timer starts at 0, as DOA2U's */
        GLOW_TOLD(slot) = xpr + g;
        GLOW_TIMER(slot) = 0;
    } else if (MEM8(0x5A27A0u) != 1) {
        GLOW_TIMER(slot) = (GLOW_TIMER(slot) + 5u) % period;
    }
    t = GLOW_TIMER(slot) % period;
    pct = ((period >> 1) + t * 100u) / period;   /* 0x5D000: a byte, 0..100 */
    {   const uint32_t K = g + 0x18u + nt * 4u, T = g + 8u;
        uint32_t c;
        if (nk == 1) {
            for (c = 0; c < 17; c++) r[c] = glow_f(K + c * 4u);
        } else if (blend == 0) {
            /* 0x5CAC0: from the last key down, r = (pct - T[i]) * r + K[i] */
            int k;
            for (c = 0; c < 17; c++) r[c] = glow_f(K + (nk - 1) * 0x44u + c * 4u);
            for (k = (int)nk - 2; k >= 0; k--) {
                float d = (float)((int)pct - (int)MEM8(T + (uint32_t)k));
                for (c = 0; c < 17; c++) r[c] = d * r[c] + glow_f(K + (uint32_t)k * 0x44u + c * 4u);
            }
        } else {
            /* 0x5CBA0: the bracketing keys, a straight blend (and the first
             * or last two carried on outside them) */
            uint32_t lo = 0, hi = 1, k;
            if (pct < MEM8(T)) { lo = 0; hi = 1; }
            else if (pct > MEM8(T + nk - 1)) { lo = nk - 2; hi = nk - 1; }
            else for (k = 0; k + 1 < nk; k++) if (MEM8(T + k) <= pct && pct <= MEM8(T + k + 1)) { lo = k; hi = k + 1; break; }
            {   float t0 = (float)MEM8(T + lo), t1 = (float)MEM8(T + hi);
                float f = t1 != t0 ? ((float)pct - t0) / (t1 - t0) : 0.0f;
                for (c = 0; c < 17; c++) {
                    a[c] = glow_f(K + lo * 0x44u + c * 4u); b[c] = glow_f(K + hi * 0x44u + c * 4u);
                    r[c] = a[c] + f * (b[c] - a[c]);
                }
            }
        }
        for (i = 0; i < nt; i++) {
            uint32_t off = MEM32(g + 0x18u + i * 4u);
            if (off < 0x24u || off + 0x44u > size || (int32_t)MEM32(xpr + off - 0x24u) >= 0) continue;
            for (c = 0; c < 17; c++) { union { float f; uint32_t u; } v; v.f = r[c]; MEM32(xpr + off + c * 4u) = v.u; }
        }
    }
    if (s_told[slot] != xpr + g) {
        s_told[slot] = xpr + g;
        fprintf(stderr, "[GLOW] slot %u: animated material, %u keys, blend %u, cycle %u (%u frames), %u material(s)\n",
                slot, nk, blend, cycle, period / 5u, nt);
        fflush(stderr);
    }
}

void sub_001C1D0F_gen(void);
/* 2.0.1.13: the capture's bookkeeping is kept in guest RAM at the bottom of
 * the main stack (beside the drawing random state, 0xCC0010), so a rollback
 * puts it back with the rest. The capture renders the stage and moves the
 * camera and stage state (0x180510, ai_RenderArenaResetAll,
 * ai_CameraActivateSlot), and the task loop runs it in a resimulation too:
 * kept in C, a resimulated frame found the capture already done and skipped
 * the one the live frame forced, and the games went apart (Matt and Scott,
 * CO-OP Survival Tag, 2.0.1.12: a converted DOA2U costume with a reflection
 * joining at 29060 in the session replay). The 8-frame recapture counts this
 * hook's own calls for the slot (one a frame), not presented frames, which a
 * resimulation does not advance. */
#define REFL_DONE(s)  MEM32(0x00CC00A0u + (s) * 4u)   /* 1 + key of the last capture in each slot */
#define REFL_FIGHT(s) MEM32(0x00CC00B0u + (s) * 4u)   /* 1 + key of the last capture in the fight phase */
#define REFL_WHEN(s)  MEM32(0x00CC00C0u + (s) * 4u)   /* REFL_TICK at the last capture */
#define REFL_TICK(s)  MEM32(0x00CC00D0u + (s) * 4u)   /* this hook's calls for the slot */
void sub_001C1D0F(void)
{
    extern unsigned g_doa3_frames_presented;
    uint32_t ch = MEM8(esp + 4), costume = MEM8(esp + 8), slot = MEM8(esp + 12);
    uint32_t mode = MEM8(0x5A2858u), phase = MEM8(0x596A37u), before = g_doa3_offrt_sets, saved = 0;
    uint32_t key, side, human = 0;
    int force = 0, refl, other;
    /* A human's slot keeps its fighter from one opponent to the next, so
     * only a CPU slot's key has the queue position in it. Recapturing the
     * player's Zack as well as a joining Zack in the same frame left both
     * suits white (Matt, 1.0.4.14, with the test switch giving the
     * opponent the player's costume). */
    for (side = 0; side < 2; side++)
        if (MEM8(0x59CF58u + side * 0x68u) == 1 && MEM8(0x59CF5Bu + side * 0x68u) == slot) human = 1;
    key = 1u + (((human ? 0xFFu : MEM8(0x596ADCu)) << 16) | (ch << 8) | costume);
    /* 1.0.4: a converted DOA2U costume with a stage reflection (aya48, from
     * DOA2U aya18's helmet: CAT type 13) has its reflection textures at
     * 0x21/0x22 (doau2doa3.py) and (0x0D, 0x00210022) in its CAT, and gets
     * Zack's capture: the same triggers and the same Survival recapture. */
    {   uint32_t v = 0;
        refl = (ch == 0x00 && costume == 0x02) ||
               (slot < 4 && slot_cat_entry(slot, 0x0Du, &v) && v == 0x00210022u && MEM32(MEM32(0x5A0CF0u + slot * 0x1Cu)) == 0x30525058u);
        other = refl && !(ch == 0x00 && costume == 0x02); }
    if (slot < 4) REFL_TICK(slot)++;
    if (mode != 5 || slot >= 4) {
        uint32_t i;
        for (i = 0; i < 4; i++) {
            if (REFL_DONE(i)) REFL_DONE(i) = 0;
            if (REFL_FIGHT(i)) REFL_FIGHT(i) = 0;
        }
    } else if (refl &&
               (REFL_DONE(slot) != key || (!human && phase == 1 && REFL_FIGHT(slot) != key) ||
                (!human && phase == 2 && REFL_FIGHT(slot) != key &&
                 REFL_TICK(slot) - REFL_WHEN(slot) >= 8u))) {
        /* A joining opponent is captured as he comes in (0x596A37 is 2,
         * the KO phase) and once more when the fight resumes (1): a
         * capture taken while the stage is still in its KO effects (Matt,
         * 1.0.4.15: a wall explosion finishing the previous opponent) came
         * out white. Until the fight resumes (about 50 frames), it is
         * captured again every 8 frames, so a white picture doesn't stay
         * on him for the whole jump (Matt saw that once in 1.0.4.16). */
        force = 1;
        saved = MEM8(0x9B36A0u);
        MEM8(0x9B36A0u) = (uint8_t)(MEM8(0xC59865u) ^ 1u);
    }
    if (other) {
        /* the capture itself (0x1C1D0F) only takes Zack's costume 3: it
         * checks its arguments and the slot's loaded model (0x861E0:
         * 0x5B20B2 + slot * 6, +3 character, +4 costume); both read as his
         * for the call, and nothing else in it depends on them */
        uint32_t m = 0x5B20B2u + slot * 6u;
        uint8_t a0 = MEM8(esp + 4), a1 = MEM8(esp + 8), m3 = MEM8(m + 3), m4 = MEM8(m + 4);
        MEM8(esp + 4) = 0x00; MEM8(esp + 8) = 0x02; MEM8(m + 3) = 0x00; MEM8(m + 4) = 0x02;
        sub_001C1D0F_gen();
        MEM8(esp + 4) = a0; MEM8(esp + 8) = a1; MEM8(m + 3) = m3; MEM8(m + 4) = m4;
    } else
        sub_001C1D0F_gen();
    if (force) MEM8(0x9B36A0u) = (uint8_t)saved;
    if (other && g_doa3_offrt_sets != before) {
        static uint32_t s_shot[4];
        if (s_shot[slot] != key) {
            s_shot[slot] = key;
            fprintf(stderr, "[REFL] frame %u: character %02X costume %02X in slot %u: stage reflection captured (converted costume)\n",
                    g_doa3_frames_presented, ch, costume, slot);
            fflush(stderr);
        }
    }
    costume_glow(slot);
    if (g_doa3_offrt_sets != before && slot < 4 && mode == 5) {
        if (force) {
            static int s_log;
            if (s_log < 32) {
                s_log++;
                fprintf(stderr, "[REFL] frame %u: Survival opponent %u, %s in slot %u (phase %u): stage reflection captured\n",
                        g_doa3_frames_presented, MEM8(0x596ADCu), other ? "a reflective costume" : "Zack costume 3", slot, phase);
                fflush(stderr);
            }
        }
        REFL_DONE(slot) = key;
        REFL_WHEN(slot) = REFL_TICK(slot);
        if (phase == 1) REFL_FIGHT(slot) = key;
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
#else
int doa3_guest_display_size(unsigned *w, unsigned *h) { (void)w; (void)h; return 0; }
uint32_t doa3_aa_resolve_source(void) { return 0; }
#endif

/* CRI server pump, called from the vblank-wait bridge (kernel_bridge.c).
 * On hardware the ADX/Sofdec servers run from the vsync interrupt; 3.0
 * drives them with its server entry points and globals.
 * TODO(3.1): re-derive against this build's CRI library. Until then streamed
 * audio and movies are expected to stall. */
void doa3_pump_cri_servers(void)
{
    static int s_warned = 0;
    if (!s_warned) { s_warned = 1; doa3_port_todo_once("doa3_pump_cri_servers"); }
}

/* Whether the cooperative worker fibers may be given a time slice. 3.0
 * only slices after its intro movie (whose timing was tuned without it) and
 * also requires its two CRI lock words (0x00B24D38, 0x00C0E384) to be clear.
 * 3.1 slices from the start: the CRI setup (0x1C79F0) waits for the file
 * server thread to load the AFS partitions by polling ADXF_GetPtStat in a
 * loop that never yields, which on hardware the scheduler preempts.
 * TODO(3.1): the CRI lock check, with this build's addresses. */
int doa3_workers_may_run(void)
{
    return !g_doa3_in_pump;
}

#if defined(DOA3_XBE_ID_JAPAN)
/* ── XPP (controller) input: host-backed pads ───────────────────────────
 * There is no USB stack behind XAPI's XPP functions, so 3.0 replaces them
 * (reference/recomp_manual_30.c, which has the full reasoning). On 3.1 the
 * XDK code is byte-identical and moved; the game's pad table moved by
 * +0x1569F8 (3.0 -> 3.1 matched in the pad open/poll code 0x9EA60 / 0xA4D40):
 *   pad structs  0x73C6C8 (+0x80 per port; 3.0 0x5E5CD0)
 *   inserted     0x73C6BC   removed 0x73C6C0   (3.0 0x5E5CC8 / 0x5E5CCC)
 *   open mask    0x73C8C8   aggregates 0x73C8D0..0x73C99C (3.0 0x5E5ED0 / ED8)
 * Each pad struct holds two XINPUT_STATEs, at +0x19 and +0x2F; the game asks
 * for +0x2F and its per-frame aggregate builder reads +0x19, so both are
 * written. Before this, no input reached 3.1 at all (START could not skip
 * mv_op.sfd). */
extern unsigned g_doa3_frames_presented;
#define XPP_PAD_BASE   (DOA3_IS_PAL() ? 0x006F7728u : 0x0073C6C8u)
#define XPP_PAD_STRIDE 0x80u
#define XPP_INSERTED   (DOA3_IS_PAL() ? 0x006F771Cu : 0x0073C6BCu)
#define XPP_REMOVED    (DOA3_IS_PAL() ? 0x006F7720u : 0x0073C6C0u)
#define XPP_OPEN_MASK  (DOA3_IS_PAL() ? 0x006F7928u : 0x0073C8C8u)
#define XPP_AGG_LO     (DOA3_IS_PAL() ? 0x006F7930u : 0x0073C8D0u)
#define XPP_AGG_HI     (DOA3_IS_PAL() ? 0x006F79FCu : 0x0073C99Cu)

#include "../rollback_input.h"
#include "../rollback_input_tape.h"

void sub_0021157D(void)   /* XGetDevices(type) -> connected mask, stdcall ret 4 */
{
    extern DWORD xbox_InputHostMask(void);
    uint32_t mask = netplay_filter_pad_mask(doa3_input_mask());
    static int s_n;
    doa3_xpp_set_mask(mask);       /* resets the change baseline, as XAPI does */
    if (!doa3_input_replay_active() && s_n++ < 4) { fprintf(stderr, "[XPP] XGetDevices -> %X\n", mask); fflush(stderr); }
    eax = mask;
    esp += 8;
}

void sub_0021159F(void)   /* XGetDeviceChanges(type, &ins, &rem), stdcall ret 12 */
{
    extern DWORD xbox_InputHostMask(void);
    uint32_t p_ins = MEM32(esp + 8), p_rem = MEM32(esp + 12);
    uint32_t cur = netplay_filter_pad_mask(doa3_input_mask());
    /* Reopen configured local ports so the game refreshes controller type.
     * Network-owned ports retain their forced presence. */
    cur &= ~(doa3_input_reconfigured() & ~netplay_forced_pads());
    uint32_t ins=0,rem=0;
    doa3_xpp_device_changes(cur,&ins,&rem);
    {   uint32_t forced = netplay_forced_pads(), p;
        for (p = 0; p < 4; p++)
            if ((forced & (1u << p)) && MEM32(XPP_PAD_BASE + XPP_PAD_STRIDE * p + 0x78u) == 0)
                ins |= 1u << p;
    }
    if (p_ins) MEM32(p_ins) = ins;     /* both words, every call */
    if (p_rem) MEM32(p_rem) = rem;
    if (!doa3_input_replay_active() && (ins | rem)) { fprintf(stderr, "[XPP] device changes: +%X -%X\n", ins, rem); fflush(stderr); }
    eax = (ins | rem) ? 1u : 0u;
    esp += 16;
}

void doa3_netplay_force_pads(uint32_t mask)
{
    uint32_t p, i;
    for (p = 0; p < 4; p++) {
        uint32_t pad = XPP_PAD_BASE + XPP_PAD_STRIDE * p;
        for (i = 0x00; i < 0x19; i++) MEM8(pad + i) = 0;
        for (i = 0x19; i < 0x45; i++) MEM8(pad + i) = 0;
        for (i = 0x71; i < 0x78; i++) MEM8(pad + i) = 0;
        MEM32(pad + 0x7C) = 0;
        if (mask & (1u << p)) {
            MEM8(pad) = 1;
            MEM32(pad + 0x78) = 0x0AD00001u + p;
        } else {
            MEM32(pad + 0x78) = 0;
        }
    }
    for (i = XPP_AGG_LO; i < XPP_AGG_HI; i++) MEM8(i) = 0;
    MEM32(XPP_OPEN_MASK) = mask;
    MEM32(XPP_INSERTED) = 0;
    MEM32(XPP_REMOVED) = 0;
    doa3_xpp_set_mask(mask);
}

void sub_00211898(void)   /* XInputClose(handle), stdcall ret 4 */
{
    XBOX_VIBRATION off = { 0, 0 };
    uint32_t port = MEM32(esp + 4) - 0x0AD00001u;
    if (port < XBOX_MAX_CONTROLLERS) doa3_input_rumble(port, &off);
    if (!doa3_input_replay_active()) fprintf(stderr, "[XPP] XInputClose(0x%08X)\n", MEM32(esp + 4));
    eax = 0;
    esp += 8;
}

void sub_00211823(void)   /* XInputOpen(type, port, slot, attrs) -> handle, ret 16 */
{
    uint32_t port = MEM32(esp + 8);
    if (!doa3_input_replay_active()) {
        fprintf(stderr, "[XPP] XInputOpen(port %u)\n", port);
        fflush(stderr);
    }
    eax = 0x0AD00001u + port;
    esp += 20;
}

void sub_002118A4(void)   /* XInputGetCapabilities(handle, caps), ret 8 */
{
    uint32_t caps = MEM32(esp + 8);
    uint32_t port = MEM32(esp + 4) - 0x0AD00001u;
    if (caps) {
        int i;
        for (i = 0; i < 0x18; i += 4) MEM32(caps + i) = 0;
        MEM8(caps + 0x18) = 0;
        MEM8(caps) = doa3_input_subtype((int)port);
    }
    eax = 0;
    esp += 12;
}

/* 3.1's XAPI has no XInputPoll. Reading the code: 0x211A96 is
 * XInputGetState(handle, pState) -- cmp [h+0xA3],1 / 0x48F when the device is
 * gone / copies the report from h+0x14 -- and 0x211B07 is
 * XInputSetState(handle, pFeedback) (rumble: stamps the feedback header at
 * +0x40/+0x41 and queues it). The 3.0 port's names for its copies (0x1E70AD
 * "XInputPoll", 0x1E711E "XInputGetState") are one function off, and its
 * input was written from the rumble call. On 3.1 that left the pad state
 * updated only when the game rumbled: in a fight START stayed "held" from
 * the last rumble call, so the pause menu reopened every frame. Serve the
 * pad from GetState and complete rumble requests at once. */
/* Dip switch "Left stick navigates menus" (0.1.5). The menus test only the
 * directional-pad bits of the per-frame aggregate (0x73C8D0 + pad*0x2C: held
 * +0, pressed +8, auto-repeat +0x10), which the builder 0xA4E70 takes from
 * wButtons; the fight reads the sticks separately (+0x1C, with its own
 * thresholds and hysteresis, 0x1EF20). So outside a fight the left stick is
 * folded into wButtons as directional-pad bits and goes through the game's
 * own held/pressed/repeat logic. A fight is left untouched unless the pause
 * menu is up (0x5A27A0 = 1, which also covers the Sparring settings screen).
 * 8-way sectors, an axis switches on at 0x5000 (the fight's stick threshold)
 * and off below 0x3000.
 *
 * 0.1.6: "in a fight" is the fight's own stick reader (0x1EF20, once per
 * player per logic frame) having run in the last few frames. 0.1.5 used the
 * phase byte 0x596A37, but it reads 1 on the menus too (Matt's log: phase 1
 * on mode select), so the menus never got the stick. */
#include "../dip_switches.h"
static volatile unsigned g_fight_stick_frame, g_fight_stick_seen;
void sub_0001EF20_gen(void);
void sub_0001EF20(void)   /* fight stick reader (player in [esp+4]) */
{
    g_fight_stick_frame = g_doa3_frames_presented;
    g_fight_stick_seen = 1;
    sub_0001EF20_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* Dip switch "Random includes alternate costume colors from disc" (0.1.15).
 * 0xCC980 resolves a random character -- the player's Random (char 0xFF) and
 * the CPU's random opponents (Story, Survival, Time Attack...) -- then turns
 * the random costume slot into a costume with 0xCD870(al = char, dl = slot,
 * [esp+4] = alternate). It always passes alternate 0. Character select gets
 * the alternate from the held buttons (0xCD110), limited only by the slot's
 * variant count, byte [ [0x29C790 + char*4] + slot ]. While the picker runs,
 * replace that 0 with a random alternate below the count, taken from the
 * game's own random pool (0x404998, the one the picker uses for the slot) so
 * the choice stays deterministic. Scripted opponents (0xCC760) never pass
 * through here. */
/* Runtime-switched guest addresses for the shared costume, Character Select,
 * Story, win-pose, and DOA2U cloth/CAT subsystems (JAPAN 3.1 vs EUROPE 3.2). */
#define C_CHAR_GROUP      (DOA3_IS_PAL() ? 0x300268u : 0x2FF868u)
#define C_UNLOCK_COSTUMES (DOA3_IS_PAL() ? 0x5A0556u : 0x59FB16u)
#define C_DISC_MAX_SLOTS  (DOA3_IS_PAL() ? 0x29D11Cu : 0x29C70Cu)
#define C_DISC_TOTAL      (DOA3_IS_PAL() ? 0x29D070u : 0x29C660u)
#define C_DISC_VARIANTS   (DOA3_IS_PAL() ? 0x29D1A0u : 0x29C790u)
#define C_DISC_IDS        (DOA3_IS_PAL() ? 0x29D138u : 0x29C728u)
#define C_PREFIX_TABLE    (DOA3_IS_PAL() ? 0x303658u : 0x302C58u)
#define C_SKEL_TABLE      (DOA3_IS_PAL() ? 0x2DB948u : 0x2DAF48u)
#define C_COSTUME_AFS_TBL (DOA3_IS_PAL() ? 0x302040u : 0x301640u)
#define C_TDATA_COUNT     (DOA3_IS_PAL() ? 0x5B3BC4u : 0x5B3174u)
#define C_RAND_POOL       (DOA3_IS_PAL() ? 0x4053F8u : 0x404998u)
#define C_RAND_IDX        (DOA3_IS_PAL() ? 0x4053FDu : 0x40499Du)
#define C_GAME_MODE       (DOA3_IS_PAL() ? 0x5A3298u : 0x5A2858u)
#define C_SUB_MODE        (DOA3_IS_PAL() ? 0x597473u : 0x596A33u)
#define C_FIGHT_REC       (DOA3_IS_PAL() ? 0x59D998u : 0x59CF58u)
#define C_TAG_FLAG        (DOA3_IS_PAL() ? 0xC148DEu : 0xC59866u)
#define C_TEAM_CHARS      (DOA3_IS_PAL() ? 0x59D984u : 0x59CF44u)
#define C_TEAM_COSTUMES   (DOA3_IS_PAL() ? 0x5A3060u : 0x5A2620u)
#define C_SEL_GRID_TBL    (DOA3_IS_PAL() ? 0x29D470u : 0x29CA60u)
#define C_SEL_GRID_ORDER  (DOA3_IS_PAL() ? 0x972710u : 0x9B76B0u)
#define C_COS_LABEL_DESC  (DOA3_IS_PAL() ? 0x29C614u : 0x29BC04u)
#define C_COS_DIGIT_DESC  (DOA3_IS_PAL() ? 0x29C61Cu : 0x29BC0Cu)
#define C_SEL_BTNS        (DOA3_IS_PAL() ? 0x972C6Eu : 0x9B7C0Eu)
#define C_PAD_AGG         (DOA3_IS_PAL() ? 0x6F7930u : 0x73C8D0u)
#define C_CONF_SLOTS      (DOA3_IS_PAL() ? 0x972C60u : 0x9B7C00u)
#define C_CONF_CHARS      (DOA3_IS_PAL() ? 0x589278u : 0x588838u)
#define C_CONF_COS        (DOA3_IS_PAL() ? 0x5A3138u : 0x5A26F8u)
#define C_TEAM_COUNT      (DOA3_IS_PAL() ? 0x972C90u : 0x9B7C30u)
#define C_RAND_FLAGS      (DOA3_IS_PAL() ? 0x5A3330u : 0x5A28F0u)
#define C_POSE_SIDE       (DOA3_IS_PAL() ? 0x5A303Eu : 0x5A25FEu)
#define C_POSE_LAST       (DOA3_IS_PAL() ? 0x96D608u : 0x9B25A8u)
#define C_POSE_MOVE       (DOA3_IS_PAL() ? 0x96D734u : 0x9B26D4u)
#define C_KAS_POSE_TBL    (DOA3_IS_PAL() ? 0x2CCDA8u : 0x2CC3A0u)
#define C_CLOTH_BLKS      (DOA3_IS_PAL() ? 0x4E1198u : 0x4E0758u)
#define C_CLOTH_OBJ_PTR   (DOA3_IS_PAL() ? 0x4E1194u : 0x4E0754u)
#define C_CLOTH_MAT_PTR   (DOA3_IS_PAL() ? 0x56D7DCu : 0x56CD9Cu)
#define C_CLOTH_GRID_TMP  (DOA3_IS_PAL() ? 0x569628u : 0x568BE8u)
#define C_FX_SEL          (DOA3_IS_PAL() ? 0x593A60u : 0x593020u)
#define C_FX_PAUSED       (DOA3_IS_PAL() ? 0x5974E5u : 0x596AA5u)
#define C_FX_OBJS         (DOA3_IS_PAL() ? 0x59D0B0u : 0x59C670u)
#define C_CAM_YAW         (DOA3_IS_PAL() ? 0x596EECu : 0x5964ACu)
#define C_CAM_PITCH       (DOA3_IS_PAL() ? 0x5A1700u : 0x5A0CC0u)
#define C_RAD_SCALE       (DOA3_IS_PAL() ? 0x2518FCu : 0x250F1Cu)
#define C_WORK_MAT        (DOA3_IS_PAL() ? 0xA04290u : 0xA49220u)
#define C_BLEND_SRC       (DOA3_IS_PAL() ? 0x1EB9A8u : 0x1EB068u)
#define C_BLEND_DST       (DOA3_IS_PAL() ? 0x1EB9ACu : 0x1EB06Cu)
#define C_ZACK_INFO       (DOA3_IS_PAL() ? 0x584DCCu : 0x58438Cu)

typedef struct {
    uint32_t side;
    int reroll_mode;
    uint8_t will_roll[5];
    uint32_t next_m;
    uint8_t team_has[0x19];
    uint8_t team_slot[0x19];
    uint8_t team_cos[0x19];
} RandomPickCtx;
static int s_random_pick_depth;
static RandomPickCtx s_rp_ctx;
void sub_000CC980_gen(void);
void sub_000CC980(void)
{
    RandomPickCtx prev_ctx = s_rp_ctx;
    uint32_t side = MEM32(esp + 4) & 1u;
    {
        uint32_t m, sub = MEM8(C_SUB_MODE);
        int n = (int)(int8_t)MEM8(C_TEAM_COUNT + side);
        int reroll = (sub == 2u || sub == 3u || sub == 4u || sub == 5u || sub == 9u || sub == 10u);
        memset(&s_rp_ctx, 0, sizeof s_rp_ctx);
        s_rp_ctx.side = side;
        s_rp_ctx.reroll_mode = reroll;
        if (n > 5) n = 5;
        for (m = 0; (int)m < n; m++) {
            uint32_t k = side * 5u + m;
            uint32_t ch = MEM8(C_CONF_CHARS + k);
            uint32_t rf = MEM8(C_RAND_FLAGS + k);
            if (ch == 0xFFu || (rf != 0u && reroll)) {
                s_rp_ctx.will_roll[m] = 1;
            } else if (ch <= 0x18u && MEM8(C_CONF_SLOTS + k) != 0xFFu && MEM8(C_CONF_COS + k) != 0xFFu) {
                if (!s_rp_ctx.team_has[ch]) {
                    s_rp_ctx.team_has[ch] = 1;
                    s_rp_ctx.team_slot[ch] = MEM8(C_CONF_SLOTS + k);
                    s_rp_ctx.team_cos[ch] = MEM8(C_CONF_COS + k);
                }
            }
        }
    }
    s_random_pick_depth++;
    if (DOA3_IS_PAL()) { extern void eu_sub_000CCA20_gen(void); eu_sub_000CCA20_gen(); }
    else sub_000CC980_gen();
    s_random_pick_depth--;
    s_rp_ctx = prev_ctx;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
int doa3_opt_costume(uint32_t ch, uint32_t slot, uint32_t alt);
int doa3_opt_lookup(uint32_t ch, uint32_t costume, uint32_t *slot, uint32_t *alt);
/* 1.0.4: DOA2U costumes (with doa3_tdata_alloc) */
static uint32_t disc_slot_count(uint32_t ch);
static uint32_t d2_count(uint32_t ch);
static int d2_of_slot(uint32_t ch, uint32_t slot);
static int d2_id(uint32_t ch, int i, uint32_t a);
static int d2_lookup(uint32_t ch, uint32_t id, int *i, uint32_t *a);
static uint32_t d2_random_options(uint32_t ch, int i, uint8_t alts[4]);
static uint32_t random_extra_slots(uint32_t ch);
/* rollback.474: a group's added costume rows are its DOA2U ones, then its
 * DOA3++ ones: row d's place among the DOA3++ ones, or -1; and the disc
 * costume a DOA3++ costume shares its model with (0xFF: none) */
static int pp_row(uint32_t grp, int d);
static uint32_t pp_proxy(uint32_t grp, int r, uint32_t a);
static int pp_hair_row(uint32_t grp, int r);                        /* rollback.479 */
static int pp_hair_disc(uint32_t ch, uint32_t grp, uint32_t slot);  /* rollback.479 */
/* Disc options of costume slot `slot` (0 when it is not an unlocked disc
 * costume slot). */
static uint32_t disc_variants(uint32_t ch, uint32_t slot)
{
    uint32_t grp, have, max, count, tab;
    if (ch > 0x18) return 0;
    grp = MEM8(C_CHAR_GROUP + ch);
    have = doa3_debug_unlock_read8(C_UNLOCK_COSTUMES + grp, MEM8(C_UNLOCK_COSTUMES + grp));
    max = MEM8(C_DISC_MAX_SLOTS + ch);
    count = have < max ? have : max;
    tab = MEM32(C_DISC_VARIANTS + ch * 4);
    return (slot < count && tab) ? MEM8(tab + slot) : 0;
}
/* 1.0.4: slots whose alternates are the same outfit with another hairstyle,
 * not another colour. On the disc only Kasumi's (0x05, all five slots: the
 * alternates share the textures and change the hair objects; Matt checked
 * every other character's alternates as colours). A random pick treats
 * such a slot as one outfit: it never lands in the slot another Kasumi in
 * the fight wears, whichever alternate (rb269: a CPU Kasumi in the
 * player's outfit with a braid). Converted DOA2U hairstyle slots go here. */
static int opt_num_to_slot(uint32_t ch, uint32_t num);
static int slot_alts_are_hairstyles(uint32_t ch, uint32_t slot)
{
    /* Kasumi: the disc slots and her DOA2U ones; Leifang (0x0C): her DOA2U
     * ones (DOA2U makes colours separate costumes; its alternates for both
     * are hairstyles) */
    int d, st, k, num;
    uint32_t grp;
    if (ch > 0x18) return 0;
    d = d2_of_slot(ch, slot);
    grp = MEM8(C_CHAR_GROUP + ch);
    /* rollback.418/419: the order file's doa2 / doa3 lines say, per slot
     * (Matt: '*' = colours, none = hairstyles; Hitomi's 02 with DOA2U 02) */
    if (d >= 0 && pp_row(grp, d) >= 0)   /* rollback.474: 3++ (Kasumi's: hair, as her disc slots); rollback.479: Matt's marks */
        return ch == 0x05 || pp_hair_row(grp, pp_row(grp, d));
    if (d < 0 && pp_hair_disc(ch, grp, slot)) return 1;   /* rollback.479: a disc slot with a 3++ hairstyle alternate */
    if (d >= 0) { if ((st = doa2u_d2_style((int)grp, d)) > 0) return st == 2; }
    else
        for (k = 0; (st = doa2u_d3_style((int)grp, k, &num)) >= 0; k++)
            if (opt_num_to_slot(ch, (uint32_t)num) == (int)slot) return st == 2;
    return ch == 0x05 || (ch == 0x0C && d >= 0);
}
/* The disc costume slot of character ch that costume id `costume` belongs to
 * (0x29C728, grouped by 0x29C790), or -1 (a storage costume, 0x40+). */
static int disc_slot_of(uint32_t ch, uint32_t costume)
{
    uint32_t max, total, vt, ct, sl, a, base = 0;
    if (ch > 0x18 || costume >= 0x40) return -1;
    max = MEM8(C_DISC_MAX_SLOTS + ch); total = MEM8(C_DISC_TOTAL + ch);
    vt = MEM32(C_DISC_VARIANTS + ch * 4); ct = MEM32(C_DISC_IDS + ch * 4);
    if (!vt || !ct) return -1;
    for (sl = 0; sl < max; sl++) {
        uint32_t v = MEM8(vt + sl);
        for (a = 0; a < v && base + a < total; a++)
            if (MEM8(ct + base + a) == costume) return (int)sl;
        base += v;
    }
    return -1;
}
/* 1.0.4: the costume slot of a disc, DOA2U/3++, or storage costume id, or -1. */
static int costume_slot_of(uint32_t ch, uint32_t costume)
{
    int i; uint32_t sl, a;
    if (ch > 0x18u || costume == 0xFFu) return -1;
    if (costume < 0x40u) return disc_slot_of(ch, costume);
    if (d2_lookup(ch, costume, &i, &a)) return (int)(disc_slot_count(ch) + (uint32_t)i);
    if (doa3_opt_lookup(ch, costume, &sl, &a)) return (int)sl;
    {
        uint32_t grp = MEM8(C_CHAR_GROUP + ch), n = costume - 0x40u;
        if (n < MEM8(C_TDATA_COUNT + grp)) return (int)(disc_slot_count(ch) + n);
    }
    return -1;
}
/* Another fighter of character ch in the fight already wears slot `slot` of
 * a hairstyle slot: both sides' records (0x59CF58 + side*0x68: +1
 * character, +2 costume) and, in a tag fight, both teams' members
 * (0x59CF44 / 0x5A2620 + side*5 + member). `humans_only` limits it to the
 * human sides, as the CPU opponent's own check does. */
static int hairstyle_clash(uint32_t ch, uint32_t slot, int humans_only)
{
    uint32_t p, m;
    if (!slot_alts_are_hairstyles(ch, slot)) return 0;
    for (p = 0; p < 2; p++) {
        if (humans_only && MEM8(C_FIGHT_REC + p * 0x68) != 1) continue;
        if (MEM8(C_FIGHT_REC + 1 + p * 0x68) == ch && costume_slot_of(ch, MEM8(C_FIGHT_REC + 2 + p * 0x68)) == (int)slot) return 1;
        if (MEM8(C_TAG_FLAG))
            for (m = 0; m < 2; m++)
                if (MEM8(C_TEAM_CHARS + p * 5 + m) == ch && costume_slot_of(ch, MEM8(C_TEAM_COSTUMES + p * 5 + m)) == (int)slot) return 1;
    }
    return 0;
}
/* 0.1.26: the options a random pick can choose for a disc costume slot --
 * option 0, the other disc options 1..v-1 when the colour switch is on, and
 * the storage options (x/y/l files, options 1-3) on buttons the disc
 * costume leaves free when the storage switch is on (0.2.1: each switch on
 * its own; the storage options no longer need the colour switch).
 * Fills alts[] and returns how many. */
static uint32_t random_option_set(uint32_t ch, uint32_t slot, uint32_t v, uint8_t alts[8])
{
    uint32_t n = 0, a, disc = dip_get(DIP_RANDOM_ALT_COSTUMES) ? v : (v ? 1 : 0);
    for (a = 0; a < disc && n < 8; a++) alts[n++] = (uint8_t)a;
    if (ch <= 0x18 && dip_get(DIP_RANDOM_HDD_COSTUMES))
        for (a = v; a <= 3 && n < 8; a++)
            if (doa3_opt_costume(ch, slot, a) >= 0) alts[n++] = (uint8_t)a;
    return n;
}
static int rp_resolve_costume(uint32_t ch, uint32_t slot, uint32_t alt)
{
    uint32_t count = disc_slot_count(ch);
    if (ch > 0x18u) return -1;
    if (slot < count) {
        uint32_t v = disc_variants(ch, slot);
        if (alt >= v) return doa3_opt_costume(ch, slot, alt);
        {
            uint32_t vt = MEM32(C_DISC_VARIANTS + ch * 4);
            uint32_t ct = MEM32(C_DISC_IDS + ch * 4);
            uint32_t total = MEM8(C_DISC_TOTAL + ch), s, base = 0;
            if (!vt || !ct) return -1;
            for (s = 0; s < slot; s++) base += MEM8(vt + s);
            if (base + alt >= total) return -1;
            return (int)MEM8(ct + base + alt);
        }
    }
    {
        int d = d2_of_slot(ch, slot);
        if (d >= 0) return d2_id(ch, d, alt);
    }
    if (alt == 0u && slot - count < MEM8(C_TDATA_COUNT + MEM8(C_CHAR_GROUP + ch))) {
        uint32_t id = 0x40u + (slot - count);
        return id < 0xFFu ? (int)id : -1;
    }
    return -1;
}
static uint32_t rp_slot_options(uint32_t ch, uint32_t slot, uint8_t alts[8])
{
    uint32_t count = disc_slot_count(ch);
    if (ch > 0x18u) return 0;
    if (slot < count) {
        uint32_t v = disc_variants(ch, slot);
        return random_option_set(ch, slot, v, alts);
    }
    {
        int d = d2_of_slot(ch, slot);
        if (d >= 0) {
            uint8_t d_alts[4];
            uint32_t n = d2_random_options(ch, d, d_alts), i;
            for (i = 0; i < n; i++) alts[i] = d_alts[i];
            return n;
        }
    }
    if (slot - count < MEM8(C_TDATA_COUNT + MEM8(C_CHAR_GROUP + ch))) {
        alts[0] = 0;
        return 1;
    }
    return 0;
}
static int rp_other_side_clash(uint32_t side, uint32_t ch, uint32_t slot, uint32_t cos, int reroll_mode)
{
    uint32_t other = (side & 1u) ^ 1u, m;
    int hair_or_noshr = slot_alts_are_hairstyles(ch, slot) || !dip_get(DIP_SHARED_COSTUMES);
    for (m = 0; m < 5u; m++) {
        uint32_t k = other * 5u + m;
        uint32_t ocos;
        if ((side & 1u) == 0u && reroll_mode && MEM8(C_RAND_FLAGS + k) != 0u) continue;
        if (MEM8(C_CONF_SLOTS + k) == 0xFFu || MEM8(C_CONF_CHARS + k) != ch) continue;
        ocos = MEM8(C_CONF_COS + k);
        if (ocos == 0xFFu) continue;
        if (ocos == cos) return 1;
        if (hair_or_noshr) {
            int oslot = costume_slot_of(ch, ocos);
            if (oslot < 0) oslot = (int)MEM8(C_CONF_SLOTS + k);
            if (oslot == (int)slot) return 1;
        }
    }
    return 0;
}
void sub_000CD870_gen(void);
void sub_000CD870(void)
{
    static int s_costume_log_n;
    {   /* 0.1.23: an option past the disc ones that a storage file provides */
        uint32_t ch = eax & 0xFF, slot = edx & 0xFF, alt = MEM8(esp + 4);
        uint32_t v = disc_variants(ch, slot);
        if (alt && alt >= v) {   /* 1.0.4: v is 0 for a DOA2U costume */
            int id = doa3_opt_costume(ch, slot, alt);
            if (id >= 0) {
                eax = (eax & ~0xFFu) | (uint32_t)id;
                esp += 4;
                return;
            }
        }
    }
    /* Random pick resolution inside CharSelectResolveRandom (0xCC980 / EU 0xCCA20):
     * - In Team Battle (sub mode 10), duplicate picks of a character on the same
     *   team must share the exact same costume slot and option.
     * - Across opposing teams (Team Battle, Tag, Versus), avoid picking the same
     *   costume (or same outfit slot unless DIP_SHARED_COSTUMES allows a distinct
     *   colour alternate on a non-hairstyle slot).
     * - Includes DOA2U/3++ slots (always), TDATA storage slots/options (with
     *   DIP_RANDOM_HDD_COSTUMES), and colour/hair alternates (with
     *   DIP_RANDOM_ALT_COSTUMES), using only DOA3's guest RNG pool for rollback
     *   determinism. Keeps C_CONF_SLOTS in sync with the chosen slot. */
    if (s_random_pick_depth > 0 && MEM8(esp + 4) == 0 && (eax & 0xFFu) <= 0x18u) {
        uint32_t ch = eax & 0xFFu;
        uint32_t side = s_rp_ctx.side;
        uint32_t cur_m = 5u;
        while (s_rp_ctx.next_m < 5u) {
            uint32_t m = s_rp_ctx.next_m++;
            if (s_rp_ctx.will_roll[m]) { cur_m = m; break; }
        }
        if (MEM8(C_SUB_MODE) == 10u && s_rp_ctx.team_has[ch]) {
            uint32_t same_slot = s_rp_ctx.team_slot[ch];
            uint32_t same_cos = s_rp_ctx.team_cos[ch];
            if (cur_m < 5u) MEM8(C_CONF_SLOTS + side * 5u + cur_m) = (uint8_t)same_slot;
            if (s_costume_log_n < 200) {
                s_costume_log_n++;
                fprintf(stderr, "[COSTUME] frame %u: map character %02X slot %u -> costume %02X (random pick, team match, mode %u/%u)\n",
                        g_doa3_frames_presented, ch, same_slot, same_cos, MEM8(C_GAME_MODE), MEM8(C_SUB_MODE));
                fflush(stderr);
            }
            eax = (eax & ~0xFFu) | same_cos;
            esp += 4;
            if (g_fib_slice_due) xbox_fiber_timeslice();
            return;
        }
        {
            uint32_t count = disc_slot_count(ch);
            uint32_t extra = random_extra_slots(ch);
            uint32_t all;
            if (count + extra > 99u) extra = count < 99u ? 99u - count : 0u;
            all = count + extra;
            if (all > 0u && all < 0xFFu) {
                uint32_t pool = MEM32(C_RAND_POOL);
                uint32_t idx = MEM8(C_RAND_IDX);
                uint32_t start_slot, k;
                int found = 0, have_fallback = 0;
                uint32_t best_slot = 0, best_alt = 0, best_cos = 0;
                uint32_t fb_slot = 0, fb_alt = 0, fb_cos = 0;
                if (extra > 0u) {
                    uint32_t r = (pool ? MEM8(pool + ((idx + 0x55u + side * 17u + cur_m * 31u) & 0xFFu)) : 0u)
                                 + cur_m * 53u + side * 19u + ch;
                    start_slot = r % all;
                } else {
                    start_slot = (edx & 0xFFu) % all;
                }
                for (k = 0; k < all && !found; k++) {
                    uint32_t sl = (start_slot + k) % all;
                    uint8_t alts[8];
                    uint32_t nalts = rp_slot_options(ch, sl, alts);
                    uint32_t a0, ai;
                    if (!nalts) continue;
                    a0 = ((pool ? MEM8(pool + ((idx + side * 11u + cur_m * 23u) & 0xFFu)) : 0u)
                          + sl * 7u + ch * 3u) % nalts;
                    for (ai = 0; ai < nalts; ai++) {
                        uint32_t alt = alts[(a0 + ai) % nalts];
                        int cid = rp_resolve_costume(ch, sl, alt);
                        if (cid < 0 || cid >= 0xFF) continue;
                        if (!have_fallback) {
                            have_fallback = 1;
                            fb_slot = sl; fb_alt = alt; fb_cos = (uint32_t)cid;
                        }
                        if (!rp_other_side_clash(side, ch, sl, (uint32_t)cid, s_rp_ctx.reroll_mode)) {
                            found = 1;
                            best_slot = sl; best_alt = alt; best_cos = (uint32_t)cid;
                            break;
                        }
                    }
                }
                if (!found && have_fallback) {
                    best_slot = fb_slot; best_alt = fb_alt; best_cos = fb_cos;
                    found = 1;
                }
                if (found) {
                    if (cur_m < 5u) MEM8(C_CONF_SLOTS + side * 5u + cur_m) = (uint8_t)best_slot;
                    if (!s_rp_ctx.team_has[ch]) {
                        s_rp_ctx.team_has[ch] = 1;
                        s_rp_ctx.team_slot[ch] = (uint8_t)best_slot;
                        s_rp_ctx.team_cos[ch] = (uint8_t)best_cos;
                    }
                    if (extra > 0u) {
                        static int s_log_hdd;
                        if (s_log_hdd < 16) {
                            s_log_hdd++;
                            fprintf(stderr, "[RANDHDD] character %02X: slot %u of %u (%u unlocked + %u DOA2U/storage)%s\n",
                                    ch, best_slot, all, count, extra,
                                    best_slot < count ? "" : (int)(best_slot - count) < (int)d2_count(ch) ? " -> DOA2U costume" : " -> storage costume");
                            fflush(stderr);
                        }
                    }
                    if (best_alt > 0u) {
                        static int s_log_alt;
                        if (s_log_alt < 16) {
                            s_log_alt++;
                            fprintf(stderr, "[RANDALT] character %02X costume slot %u: option %u -> costume %02X\n",
                                    ch, best_slot, best_alt, best_cos);
                            fflush(stderr);
                        }
                    }
                    if (s_costume_log_n < 200) {
                        s_costume_log_n++;
                        fprintf(stderr, "[COSTUME] frame %u: map character %02X slot %u alternate %u -> costume %02X (random pick, mode %u/%u)\n",
                                g_doa3_frames_presented, ch, best_slot, best_alt, best_cos, MEM8(C_GAME_MODE), MEM8(C_SUB_MODE));
                        fflush(stderr);
                    }
                    eax = (eax & ~0xFFu) | best_cos;
                    esp += 4;
                    if (g_fib_slice_due) xbox_fiber_timeslice();
                    return;
                }
            }
        }
    }
    {   /* 0.1.16 diagnostic: every slot+alternate -> costume mapping, with
         * whether the random picker made it, and what the fighters end up
         * wearing (logged when it changes, from the input hook). */
        uint32_t ch = eax & 0xFF, slot = edx & 0xFF, alt = MEM8(esp + 4);
        if (DOA3_IS_PAL()) { extern void eu_sub_000CD910_gen(void); eu_sub_000CD910_gen(); }
        else sub_000CD870_gen();
        if (s_costume_log_n < 200) {
            s_costume_log_n++;
            fprintf(stderr, "[COSTUME] frame %u: map character %02X slot %u alternate %u -> costume %02X (%s, mode %u/%u)\n",
                    g_doa3_frames_presented, ch, slot, alt, eax & 0xFF,
                    s_random_pick_depth > 0 ? "random pick" : "other", MEM8(C_GAME_MODE), MEM8(C_SUB_MODE));
            fflush(stderr);
        }
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* 0.1.17: CPU opponents in Survival and Time Attack. Their costume comes
 * from 0x76B30(character in [esp+4]) -> eax, not from the random picker:
 *   game mode 0x5A2858 == 2 (Story): the Story table 0x5B1454[fight] (the
 *     Fight 3/6 easter eggs that follow the player's outfit) -- untouched;
 *   == 3 or 5 (Time Attack, Survival): costume 1, or costume 2 when the
 *     player has the same character in costume 1 (mirror rule, via 0xCD900);
 *   otherwise costume 1.
 * With the dip switch on, for modes 3 and 5 pick a random unlocked costume
 * (slot < min(0x59FB16[0x2FF868[c]], 0x29C70C[c])) and a random colour of it
 * (alternate < 0x29C790[c][slot]), mapped as 0xCD870 does:
 * 0x29C728[c][sum of earlier slots' counts + alternate]. A pick that equals a
 * human player's character and costume is dropped for the game's own. The
 * game asks more than once while setting up one fight, so the answer for a
 * character is kept for 120 frames. Random bytes come from the game's pool
 * 0x404998 stirred by a call counter, never the host. */
void sub_00076B30_gen(void);
void sub_00076B30(void)
{
    uint32_t ch = MEM8(esp + 4), mode = MEM8(C_GAME_MODE);
    /* One entry per character: a tag fight asks for two opponents. */
    static uint32_t s_cache_frame[0x19], s_cache_costume[0x19], s_cache_valid[0x19], s_stir;
    static uint32_t s_fight_no, s_last_ask, s_asked, s_pick_fight[0x19];
    if (DOA3_IS_PAL()) { extern void eu_sub_000769B0_gen(void); eu_sub_000769B0_gen(); }
    else sub_00076B30_gen();
    if (mode == 3 && ch <= 0x18) {
        if (!s_asked || g_doa3_frames_presented - s_last_ask >= 120u) s_fight_no++;
        s_asked = 1;
        s_last_ask = g_doa3_frames_presented;
        if (s_cache_valid[ch] && s_pick_fight[ch] + 1 == s_fight_no &&
            (dip_get(DIP_RANDOM_ALT_COSTUMES) || dip_get(DIP_RANDOM_HDD_COSTUMES))) {
            /* the Continue: renew the pick for this fight */
            s_pick_fight[ch] = s_fight_no;
            s_cache_frame[ch] = g_doa3_frames_presented;
            {   static int s_log;
                if (s_log < 16) {
                    s_log++;
                    fprintf(stderr, "[RANDALT] CPU opponent character %02X (Time Attack): fight again after CONTINUE?, keeps costume %02X\n",
                            ch, s_cache_costume[ch]);
                    fflush(stderr);
                }
            }
        }
    }
    if ((dip_get(DIP_RANDOM_ALT_COSTUMES) || dip_get(DIP_RANDOM_HDD_COSTUMES)) &&
        (mode == 3 || mode == 5) && ch <= 0x18) {
        uint32_t grp = MEM8(C_CHAR_GROUP + ch), have = MEM8(C_UNLOCK_COSTUMES + grp), max = MEM8(C_DISC_MAX_SLOTS + ch);
        uint32_t count = have < max ? have : max, total = MEM8(C_DISC_TOTAL + ch);
        uint32_t vt = MEM32(C_DISC_VARIANTS + ch * 4), ct = MEM32(C_DISC_IDS + ch * 4);
        if (s_cache_valid[ch] && g_doa3_frames_presented - s_cache_frame[ch] < 120u) {
            eax = (eax & ~0xFFu) | s_cache_costume[ch];
        } else if (count && vt && ct) {
            int tries;
            uint32_t extra = random_extra_slots(ch);
            if (count + extra > 99) extra = count < 99 ? 99 - count : 0;   /* the list's 99 */
            for (tries = 0; tries < 4; tries++) {
                uint32_t pool = MEM32(C_RAND_POOL), base = 0, i, slot, alt, idx, costume, p;
                uint32_t r = (pool ? MEM8(pool + ((MEM8(C_RAND_IDX) + s_stir) & 0xFF)) : 0) +
                             s_stir * 97u + ch * 13u;
                s_stir++;
                slot = r % (count + extra);
                if (slot >= count && d2_of_slot(ch, slot) >= 0) {
                    uint8_t alts[4];
                    int d = d2_of_slot(ch, slot);
                    uint32_t nalts = d2_random_options(ch, d, alts);
                    alt = nalts ? alts[(r / (count + extra)) % nalts] : 0;
                    if (d2_id(ch, d, alt) < 0) continue;
                    costume = (uint32_t)d2_id(ch, d, alt);
                } else if (slot >= count) {
                    alt = 0;
                    costume = 0x40 + (slot - count);
                } else {
                    uint8_t alts[8];
                    uint32_t v = MEM8(vt + slot), nalts = random_option_set(ch, slot, v, alts);
                    alt = nalts ? alts[(r / count) % nalts] : 0;
                    if (alt >= v && v) {
                        int sid = doa3_opt_costume(ch, slot, alt);   /* storage option */
                        if (sid < 0) continue;
                        costume = (uint32_t)sid;
                    } else {
                        for (i = 0; i < slot; i++) base += MEM8(vt + i);
                        idx = base + alt;
                        if (idx >= total) continue;
                        costume = MEM8(ct + idx);
                    }
                }
                for (p = 0; p < 2; p++)
                    if (MEM8(C_FIGHT_REC + p * 0x68) == 1 && MEM8(C_FIGHT_REC + 1 + p * 0x68) == ch &&
                        MEM8(C_FIGHT_REC + 2 + p * 0x68) == costume) break;
                if (p < 2) continue;   /* mirror match in the same outfit */
                if (hairstyle_clash(ch, slot, 1)) continue;   /* 1.0.4: the same outfit, other hair */
                if (MEM8(C_TAG_FLAG)) {
                    uint32_t m, clash = 0;
                    for (p = 0; p < 2 && !clash; p++) {
                        if (MEM8(C_FIGHT_REC + p * 0x68) != 1) continue;
                        for (m = 0; m < 2; m++)
                            if (MEM8(C_TEAM_CHARS + p * 5 + m) == ch &&
                                MEM8(C_TEAM_COSTUMES + p * 5 + m) == costume) { clash = 1; break; }
                    }
                    if (clash) continue;
                }
                {   static int s_log;
                    if (s_log < 32) {
                        s_log++;
                        fprintf(stderr, "[RANDALT] CPU opponent character %02X (mode %u): costume slot %u alternate %u -> %02X (game chose %02X)\n",
                                ch, mode, slot, alt, costume, eax & 0xFF);
                        fflush(stderr);
                    }
                }
                eax = (eax & ~0xFFu) | costume;
                break;
            }
            s_cache_valid[ch] = 1; s_cache_frame[ch] = g_doa3_frames_presented; s_cache_costume[ch] = eax & 0xFF;
            s_pick_fight[ch] = s_fight_no;
        }
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* Costume list scrolls past nine (0.1.19; a dip switch until 0.1.30, now
 * always on -- a player of the original sees no difference).
 * 0xCD7C0(al = character) -> the number of costume buttons: the unlocked
 * disc costumes (min(0x59FB16[0x2FF868[c]], 0x29C70C[c])) plus the storage
 * costumes (0x5B3174[group]) that fit in nine, min(storage, 9 - 0x29C70C[c]).
 * Character Select's cursor (0xCCB80) wraps within that count and the draw
 * (0xD18A0) puts one button per costume, 20 units apart, labelled "COS."
 * (sprite descriptor 0x29BC04) plus one digit (0x29BC0C: sprite 0x2E6 + the
 * digit, 10 px wide, at x 82), all through 0x6DF00.
 * In the port:
 *   - the count includes every storage costume, so the cursor reaches them;
 *   - during the draw only, the count is capped at nine, and each player's
 *     selected slot is shown relative to a scroll window that follows the
 *     cursor (the real slot is put back right after);
 *   - the label of row r becomes window + r + 1, with a tens digit (and
 *     "COS." 3 px further left) from 10 up.
 * The buttons themselves never move. */
static int s_cc_in_draw, s_cc_cur = -1, s_cc_ncalls;
static int s_cc_order[4], s_cc_norder, s_cc_off[4];
static uint32_t cc_full_count(uint32_t ch)
{
    uint32_t max, grp, have;
    if (ch > 0x18) return 0;
    max = MEM8(C_DISC_MAX_SLOTS + ch);
    grp = MEM8(C_CHAR_GROUP + ch);
    have = doa3_debug_unlock_read8(C_UNLOCK_COSTUMES + grp, MEM8(C_UNLOCK_COSTUMES + grp));
    {   /* 0.1.22: labels stay two digits -- the list ends at COS.99 and
         * wraps to COS.1 even if more storage costumes exist. */
        uint32_t n = (have > max ? max : have) + MEM8(C_TDATA_COUNT + grp);
        return n > 99 ? 99 : n;
    }
}
void sub_000CD7C0_gen(void);
void sub_000CD7C0(void)
{
    uint32_t ch = eax & 0xFF;
    if (DOA3_IS_PAL()) { extern void eu_sub_000CD860_gen(void); eu_sub_000CD860_gen(); }
    else sub_000CD7C0_gen();
    if (ch <= 0x18) {   /* always on since 0.1.30 */
        uint32_t full = cc_full_count(ch);
        if (s_cc_in_draw) {
            /* The draw asks once per drawn player, in its loop order. */
            s_cc_cur = s_cc_ncalls < s_cc_norder ? s_cc_order[s_cc_ncalls] : -1;
            s_cc_ncalls++;
            if (full > 9) full = 9;
        }
        if (full > (eax & 0xFF) || s_cc_in_draw) eax = (eax & ~0xFFu) | (full & 0xFF);
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_000D18A0_gen(void);
void sub_000D18A0(void)
{
    uint32_t base = edx, p;
    uint32_t saved_addr[4];
    uint8_t saved_val[4];
    int nsaved = 0;
        s_cc_norder = 0;
    for (p = 0; p < 4; p++) {
        uint32_t S = base + 0x10 + p * 0x38, idx, ch, full, sel, addr;
        int off;
        if (!MEM8(S + 0x13) || MEM32(S + 0x34) != 1) continue;
        s_cc_order[s_cc_norder++] = (int)p;
        idx = MEM8(S + 0x16);
        ch = MEM8(C_SEL_GRID_TBL + MEM8(C_SEL_GRID_ORDER + idx) * 10);
        full = cc_full_count(ch);
        addr = S + (uint32_t)(int32_t)(int8_t)idx;
        sel = MEM8(addr);
        off = s_cc_off[p];
        if (full <= 9) off = 0;
        else {
            if ((int)sel < off) off = (int)sel;
            if ((int)sel > off + 8) off = (int)sel - 8;
            if (off > (int)full - 9) off = (int)full - 9;
            if (off < 0) off = 0;
        }
        s_cc_off[p] = off;
        if (off) {
            saved_addr[nsaved] = addr; saved_val[nsaved] = (uint8_t)sel; nsaved++;
            MEM8(addr) = (uint8_t)(sel - off);
        }
    }
    s_cc_in_draw = 1; s_cc_ncalls = 0; s_cc_cur = -1;
    if (DOA3_IS_PAL()) { extern void eu_sub_000D1880_gen(void); eu_sub_000D1880_gen(); }
    else sub_000D18A0_gen();
    s_cc_in_draw = 0; s_cc_cur = -1;
    while (nsaved-- > 0) MEM8(saved_addr[nsaved]) = saved_val[nsaved];
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_0006DF00_gen(void);
static void call_0006DF00_gen(void)
{
    if (DOA3_IS_PAL()) { extern void eu_sub_0006DCA0_gen(void); eu_sub_0006DCA0_gen(); }
    else sub_0006DF00_gen();
}
void sub_0006DF00(void)
{
    uint32_t lbl_desc = C_COS_LABEL_DESC, dig_desc = C_COS_DIGIT_DESC;
    if (s_cc_in_draw && s_cc_cur >= 0 && (eax == lbl_desc || eax == dig_desc)) {
        int off = s_cc_off[s_cc_cur];
        int label = eax == lbl_desc ? off + (int)edi + 1 : off + (int)edi;
        uint32_t desc = eax, pos = MEM32(desc + 4);
        if (desc == lbl_desc) {
            if (label >= 10) MEM32(desc + 4) = (pos & ~0xFFFu) | (((pos & 0xFFFu) - 3) & 0xFFFu);
            call_0006DF00_gen();
            MEM32(desc + 4) = pos;
        } else {
            uint32_t id = MEM32(desc), digit0 = id - ((uint32_t)edi % 10u);
            uint32_t sv_eax = eax, sv_edx = edx, sv_ecx = ecx;
            if (label < 10) {
                MEM32(desc) = digit0 + (uint32_t)label;
                call_0006DF00_gen();
            } else {
                uint32_t x = (pos & 0xFFFu) - 3;
                uint32_t a0 = MEM32(esp + 4);
                MEM32(desc) = digit0 + (uint32_t)(label / 10 % 10);
                MEM32(desc + 4) = (pos & ~0xFFFu) | (x & 0xFFFu);
                call_0006DF00_gen();
                eax = sv_eax; edx = sv_edx; ecx = sv_ecx;
                PUSH32(esp, a0);
                PUSH32(esp, 0);
                MEM32(desc) = digit0 + (uint32_t)(label % 10);
                MEM32(desc + 4) = (pos & ~0xFFFu) | ((x + 10) & 0xFFFu);
                call_0006DF00_gen();
                esp += 4;
                MEM32(desc + 4) = pos;
            }
            MEM32(desc) = id;
        }
    } else {
        call_0006DF00_gen();
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* Storage costume capacity (0.1.20). At boot (0x87420 -> 0x86AD0) the game
 * scans T:\<prefix>??.* for each of the 19 character groups (prefix table
 * 0x302C58: "zac", "tin", ... "gok"), reads the two characters after the
 * prefix as a hex number ("%2X", so kas14 is costume 0x14) and pairs .xpr
 * with .cat. Original limits:
 *   - name table 0x5B2140, 16 bytes per file, counter 0x5B212C capped at
 *     0x100 files in total (128 pairs) -- the "100";
 *   - per group, a working list of 7 numbers (0x5B3148, 6 bytes each:
 *     number, xpr file, cat file) and 7 slots in the pair table 0x5B1E58
 *     (19 groups x 7 x {cat|0x8000, xpr|0x8000}), count in 0x5B3174[group].
 * A storage costume is costume 0x40 + n, read back as pair table
 * [group*7 + n] by 0x840D0 and 0x86060, file names via 0x85C40.
 * The scan and those readers now use the variables below. They start at the
 * original addresses and limits, and doa3_tdata_alloc() (start of the scan)
 * moves them to larger tables in guest memory: 2048 files and 99 costumes per
 * character (0.1.21; costumes 0x40-0xA2 -- no code reads the costume byte as
 * signed, the readers test it with an unsigned < 0x40). If the allocation
 * fails the originals stay. */
uint32_t g_tdata_names = 0x5B2140u, g_tdata_pairs = 0x5B1E58u, g_tdata_tmp = 0x5B3148u;
uint32_t g_tdata_cap = 7, g_tdata_max_files = 0x100, g_tdata_pair_dwords = 0x85;
#define TDATA_GROUPS    19u
/* Matt: at most 99 numbered costumes per character (the list ends at COS.99).
 * 1.0.4: a character's row of the pair table also holds the DOA2U costumes
 * and the alternates of both, so it now has room for every id up to 0xFE. */
#define TDATA_CAP       0xBFu
#define TDATA_MAX_FILES 4096u
#define TDATA_D2_NAMES  2048u  /* 1.0.4: the last 2048 names are DOA2U's */
/* 1.0.4: DOA2 Ultimate costumes (doa2u_costumes.c), served from memory.
 * They are a character's first numbered "storage" costumes -- costumes
 * 0x40 + i, the slots right after the disc ones -- so the select list,
 * the loaders (0x840D0, 0x86060) and the random picks already handle them;
 * the storage costumes follow them. Their X / Y / L alternates are pairs
 * after the numbered ones, like the storage options. Unlike storage
 * costumes they count as disc costumes for the random picks (their base
 * costume always, the alternates with the colour switch), and they are off
 * in netplay sessions for now (T: is the session copy).
 * Names: index s_d2_name[grp][i][a] in the name table, 0xFFFF for none. */
static uint16_t s_d2_name[DOA2U_GROUPS][DOA2U_PER_GRP][4][2];
static uint8_t s_d2_pair[DOA2U_GROUPS][DOA2U_PER_GRP][4];   /* pair index, 0xFF none */
static uint8_t s_d2_n[DOA2U_GROUPS];   /* costumes in the pair table now */
static uint8_t s_d2u_rows[DOA2U_GROUPS];   /* rollback.474: rows before the DOA3++ ones */
static uint8_t s_pp_proxy[DOA2U_GROUPS][DOA2U_PER_GRP][4];
static uint8_t s_pp_nosword[DOA2U_GROUPS][DOA2U_PER_GRP][4];   /* 2.0.1.18: doa3pp_cos_no_sword */
static uint8_t s_pp_hair[DOA2U_GROUPS][DOA2U_PER_GRP];   /* rollback.479: a new row's alternates are hairstyles */
static struct { uint8_t grp, num; } s_pp_hair_disc[16];  /* rollback.479: disc slots (by first id) likewise */
static int s_pp_nhair_disc;
static int opt_num_to_slot(uint32_t ch, uint32_t num);
static int pp_hair_row(uint32_t grp, int r)
{
    return grp < DOA2U_GROUPS && r >= 0 && r < DOA2U_PER_GRP && s_pp_hair[grp][r];
}
static int pp_hair_disc(uint32_t ch, uint32_t grp, uint32_t slot)
{
    int i;
    for (i = 0; i < s_pp_nhair_disc; i++)
        if (s_pp_hair_disc[i].grp == grp && opt_num_to_slot(ch, s_pp_hair_disc[i].num) == (int)slot) return 1;
    return 0;
}
static int pp_row(uint32_t grp, int d)
{
    return grp < DOA2U_GROUPS && d >= (int)s_d2u_rows[grp] ? d - (int)s_d2u_rows[grp] : -1;
}
static uint32_t pp_proxy(uint32_t grp, int r, uint32_t a)
{
    return grp < DOA2U_GROUPS && r >= 0 && r < DOA2U_PER_GRP && a < 4 ? s_pp_proxy[grp][r][a] : 0xFF;
}
extern int xbox_path_title_redirect_on(void);
extern int xbox_path_netplay_profile(void);
/* Netplay: off until every player can be checked to have them (both the
 * rollback profile and the older session's T: copy). rollback.401: on in a
 * netplay session (and its replay, and its spectators) whose players all
 * had them imported (the lobby's check, netboot_doa2u). */
static int d2_allowed(void)
{
    extern int netboot_doa2u(void);
    if (xbox_path_title_redirect_on()) return 0;
    if (!xbox_path_netplay_profile()) return doa2u_costumes_enabled();
    if (!netboot_doa2u()) return 0;
    if (!doa2u_imported()) {
        static int s_told;
        if (!s_told++) {
            fprintf(stderr, "[DOA2U] netplay: the session uses the DOA2U costumes, but they are not imported here\n");
            fflush(stderr);
        }
        return 0;
    }
    return 1;
}
/* The DOA3 executable's skeleton table: 0x110 bytes per model, rows of
 * (x, y, z, 0), each bone's origin in its parent's frame. Its order is not
 * the character numbers'; this map is from matching it against the
 * character skeletons (-1: none found). */
static const int8_t k_skel_model[0x19] = {
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x14, 0x0A, 0x0B,
    0x0C, 0x0D, -1, -1, 0x0E, 0x0F, 0x10, 0x11, -1, -1, 0x12, 0x13,
};
/* What converting group g's DOA2U costumes takes from DOA3 (doa2u_costumes.h). */
static void d2_group_ref(uint32_t g, D2GroupRef *r)
{
    uint32_t ch, row, k;
    memset(r, 0, sizeof *r);
    for (ch = 0; ch <= 0x18 && MEM8(C_CHAR_GROUP + ch) != g; ch++) {}
    if (ch > 0x18 || k_skel_model[ch] < 0) return;
    for (row = 0; row < 17; row++)   /* rows 15, 16: the eyes (rb326) */
        for (k = 0; k < 3; k++) {
            uint32_t bits = MEM32(C_SKEL_TABLE + (uint32_t)k_skel_model[ch] * 0x110 + row * 16 + k * 4);
            memcpy(&r->skel[row][k], &bits, 4);
        }
    r->ref_cat_entry = MEM16(C_COSTUME_AFS_TBL + (0 * 0x19 + ch) * 10 + 0);   /* as 0x840D0 finds costume 00 */
    r->ref_xpr_entry = MEM16(C_COSTUME_AFS_TBL + (0 * 0x19 + ch) * 10 + 2);
    r->ok = 1;
}
/* Storage options (see sub_00086C20 below); rollback.418's DOA2U-on-DOA3 ones too. */
#define OPT_MAX 64
static struct { uint8_t grp, slot, alt, ok; uint16_t xpr, cat; uint8_t pair; } s_opt[OPT_MAX];
static int s_nopt;
static uint32_t d2_names_doa2u(const char *const *pre, uint32_t next);
static void pp_names_init(uint32_t next);
static void d2_names_init(void)
{
    const char *pre[DOA2U_GROUPS];
    D2GroupRef refs[DOA2U_GROUPS];
    uint32_t g, next = g_tdata_max_files;
    memset(s_d2_name, 0xFF, sizeof s_d2_name);
    memset(s_d2_pair, 0xFF, sizeof s_d2_pair);
    for (g = 0; g < DOA2U_GROUPS; g++) {
        uint32_t pp = MEM32(C_PREFIX_TABLE + g * 4);
        pre[g] = pp ? (const char *)XBOX_PTR(pp) : NULL;
        d2_group_ref(g, &refs[g]);
    }
    if (!d2_allowed()) {   /* nothing in guest memory differs between players */
        if (doa2u_imported()) {
            fprintf(stderr, "[DOA2U] %s\n", xbox_path_netplay_profile()
                    ? "netplay: DOA2U costumes are off"
                    : "DOA2U costumes are off in settings");
            fflush(stderr);
        }
    } else if (doa2u_init(pre, refs))
        next = d2_names_doa2u(pre, next);
    doa2u_local_tools();   /* local test builds only (doa2u_costumes.c) */
    for (g = 0; g < DOA2U_GROUPS; g++) {   /* rollback.474: the DOA3++ rows follow the DOA2U ones */
        uint32_t k = 0;
        while (k < DOA2U_PER_GRP && s_d2_name[g][k][0][0] != 0xFFFF) k++;
        s_d2u_rows[g] = (uint8_t)k;
    }
    next = d2s_names_init(next, TDATA_MAX_FILES);   /* rollback.480: DOA2U stages' files (JAPAN & EUROPE) */
    pp_names_init(next);
}
/* The DOA2U files' names (1.0.4); returns the next free name. */
static uint32_t d2_names_doa2u(const char *const *pre, uint32_t next)
{
    uint32_t g, i, a, used = 0;
    (void)pre;
    for (g = 0; g < DOA2U_GROUPS; g++)
        for (i = 0; i < (uint32_t)doa2u_count((int)g) && i < DOA2U_PER_GRP; i++)
            for (a = 0; a < 4; a++) {
                char x[DOA2U_NAME], c[DOA2U_NAME];
                if (!doa2u_names((int)g, (int)i, (int)a, x, c)) continue;
                if (next + 2 > TDATA_MAX_FILES) break;
                memcpy((void *)XBOX_PTR(g_tdata_names + next * 16u), x, DOA2U_NAME);
                memcpy((void *)XBOX_PTR(g_tdata_names + (next + 1) * 16u), c, DOA2U_NAME);
                s_d2_name[g][i][a][0] = (uint16_t)next;
                s_d2_name[g][i][a][1] = (uint16_t)(next + 1);
                next += 2; used++;
            }
    for (g = 0; g < DOA2U_GROUPS; g++)   /* rollback.418: DOA2U files on DOA3 disc costumes */
        for (i = 0; i < 32; i++) {
            char x[DOA2U_NAME], c[DOA2U_NAME];
            int d3num, d3alt, k;
            if (!doa2u_d3_extra((int)g, (int)i, &d3num, &d3alt, x, c)) break;
            if (!x[0] || next + 2 > TDATA_MAX_FILES) continue;
            for (k = 0; k < s_nopt; k++)
                if (s_opt[k].grp == g && s_opt[k].slot == (uint32_t)d3num && s_opt[k].alt == (uint32_t)d3alt) break;
            if (k == s_nopt) { if (s_nopt >= OPT_MAX) continue; s_nopt++; }
            memcpy((void *)XBOX_PTR(g_tdata_names + next * 16u), x, DOA2U_NAME);
            memcpy((void *)XBOX_PTR(g_tdata_names + (next + 1) * 16u), c, DOA2U_NAME);
            s_opt[k].grp = (uint8_t)g; s_opt[k].slot = (uint8_t)d3num; s_opt[k].alt = (uint8_t)d3alt;
            s_opt[k].xpr = (uint16_t)next; s_opt[k].cat = (uint16_t)(next + 1); s_opt[k].ok = 0;
            next += 2; used++;
            fprintf(stderr, "[DOA2U] %s on %c of the DOA3 costume with file %02d (group %u)\n", x + 2, "XYL"[d3alt - 1], d3num, g);
        }
    fprintf(stderr, "[DOA2U] %u costume file pair(s) named in the storage table\n", used);
    fflush(stderr);
    return next;
}
/* rollback.474: the DOA3++ costumes (doa3pp_costumes.c) with costumes.afs
 * imported (rollback.475: on 3.1 too, Matt); in a netplay session (its
 * replay, its spectators) only when every player had it (netboot_3ppcos). */
static int pp_allowed(void)
{
    extern int netboot_3ppcos(void);
    if (xbox_path_title_redirect_on()) return 0;
    if (!doa3pp_costumes_imported()) return 0;
    if (!xbox_path_netplay_profile()) return doa3pp_costumes_enabled();
    return netboot_3ppcos();
}
/* The first character number of group g with a costume table (as
 * d2_group_ref finds it), or -1. */
static int pp_group_char(uint32_t g)
{
    uint32_t ch;
    for (ch = 0; ch <= 0x18; ch++)
        if (MEM8(C_CHAR_GROUP + ch) == g && MEM32(C_DISC_VARIANTS + ch * 4) && MEM32(C_DISC_IDS + ch * 4)) return (int)ch;
    return -1;
}
/* Names the DOA3++ costumes and places them (Matt's arrangement): a COS
 * number within the character's disc slots puts the file on that disc
 * costume's button (a storage option, as the DOA2U "doa3" files, and it
 * wins over one of those on the same button); a number past them is a new
 * costume row after the DOA2U rows, numbered in order. */
static void pp_names_init(uint32_t next)
{
    static uint8_t s_new[DOA2U_GROUPS][256];   /* COS numbers of the new slots, then their order */
    char pre[4], x[PP3_NAME_MAX], c[PP3_NAME_MAX];
    int k, cos, alt, proxy;
    uint32_t g, used = 0, opts = 0;
    memset(s_pp_proxy, 0xFF, sizeof s_pp_proxy);
    memset(s_pp_nosword, 0, sizeof s_pp_nosword);
    memset(s_pp_hair, 0, sizeof s_pp_hair);
    s_pp_nhair_disc = 0;
    if (!pp_allowed()) {
        if (doa3pp_costumes_imported()) {
            fprintf(stderr, "[DOA3++] %s\n", xbox_path_netplay_profile()
                    ? "netplay: the DOA3++ costumes are off (not every player has them)"
                    : "DOA3++ costumes are off in settings");
            fflush(stderr);
        }
        return;
    }
    if (!doa3pp_cos_init()) return;
    if (doa3_version_running() == DOA3_VERSION_JAPAN || doa3_version_running() == DOA3_VERSION_PAL)
        doa3pp_cos_replace_on();   /* rollback.475: Tina's tin01 / tin02 (same indices 178/183 on JP and EU) */
    memset(s_new, 0, sizeof s_new);
    for (k = 0; doa3pp_cos_entry(k, pre, &cos, &alt, &proxy, x, c); k++) {
        int ch;
        for (g = 0; g < DOA2U_GROUPS; g++)
            if (MEM32(C_PREFIX_TABLE + g * 4) && !_strnicmp((const char *)XBOX_PTR(MEM32(C_PREFIX_TABLE + g * 4)), pre, 3)) break;
        if (g >= DOA2U_GROUPS || !x[0] || (ch = pp_group_char(g)) < 0) continue;
        if ((uint32_t)cos > MEM8(C_DISC_MAX_SLOTS + ch) && cos < 256) s_new[g][cos] = 1;
    }
    for (g = 0; g < DOA2U_GROUPS; g++) {   /* the new slots' order: by COS number */
        uint32_t n = 0, i;
        for (i = 0; i < 256; i++) if (s_new[g][i]) s_new[g][i] = (uint8_t)(++n);
    }
    for (k = 0; doa3pp_cos_entry(k, pre, &cos, &alt, &proxy, x, c); k++) {
        int ch;
        uint32_t max;
        for (g = 0; g < DOA2U_GROUPS; g++)
            if (MEM32(C_PREFIX_TABLE + g * 4) && !_strnicmp((const char *)XBOX_PTR(MEM32(C_PREFIX_TABLE + g * 4)), pre, 3)) break;
        if (g >= DOA2U_GROUPS || !x[0] || (ch = pp_group_char(g)) < 0 || alt < 0 || alt > 3) continue;
        if (next + 2 > TDATA_MAX_FILES) break;
        max = MEM8(C_DISC_MAX_SLOTS + ch);
        if ((uint32_t)cos >= 1 && (uint32_t)cos <= max) {   /* a disc costume's button */
            uint32_t vt = MEM32(C_DISC_VARIANTS + ch * 4), ct = MEM32(C_DISC_IDS + ch * 4), s, base = 0, num;
            int o;
            if (!alt) {
                fprintf(stderr, "[DOA3++] %s: COS.%d itself is a disc costume; not replaced\n", x + 2, cos);
                continue;
            }
            for (s = 0; s + 1 < (uint32_t)cos; s++) base += MEM8(vt + s);
            num = MEM8(ct + base);   /* the slot's first disc id */
            for (o = 0; o < s_nopt; o++)
                if (s_opt[o].grp == g && s_opt[o].slot == num && s_opt[o].alt == (uint32_t)alt) break;
            if (o == s_nopt) { if (s_nopt >= OPT_MAX) continue; s_nopt++; }
            else fprintf(stderr, "[DOA3++] %s replaces the DOA2U file on that button\n", x + 2);
            memcpy((void *)XBOX_PTR(g_tdata_names + next * 16u), x, PP3_NAME_MAX);
            memcpy((void *)XBOX_PTR(g_tdata_names + (next + 1) * 16u), c, PP3_NAME_MAX);
            s_opt[o].grp = (uint8_t)g; s_opt[o].slot = (uint8_t)num; s_opt[o].alt = (uint8_t)alt;
            s_opt[o].xpr = (uint16_t)next; s_opt[o].cat = (uint16_t)(next + 1); s_opt[o].ok = 0;
            next += 2; used++; opts++;
            if (doa3pp_cos_hair(k) && s_pp_nhair_disc < 16) {   /* rollback.479 */
                s_pp_hair_disc[s_pp_nhair_disc].grp = (uint8_t)g; s_pp_hair_disc[s_pp_nhair_disc].num = (uint8_t)num;
                s_pp_nhair_disc++;
            }
            fprintf(stderr, "[DOA3++] %.5s on %c of COS.%d (disc file %02X)%s\n", x + 2, "AXYL"[alt], cos, num,
                    doa3pp_cos_hair(k) ? ", hairstyles" : "");
        } else if (cos < 256 && s_new[g][cos]) {   /* a new costume slot */
            uint32_t r = s_new[g][cos] - 1u, row = s_d2u_rows[g] + r;
            if (row >= DOA2U_PER_GRP) continue;
            memcpy((void *)XBOX_PTR(g_tdata_names + next * 16u), x, PP3_NAME_MAX);
            memcpy((void *)XBOX_PTR(g_tdata_names + (next + 1) * 16u), c, PP3_NAME_MAX);
            s_d2_name[g][row][alt][0] = (uint16_t)next;
            s_d2_name[g][row][alt][1] = (uint16_t)(next + 1);
            s_pp_proxy[g][r][alt] = (uint8_t)proxy;
            s_pp_nosword[g][r][alt] = (uint8_t)doa3pp_cos_no_sword(k);
            if (doa3pp_cos_hair(k)) s_pp_hair[g][r] = 1;   /* rollback.479 */
            next += 2; used++;
        }
    }
    for (g = 0; g < DOA2U_GROUPS; g++) {   /* a new slot needs its costume itself */
        uint32_t r;
        for (r = s_d2u_rows[g]; r < DOA2U_PER_GRP && s_d2_name[g][r][0][0] != 0xFFFF; r++) {}
        if (r < DOA2U_PER_GRP && (s_d2_name[g][r][1][0] != 0xFFFF || s_d2_name[g][r][2][0] != 0xFFFF))
            fprintf(stderr, "[DOA3++] group %u: a new slot has no costume itself; it and the later ones are left out\n", g);
    }
    fprintf(stderr, "[DOA3++] %u costume file pair(s) named (%u on disc costume buttons)\n", used, opts);
    fflush(stderr);
}
/* The unlocked disc costume slots of character ch (the list's first rows). */
static uint32_t disc_slot_count(uint32_t ch)
{
    uint32_t grp, have, max;
    if (ch > 0x18) return 0;
    grp = MEM8(C_CHAR_GROUP + ch);
    have = doa3_debug_unlock_read8(C_UNLOCK_COSTUMES + grp, MEM8(C_UNLOCK_COSTUMES + grp));
    max = MEM8(C_DISC_MAX_SLOTS + ch);
    return have < max ? have : max;
}
static uint32_t d2_count(uint32_t ch)
{
    return ch <= 0x18 && MEM8(C_CHAR_GROUP + ch) < DOA2U_GROUPS ? s_d2_n[MEM8(C_CHAR_GROUP + ch)] : 0;
}
/* The DOA2U costume in costume slot `slot` of character ch, or -1. */
static int d2_of_slot(uint32_t ch, uint32_t slot)
{
    uint32_t count = disc_slot_count(ch), n = d2_count(ch);
    return slot >= count && slot - count < n ? (int)(slot - count) : -1;
}
/* Costume id of DOA2U costume i's option a (0 = the costume), or -1. */
static int d2_id(uint32_t ch, int i, uint32_t a)
{
    uint32_t grp, pr;
    if (i < 0 || i >= (int)d2_count(ch) || a > 3) return -1;
    grp = MEM8(C_CHAR_GROUP + ch);
    pr = s_d2_pair[grp][i][a];
    return pr == 0xFF ? -1 : (int)(0x40 + pr);
}
/* Which DOA2U costume and option costume id `id` is: 1, or 0. */
static int d2_lookup(uint32_t ch, uint32_t id, int *i, uint32_t *a)
{
    uint32_t grp, k, b, n = d2_count(ch);
    if (id < 0x40 || id == 0xFF || !n) return 0;
    grp = MEM8(C_CHAR_GROUP + ch);
    for (k = 0; k < n; k++)
        for (b = 0; b < 4; b++)
            if (s_d2_pair[grp][k][b] != 0xFF && 0x40u + s_d2_pair[grp][k][b] == id) {
                *i = (int)k; *a = b; return 1;
            }
    return 0;
}
/* The options a random pick may give DOA2U costume i: the costume, and its
 * alternates with the colour switch (as a disc costume's). */
static uint32_t d2_random_options(uint32_t ch, int i, uint8_t alts[4])
{
    uint32_t n = 0, a;
    for (a = 0; a < 4; a++)
        if ((a == 0 || dip_get(DIP_RANDOM_ALT_COSTUMES)) && d2_id(ch, i, a) >= 0) alts[n++] = (uint8_t)a;
    return n;
}
/* The costume slots after the disc ones that a random pick draws from:
 * the DOA2U costumes always, the storage costumes with the storage switch. */
static uint32_t random_extra_slots(uint32_t ch)
{
    uint32_t grp, all, d;
    if (ch > 0x18) return 0;
    grp = MEM8(C_CHAR_GROUP + ch);
    all = MEM8(C_TDATA_COUNT + grp);
    d = d2_count(ch);
    return dip_get(DIP_RANDOM_HDD_COSTUMES) ? all : (d < all ? d : all);
}
void doa3_tdata_alloc(void)
{
    extern uint32_t xbox_HeapAllocHigh(uint32_t size, uint32_t alignment);
    static int s_done;
    uint32_t names, pairs, tmp;
    if (s_done) return;
    s_done = 1;
    if (DOA3_IS_PAL()) {
        g_tdata_names = 0x5B2B90u; g_tdata_pairs = 0x5B28A8u; g_tdata_tmp = 0x5B3B98u;
    }
    if (!DOA3_IS_PAL()) {   /* rollback.99: the scan starts right after the boot loader */
        extern int netboot_apply_save_config(void);
        extern void sub_000C4260(void);
        if (netboot_apply_save_config()) {
            uint32_t s_eax = eax, s_ebx = ebx, s_ecx = ecx, s_edx = edx,
                     s_esi = esi, s_edi = edi, s_esp = esp, s_seh = g_seh_ebp;
            double fp[8];
            int top = g_fp_top;
            uint16_t cw = g_x87_cw;
            memcpy(fp, g_fp_stack, sizeof(fp));
            PUSH32(esp, 0); sub_000C4260();
            eax = s_eax; ebx = s_ebx; ecx = s_ecx; edx = s_edx;
            esi = s_esi; edi = s_edi; esp = s_esp; g_seh_ebp = s_seh;
            memcpy(g_fp_stack, fp, sizeof(fp));
            g_fp_top = top; g_x87_cw = cw;
        }
    }
    names = xbox_HeapAllocHigh(TDATA_MAX_FILES * 16u, 16);
    pairs = xbox_HeapAllocHigh(TDATA_GROUPS * TDATA_CAP * 4u, 16);
    tmp   = xbox_HeapAllocHigh(TDATA_CAP * 6u + 16u, 16);
    if (!names || !pairs || !tmp) {
        fprintf(stderr, "[TDATA] could not allocate the larger storage-costume tables; keeping 7 per character, 256 files\n");
        fflush(stderr);
        return;
    }
    memset((void *)XBOX_PTR(names), 0, TDATA_MAX_FILES * 16u);
    memset((void *)XBOX_PTR(pairs), 0, TDATA_GROUPS * TDATA_CAP * 4u);
    memset((void *)XBOX_PTR(tmp), 0xFF, TDATA_CAP * 6u + 16u);
    g_tdata_names = names; g_tdata_pairs = pairs; g_tdata_tmp = tmp;
    g_tdata_cap = TDATA_CAP; g_tdata_max_files = TDATA_MAX_FILES - TDATA_D2_NAMES;
    g_tdata_pair_dwords = TDATA_GROUPS * TDATA_CAP;
    fprintf(stderr, "[TDATA] storage costumes: up to 99 per character, %u files (tables at %08X / %08X)\n",
            g_tdata_max_files, pairs, names);
    fflush(stderr);
    d2_names_init();
}
/* Storage costume options (0.1.23). A file named
 *   <prefix><two hex digits>.<x|y|l>.<xpr|cat>      e.g. aya01.y.xpr
 * is an extra option, on that button, for the character's disc costume that
 * file number <NN> belongs to: NN is a disc costume id, the number of its own
 * aya<NN>.xpr (0.1.27; 0.1.23-0.1.26 wrongly read it as a costume position).
 * Ayane (0x0D): COS.1 = 02, COS.2 = 00 (+X 01), COS.3 = 03 (+X 04), so
 * aya00.y is COS.2's Y and aya02.x COS.1's X. Buttons: X, Y or L (held with
 * A, X or Y), options 1-3 in 0xCD110 (A / Start is 0). The original game takes the text
 * after the FIRST dot as the extension, so "y.xpr" is neither xpr nor cat and
 * such files are ignored on hardware. Here they are kept out of the numbered
 * storage list, appended to the pair table after it (so each gets a storage
 * costume id 0x40 + n that the loaders already handle, but no COS.n entry),
 * and used only for a button the disc costume does not have. */
static int opt_hex(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 0x20) >= 'a' && (c | 0x20) <= 'f' ? (c | 0x20) - 'a' + 10 : -1; }
static int opt_ieq(const char *a, const char *b, int n) { int i; for (i = 0; i < n; i++) if ((a[i] | 0x20) != (b[i] | 0x20)) return 0; return 1; }
static int opt_find(uint32_t grp, uint32_t slot, uint32_t alt)
{
    int i;
    for (i = 0; i < s_nopt; i++)
        if (s_opt[i].ok && s_opt[i].grp == grp && s_opt[i].slot == slot && s_opt[i].alt == alt) return i;
    return -1;
}
/* The costume slot of character `ch` whose disc ids (0x29C728, grouped by
 * the slot's option count 0x29C790) include `num`, or -1. */
static int opt_num_to_slot(uint32_t ch, uint32_t num)
{
    uint32_t max = MEM8(C_DISC_MAX_SLOTS + ch), total = MEM8(C_DISC_TOTAL + ch);
    uint32_t vt = MEM32(C_DISC_VARIANTS + ch * 4), ct = MEM32(C_DISC_IDS + ch * 4), s, a, base = 0;
    if (!vt || !ct) return -1;
    for (s = 0; s < max; s++) {
        uint32_t v = MEM8(vt + s);
        for (a = 0; a < v && base + a < total; a++)
            if (MEM8(ct + base + a) == num) return (int)s;
        base += v;
    }
    return -1;
}
/* Costume id of character ch's storage option (costume slot, option), or -1. */
int doa3_opt_costume(uint32_t ch, uint32_t slot, uint32_t alt)
{
    int i;
    uint32_t grp;
    if (ch > 0x18) return -1;
    {   int d = d2_of_slot(ch, slot);   /* 1.0.4: a DOA2U costume's alternate */
        if (d >= 0) return alt ? d2_id(ch, d, alt) : -1;
    }
    grp = MEM8(C_CHAR_GROUP + ch);
    for (i = 0; i < s_nopt; i++)
        if (s_opt[i].ok && s_opt[i].grp == grp && s_opt[i].alt == alt &&
            opt_num_to_slot(ch, s_opt[i].slot) == (int)slot)
            return 0x40 + s_opt[i].pair;
    return -1;
}
/* The (costume slot, option) of character ch a storage-option id stands for. */
int doa3_opt_lookup(uint32_t ch, uint32_t costume, uint32_t *slot, uint32_t *alt)
{
    int i, sl;
    uint32_t grp;
    if (ch > 0x18) return 0;
    {   int d; uint32_t a;   /* 1.0.4: a DOA2U costume's alternate */
        if (d2_lookup(ch, costume, &d, &a) && a) {
            *slot = disc_slot_count(ch) + (uint32_t)d; *alt = a; return 1;
        }
    }
    grp = MEM8(C_CHAR_GROUP + ch);
    for (i = 0; i < s_nopt; i++)
        if (s_opt[i].ok && s_opt[i].grp == grp && 0x40u + s_opt[i].pair == costume &&
            (sl = opt_num_to_slot(ch, s_opt[i].slot)) >= 0) {
            *slot = (uint32_t)sl; *alt = s_opt[i].alt; return 1;
        }
    return 0;
}
void sub_00086C20_gen(void);
void sub_00086C20(void)   /* scan: one file name at edi, its name-table index in bx */
{
    const char *nm = (const char *)XBOX_PTR(edi);
    uint32_t idx = ebx & 0xFFFF;
    int h1 = opt_hex(nm[3]), h2 = opt_hex(nm[4]);
    if (idx < g_tdata_max_files && h1 >= 0 && h2 >= 0 && nm[5] == '.') {
        const char *suf = nm + 6, *dot = strchr(suf, '.');
        int len = dot ? (int)(dot - suf) : 0, alt = 0, isx, isc;
        if (len == 1 && (suf[0] | 0x20) == 'x') alt = 1;
        else if (len == 1 && (suf[0] | 0x20) == 'y') alt = 2;
        else if (len == 1 && (suf[0] | 0x20) == 'l') alt = 3;
        isx = dot && opt_ieq(dot + 1, "xpr", 4);
        isc = dot && opt_ieq(dot + 1, "cat", 4);
        if (alt && (isx || isc)) {
            uint32_t g, grp = 0xFF, slot = (uint32_t)(h1 * 16 + h2);
            int i;
            for (g = 0; g < 19; g++) {
                uint32_t pp = MEM32(C_PREFIX_TABLE + g * 4);
                if (pp && opt_ieq((const char *)XBOX_PTR(pp), nm, 3)) { grp = g; break; }
            }
            if (grp != 0xFF) {
                for (i = 0; i < s_nopt; i++)
                    if (s_opt[i].grp == grp && s_opt[i].slot == slot && s_opt[i].alt == alt) break;
                if (i == s_nopt && s_nopt < OPT_MAX) {
                    s_nopt++;
                    s_opt[i].grp = (uint8_t)grp; s_opt[i].slot = (uint8_t)slot; s_opt[i].alt = (uint8_t)alt;
                    s_opt[i].xpr = s_opt[i].cat = 0xFFFF; s_opt[i].ok = 0;
                }
                if (i < OPT_MAX) {
                    if (isx) s_opt[i].xpr = (uint16_t)idx; else s_opt[i].cat = (uint16_t)idx;
                }
            }
            esp += 4;   /* handled: not a numbered storage costume */
            return;
        }
    }
    if (DOA3_IS_PAL()) { extern void eu_sub_00086D40_gen(void); eu_sub_00086D40_gen(); }
    else sub_00086C20_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* 0x86CC0 (group in bl): copy the group's complete xpr+cat pairs from the
 * working list into the pair table and store the count. The original is
 * unrolled seven times; this is the same per-entry step as a loop. */
void sub_00086CC0_gen(void);
static uint8_t s_d2_placed[DOA2U_GROUPS];
void sub_00086CC0(void)
{
    uint32_t grp = ebx & 0xFF, n = 0, i, d = 0, nstore = 0;
    if (grp < DOA2U_GROUPS) s_d2_placed[grp] = 1;
    if (grp < DOA2U_GROUPS) {
        /* 1.0.4: the DOA2U costumes first (none in a netplay session) */
        int on = g_tdata_cap == TDATA_CAP;   /* rollback.474: names are set only where allowed (d2_names_init) */
        memset(s_d2_pair[grp], 0xFF, sizeof s_d2_pair[grp]);
        while (on && d < DOA2U_PER_GRP && d < 99 && s_d2_name[grp][d][0][0] != 0xFFFF) {
            uint32_t slot = (grp * g_tdata_cap + d) * 4u;
            MEM16(g_tdata_pairs + slot + 2) = (uint16_t)(s_d2_name[grp][d][0][0] | 0x8000u);
            MEM16(g_tdata_pairs + slot) = (uint16_t)(s_d2_name[grp][d][0][1] | 0x8000u);
            s_d2_pair[grp][d][0] = (uint8_t)d;
            d++;
        }
        s_d2_n[grp] = (uint8_t)d;
        n = d;
    }
    for (i = 0; i < g_tdata_cap; i++) {
        uint32_t e = g_tdata_tmp + i * 6u, xpr, cat, slot;
        if (MEM8(e) == 0xFF) break;
        xpr = MEM16(e + 2); cat = MEM16(e + 4);
        if (xpr == 0xFFFFu || cat == 0xFFFFu) continue;
        if (n >= 99) break;   /* the list's 99 */
        slot = (grp * g_tdata_cap + n) * 4u;
        MEM16(g_tdata_pairs + slot + 2) = (uint16_t)(xpr | 0x8000u);
        MEM16(g_tdata_pairs + slot) = (uint16_t)(cat | 0x8000u);
        n++; nstore++;
    }
    MEM8(C_TDATA_COUNT + grp) = (uint8_t)n;
    if (d) {   /* 1.0.4: the DOA2U alternates after the numbered costumes */
        uint32_t k, a, at = n;
        for (k = 0; k < d; k++)
            for (a = 1; a < 4; a++) {
                uint32_t slot2;
                if (s_d2_name[grp][k][a][0] == 0xFFFF || at >= g_tdata_cap || at > 0xBE) continue;
                slot2 = (grp * g_tdata_cap + at) * 4u;
                MEM16(g_tdata_pairs + slot2 + 2) = (uint16_t)(s_d2_name[grp][k][a][0] | 0x8000u);
                MEM16(g_tdata_pairs + slot2) = (uint16_t)(s_d2_name[grp][k][a][1] | 0x8000u);
                s_d2_pair[grp][k][a] = (uint8_t)at;
                at++;
            }
        fprintf(stderr, "[DOA2U] group %u (%.3s): %u added costume(s) (%u DOA2U, %u DOA3++; ids %02X-%02X), %u alternate(s), then %u storage costume(s)\n",
                grp, (const char *)XBOX_PTR(MEM32(C_PREFIX_TABLE + grp * 4)), d, s_d2u_rows[grp] < d ? s_d2u_rows[grp] : d,
                d > s_d2u_rows[grp] ? d - s_d2u_rows[grp] : 0, 0x40, 0x40 + d - 1, at - n, nstore);
        fflush(stderr);
        n = at;   /* the storage options go after these */
    }
    {   /* options after the numbered ones; the count stays the numbered n */
        int k; uint32_t at = n;
        for (k = 0; k < s_nopt; k++) {
            uint32_t slot2;
            if (s_opt[k].grp != grp || s_opt[k].xpr == 0xFFFF || s_opt[k].cat == 0xFFFF) continue;
            if (at >= g_tdata_cap || at > 0xBE) break;
            slot2 = (grp * g_tdata_cap + at) * 4u;
            MEM16(g_tdata_pairs + slot2 + 2) = (uint16_t)(s_opt[k].xpr | 0x8000u);
            MEM16(g_tdata_pairs + slot2) = (uint16_t)(s_opt[k].cat | 0x8000u);
            s_opt[k].pair = (uint8_t)at; s_opt[k].ok = 1;
            fprintf(stderr, "[TDATA] group %u: option %u for the disc costume with file %02X, from storage (costume id %02X)\n",
                    grp, s_opt[k].alt, s_opt[k].slot, 0x40 + at);
            at++;
        }
    }
    n = MEM8(C_TDATA_COUNT + grp);
    if (nstore) {
        fprintf(stderr, "[TDATA] group %u (%.3s): %u storage costume(s)\n", grp,
                (const char *)XBOX_PTR(MEM32(C_PREFIX_TABLE + grp * 4)), nstore);
        fflush(stderr);
    }
    eax = grp; ecx = n;
    esp += 4;   /* ret */
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

void sub_00086AD0_gen(void);
void sub_00086AD0(void)
{
    uint32_t g, sa, sb, sc;
    memset(s_d2_placed, 0, sizeof s_d2_placed);
    if (DOA3_IS_PAL()) { extern void eu_sub_00086BF0_gen(void); eu_sub_00086BF0_gen(); }
    else sub_00086AD0_gen();
    sa = eax; sb = ebx; sc = ecx;
    for (g = 0; g < DOA2U_GROUPS; g++) {
        int k, opt = 0;
        /* rollback.476 (Matt: Helena's 3++ costumes never showed): a group
         * whose only additions are disc-button options (3++ hikD0 / hikD1
         * on COS.1 X / COS.3 X) needs the visit too, or they never get a
         * pair (ok stays 0) */
        for (k = 0; k < s_nopt; k++)
            if (s_opt[k].grp == g && s_opt[k].xpr != 0xFFFF && s_opt[k].cat != 0xFFFF) opt = 1;
        if (s_d2_placed[g] || (s_d2_name[g][0][0][0] == 0xFFFF && !opt) || g_tdata_cap != TDATA_CAP) continue;
        MEM8(g_tdata_tmp) = 0xFF;   /* no storage files */
        ebx = g;
        PUSH32(esp, 0); sub_00086CC0();
    }
    eax = sa; ebx = sb; ecx = sc;
}

/* 0x3DE90(record, -, object): a cloth grid's vertices from the +0x58 offset
 * list (flag 0x80): vertex = node + offset, the offset unturned. DOA2U
 * (DOA2.xbe FUN_00050a50, flag 0x100) turns each offset by a frame from the
 * cloth's direction at its node: t = node[row+1] - node[0] down the column
 * (the last row: its own segment), a = -t, b = (0, t.z, -t.y), c = a x b,
 * all normalised; offset' = x*c + y*a + z*b (identity while the cloth hangs
 * straight down). DOA3 has no such mode, so DOA2U costumes (doa2u_convert.c)
 * mark those offsets with w = 1.0 (DOA3's own are all 0): DOA3's body runs
 * first, then the marked vertices are rewritten turned. Without it the
 * offsets (up to 1.7 cm on aya06's skirt bands) stayed put while the hem
 * tilted over the thigh and went through it (1.0.4). */
/* 0x437A0: draws a type-3 cloth record (an object at a bone; entry at edi:
 * mode, flags, record). DOA3's modes: 1 opaque (sub_0017D900), 2 / 3 the
 * two passes (sub_0017E1D0(1.0, 0 / 1)). DOA2U also has mode 4, fur
 * (DOA2.xbe FUN_00056750 -> FUN_0004e150): the object drawn 7 times, the
 * matrix scaled by 1.01, 1.08, ... (+0.07) and the alpha 1, 0.6, 0.36, ...
 * (x0.6), each through both passes. DOA3 draws nothing for mode 4, so
 * DOA2U's pom-poms (kas12's hat and chest) showed only their see-through
 * cores. Here DOA3's body sets up the matrix and finds the object with the
 * mode read as 5 (no draw), then the layers are drawn (1.0.4). */
/* rb310: DOA2U cloth chains past DOA3's 40 a fighter (bas03 has 51). The
 * converter keeps 40 in the section-B table and points the table's 0xFF
 * terminator (its offset word, which DOA3 never reads) at a header:
 * 'OVF1', count, runtime record area (0x68 each), node area (0x40 per
 * segment), then the file records' offsets, all section-relative. The
 * areas are zeros inside the CAT, which is loaded per fighter.
 * - sub_00045710 (the CAT loader, edi = section B) makes the table's
 *   records absolute; after it, the overflow records' pointers (+0x48 to
 *   +0x5C, as sub_000459D0 does) and the header's areas are made absolute
 *   and the magic becomes 'OVF2', so a CAT is fixed once.
 * - sub_0003B120 (setup, slot and table on the stack) fills block +0xC
 *   with sub_0003BCE0; after it, the overflow records get the same, into
 *   the runtime area with the node area.
 * - sub_0003B850 runs the 40 (sub_0003BDD0 each, or sub_0003C080 for all
 *   when block byte 0 bit 0 is clear); after it the overflow ones run the
 *   same way.
 * DOA3's own CATs have 0 there. Offline only (DOA2U costumes are not
 * available online). */
static struct { uint32_t rt, n; } s_ovf[4];
/* rb410: the header the table's terminator names ('OVF1' or 'XTB1') */
static uint32_t term_header(uint32_t base)
{
    uint32_t at = base, k;
    for (k = 0; k < 256; k++, at += 8)
        if (MEM8(at) == 0xFF) break;
    if (k == 256) return 0;
    at = MEM32(at + 4);
    if (!at || (at & 3) || at >= 0x80000u) return 0;
    return base + at;
}
/* rb410: an 'XTB1' header (DOA3's cutscene-prop records, type 0xB, the
 * converter copies from the DOA3 reference costume: Bayman's knife): magic,
 * count, scratch table area, 'OVF1' header or 0, then (type, offset) pairs,
 * all section-relative; 'XTB2' once the loader override made them absolute. */
static uint32_t xtb_header(uint32_t base)
{
    uint32_t h = term_header(base);
    return h && (MEM32(h) == 0x31425458u || MEM32(h) == 0x32425458u) ? h : 0;   /* 'XTB1' / 'XTB2' */
}
static uint32_t ovf_header(uint32_t base)
{
    uint32_t h = term_header(base);
    if (h && MEM32(h) == 0x31425458u) return MEM32(h + 12) ? base + MEM32(h + 12) : 0;
    if (h && MEM32(h) == 0x32425458u) return MEM32(h + 12);
    return h;
}
void sub_00045710_gen(void);
void sub_00045710(void)
{
    uint32_t base = edi;
    if (DOA3_IS_PAL()) { extern void eu_sub_000456F0_gen(void); eu_sub_000456F0_gen(); }
    else sub_00045710_gen();
    {
        uint32_t h = ovf_header(base), n, i, k;
        if (h && MEM32(h) == 0x3146564Fu) {   /* 'OVF1' */
            n = MEM32(h + 4);
            if (n <= 256) {
                for (i = 0; i < n; i++) {
                    uint32_t r = base + MEM32(h + 16 + 4 * i);
                    MEM32(h + 16 + 4 * i) = r;
                    for (k = 0x48; k <= 0x5C; k += 4)
                        if (MEM32(r + k)) MEM32(r + k) += base;
                }
                MEM32(h + 8) += base; MEM32(h + 12) += base;
                MEM32(h) = 0x3246564Fu;   /* 'OVF2' */
            }
        }
        h = xtb_header(base);
        if (h && MEM32(h) == 0x31425458u && MEM32(h + 4) <= 8) {   /* rb410 */
            MEM32(h + 8) += base;
            if (MEM32(h + 12)) MEM32(h + 12) += base;
            for (i = 0; i < MEM32(h + 4); i++) if (MEM32(h + 20 + 8 * i) != 0xFFFFFFFFu) MEM32(h + 20 + 8 * i) += base;
            MEM32(h) = 0x32425458u;   /* 'XTB2' */
        }
    }
}
/* rb318: DOA2U's cloth type 12, a 16-particle flipbook (zac04's blue fire on
 * the chest and eyes during his taunt). DOA3's setup gives it an effect
 * slot (block +0x259C, 0x178 each) but neither it nor sub_00041DC0 does
 * anything with type 12. Ported from DOA2.xbe FUN_0004dea0 (setup) and
 * FUN_00055dc0 (run and draw); drawn with DOA3's own type-9 calls
 * (sub_00042140: additive blend, the work matrix at 0xA49220, sub_0017DD20).
 * Record (section B): +0 bone, +1 mode (0 faces the camera, 1 in the bone's
 * frame, 2 turned with the bone), +2 frames, +3 loops, +4 frame speed,
 * +8 spawn interval, +0xC gravity, +0x10 start scale, +0x14 scale step,
 * +0x18 start alpha, +0x1C alpha step, +0x20 speed, +0x24 drag, +0x28 /
 * +0x2A angles and +0x2C spread (65536 a turn), +0x30 spawn point in the
 * bone's frame, +0x40 the frames' object numbers (u16, section B offset).
 * Runs while the selector byte 0x593020 + p is 1 (sub_0004A180), like
 * DOA2U's. Visual only: its random numbers are its own, so netplay state is
 * untouched. */
typedef struct { int on; float frame, alpha, scale, pos[3], vel[3]; } Fx12P;
typedef struct {
    uint32_t rec, list;
    int on, next;
    float timer, last[3];
    Fx12P p[16];
} Fx12;
static Fx12 s_fx12[4][8];
static uint32_t s_fx12_rng = 0x2545F491u;
static int fx12_rand(void) { s_fx12_rng = s_fx12_rng * 1103515245u + 12345u; return (int)((s_fx12_rng >> 16) & 0x7FFF); }
static float fx12_f(uint32_t a) { uint32_t u = MEM32(a); float f; memcpy(&f, &u, 4); return f; }
static void fx12_w(uint32_t a, float f) { uint32_t u; memcpy(&u, &f, 4); MEM32(a) = u; }
static void fx12_setup(uint32_t p, uint32_t table)
{
    uint32_t at = table, k = 0, t, o;
    memset(s_fx12[p], 0, sizeof s_fx12[p]);
    if (!table) return;
    for (; (t = MEM32(at)) != 0xFF && at < table + 8 * 256; at += 8) {
        o = MEM32(at + 4);
        if (t <= 5 || t == 0xE || t >= 0xFA) continue;   /* the types without an effect slot */
        if (k < 8 && t == 12 && o) {
            s_fx12[p][k].rec = o;
            s_fx12[p][k].list = MEM32(o + 0x40) ? table + MEM32(o + 0x40) : 0;
        }
        if (k < 8 && t == 0x11 && o) s_fx12[p][k].rec = o;   /* rb323: pauldron */
        k++;
    }
}
static void fx12_bone(uint32_t p, int bone, const float *v, float w, float *out)
{
    uint32_t m = MEM32(C_CLOTH_MAT_PTR) + (uint32_t)bone * 0x40u;
    (void)p;
    int i;
    for (i = 0; i < 3; i++)
        out[i] = v[0] * fx12_f(m + 4 * i) + v[1] * fx12_f(m + 0x10 + 4 * i) + v[2] * fx12_f(m + 0x20 + 4 * i)
               + w * fx12_f(m + 0x30 + 4 * i);
}
static void fx12_run(uint32_t p, Fx12 *e)
{
    uint32_t r = e->rec;
    int bone = MEM8(r), mode = MEM8(r + 1), nfr = MEM8(r + 2), loop = MEM8(r + 3), started = 0, i;
    float base[3], sp[3];
    if (bone >= 23 || !e->list) return;
    if (MEM8(C_FX_SEL + p) == 1) {
        if (!e->on) { for (i = 0; i < 16; i++) e->p[i].on = 0; e->timer = 0; started = 1; }
        e->on = 1;
    } else e->on = 0;
    if (!MEM8(C_FX_PAUSED)) {
        sp[0] = fx12_f(r + 0x30); sp[1] = fx12_f(r + 0x34); sp[2] = fx12_f(r + 0x38);
        fx12_bone(p, bone, sp, 1.0f, base);
        for (i = 0; i < 16; i++) {
            Fx12P *q = &e->p[i];
            float len;
            if (!q->on) continue;
            q->frame += fx12_f(r + 4);
            if ((int)q->frame >= nfr) {
                if (!loop) { q->on = 0; continue; }
                q->frame -= (float)nfr;
            }
            q->alpha += fx12_f(r + 0x1C);
            if (q->alpha < 0) { q->on = 0; continue; }
            q->scale += fx12_f(r + 0x14);
            if (q->scale < 0) { q->on = 0; continue; }
            q->pos[0] += q->vel[0]; q->pos[1] += q->vel[1]; q->pos[2] += q->vel[2];
            q->vel[1] += fx12_f(r + 0xC);
            len = sqrtf(q->vel[0] * q->vel[0] + q->vel[1] * q->vel[1] + q->vel[2] * q->vel[2]);
            if (len != 0) {
                float f = 1.0f - fx12_f(r + 0x24) / len;
                if (f < 0) f = 0;
                q->vel[0] *= f; q->vel[1] *= f; q->vel[2] *= f;
            }
        }
        if (e->on) {
            e->timer += 1.0f;
            if (fx12_f(r + 8) <= e->timer) {
                Fx12P *q = &e->p[e->next];
                e->timer -= fx12_f(r + 8);
                if (e->timer < 0) e->timer = 0;
                if (!q->on) {
                    int spread = MEM16(r + 0x2C) ? MEM16(r + 0x2C) : 1;
                    float s = fx12_f(r + 0x20), a1, a2, v[3];
                    q->on = 1; q->frame = 0;
                    q->alpha = fx12_f(r + 0x18); q->scale = fx12_f(r + 0x10);
                    e->next = (e->next + 1) & 15;
                    a1 = (float)(int16_t)(fx12_rand() % spread - (spread >> 1) + (int16_t)MEM16(r + 0x28)) * (6.2831853f / 65536.0f);
                    a2 = (float)(int16_t)(fx12_rand() % spread - (spread >> 1) + (int16_t)MEM16(r + 0x2A)) * (6.2831853f / 65536.0f);
                    v[0] = sinf(a2) * cosf(a1) * s; v[1] = sinf(a1) * s; v[2] = cosf(a2) * cosf(a1) * s;
                    if (mode == 1) {
                        memcpy(q->pos, sp, sizeof sp); memcpy(q->vel, v, sizeof v);
                    } else {
                        float k2 = 0.2f;   /* FUN_0004dea0: +0x24 */
                        memcpy(q->pos, base, sizeof base);
                        fx12_bone(p, bone, v, 0.0f, q->vel);
                        if (!started) {
                            q->vel[0] += (e->last[0] - base[0]) * k2;
                            q->vel[1] += (e->last[1] - base[1]) * k2;
                            q->vel[2] += (e->last[2] - base[2]) * k2;
                        }
                    }
                }
            }
        }
        memcpy(e->last, base, sizeof base);
    }
    {   /* draw */
        uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, si = edi;
        uint32_t mb = MEM32(C_CLOTH_MAT_PTR) + (uint32_t)bone * 0x40u;
        float cy, sy, cx, sx, ya, pa;
        int drew = 0;
        ya = (float)(int32_t)MEM32(C_CAM_YAW) * fx12_f(C_RAD_SCALE);
        pa = -(float)(int32_t)MEM32(C_CAM_PITCH) * fx12_f(C_RAD_SCALE);
        cy = cosf(ya); sy = sinf(ya); cx = cosf(pa); sx = sinf(pa);
        for (i = 0; i < 16; i++) {
            Fx12P *q = &e->p[i];
            float R[3][3], w[3];
            uint32_t ob, mat, a = C_WORK_MAT, idx;
            int j, k;
            if (!q->on) continue;
            idx = MEM16(e->list + 2u * ((uint32_t)(int)q->frame & 0xFF));
            if (idx >= 128) continue;
            ob = MEM32(C_FX_OBJS + p * 0x200u + idx * 4u);
            if (!ob) continue;
            if (!drew) {
                ecx = 0x40344; edx = 0x302; PUSH32(esp, 0);
                if (DOA3_IS_PAL()) { extern void eu_sub_001DE7F0(void); eu_sub_001DE7F0(); } else sub_001DDEB0();
                MEM32(C_BLEND_SRC) = 0x302;
                ecx = 0x40348; edx = 1; PUSH32(esp, 0);
                if (DOA3_IS_PAL()) { extern void eu_sub_001DE7F0(void); eu_sub_001DE7F0(); } else sub_001DDEB0();
                MEM32(C_BLEND_DST) = 1;
                drew = 1;
            }
            for (mat = ob + 0x60; MEM32(mat); mat += MEM32(mat + 4) * 4u) MEM32(mat + 8) = 0x00020002u;
            if (mode == 2) {
                for (j = 0; j < 3; j++) for (k = 0; k < 3; k++) R[j][k] = fx12_f(mb + 0x10u * (uint32_t)j + 4u * (uint32_t)k);
            } else {
                float r0[3] = { cy, 0, -sy }, r1[3] = { 0, 1, 0 }, r2[3] = { sy, 0, cy };
                for (k = 0; k < 3; k++) {
                    R[0][k] = r0[k];
                    R[1][k] = cx * r1[k] + sx * r2[k];
                    R[2][k] = cx * r2[k] - sx * r1[k];
                }
            }
            if (mode == 1) fx12_bone(p, bone, q->pos, 1.0f, w);
            else memcpy(w, q->pos, sizeof w);
            for (j = 0; j < 3; j++) {
                for (k = 0; k < 3; k++) fx12_w(a + 0x10u * (uint32_t)j + 4u * (uint32_t)k, R[j][k] * q->scale);
                MEM32(a + 0x10u * (uint32_t)j + 12u) = 0;
            }
            for (k = 0; k < 3; k++) fx12_w(a + 0x30u + 4u * (uint32_t)k, w[k]);
            fx12_w(a + 0x3Cu, 1.0f);
            {
                uint32_t al;
                memcpy(&al, &q->alpha, 4);
                PUSH32(esp, al);
                ecx = ob;
                PUSH32(esp, 0);
                if (DOA3_IS_PAL()) { extern void eu_sub_0017E600(void); eu_sub_0017E600(); } else sub_0017DD20();
            }
        }
        if (drew) {
            ecx = 0x40344; edx = 0x302; PUSH32(esp, 0);
            if (DOA3_IS_PAL()) { extern void eu_sub_001DE7F0(void); eu_sub_001DE7F0(); } else sub_001DDEB0();
            MEM32(C_BLEND_SRC) = 0x302;
            ecx = 0x40348; edx = 0x303; PUSH32(esp, 0);
            if (DOA3_IS_PAL()) { extern void eu_sub_001DE7F0(void); eu_sub_001DE7F0(); } else sub_001DDEB0();
            MEM32(C_BLEND_DST) = 0x303;
        }
        eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = si;
    }
}
/* rb323: DOA2U's cloth type 14 (renumbered 0x11 by the converter), a
 * pauldron: DOA2.xbe FUN_00056540. Record (0x30): +0 bone, +1 / +2 body
 * points (DOAU's 0x8793f0 table: bone positions; here the bones' world
 * origins), +4 object, +8 offset in the bone's frame, +0x18 lift, +0x1C
 * base yaw, +0x20 yaw limit, +0x24 / +0x28 / +0x2C X / Y / Z turns (65536 a
 * turn). The object sits at the offset; turned (yaw, clamped about the base)
 * toward the line from point +1 to point +2 when that line, lifted, points
 * up the bone, then tilted (Z) along it; then the fixed turns. Drawn with
 * DOA3's opaque object call (sub_0017D900 on the work matrix at 0xA49220,
 * as the hat, sub_00040D10). */
static void pd_rot(float M[4][4], int axis, int32_t ang)
{
    float a = (float)ang * (6.2831853f / 65536.0f), c = cosf(a), s_ = sinf(a), r[4];
    int k, i0 = axis == 0 ? 1 : 0, i1 = axis == 2 ? 1 : 2;
    /* DOA3's sub_0017D1F0 / 2E0 / 3A0 (row vectors, applied first):
     * X: r1 = c r1 + s r2, r2 = c r2 - s r1;  Y: r0 = c r0 - s r2,
     * r2 = s r0 + c r2;  Z: r0 = c r0 + s r1, r1 = c r1 - s r0 */
    for (k = 0; k < 4; k++) {
        if (axis == 1) { r[k] = c * M[0][k] - s_ * M[2][k]; M[2][k] = s_ * M[0][k] + c * M[2][k]; M[0][k] = r[k]; }
        else { r[k] = c * M[i0][k] + s_ * M[i1][k]; M[i1][k] = c * M[i1][k] - s_ * M[i0][k]; M[i0][k] = r[k]; }
    }
}
static int32_t pd_atan2(float y, float x)
{
    return (int32_t)lrintf(atan2f(y, x) * (65536.0f / 6.2831853f)) & 0xFFFF;
}
static void pd_run(uint32_t r)
{
    uint32_t base = MEM32(C_CLOTH_MAT_PTR), mb, ob;
    int bone = MEM8(r), pa = MEM8(r + 1), pb = MEM8(r + 2), i, j;
    float M[4][4], d[3], l[3], off[3];
    uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, si = edi;
    if (bone >= 23 || pa >= 23 || pb >= 23) return;
    ob = MEM32(C_CLOTH_OBJ_PTR) ? MEM32(MEM32(C_CLOTH_OBJ_PTR) + MEM32(r + 4) * 4u) : 0;
    if (!ob || MEM32(r + 4) >= 128) return;
    mb = base + (uint32_t)bone * 0x40u;
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) M[i][j] = fx12_f(mb + 0x10u * (uint32_t)i + 4u * (uint32_t)j);
    for (j = 0; j < 3; j++) d[j] = fx12_f(base + (uint32_t)pb * 0x40u + 0x30u + 4u * (uint32_t)j) - fx12_f(base + (uint32_t)pa * 0x40u + 0x30u + 4u * (uint32_t)j);
    for (i = 0; i < 3; i++) l[i] = d[0] * M[i][0] + d[1] * M[i][1] + d[2] * M[i][2];   /* in the bone's frame */
    off[0] = fx12_f(r + 8); off[1] = fx12_f(r + 12); off[2] = fx12_f(r + 16);
    for (j = 0; j < 3; j++) M[3][j] += off[0] * M[0][j] + off[1] * M[1][j] + off[2] * M[2][j];
    l[1] += fx12_f(r + 0x18);
    if (l[1] > 0.0f) {
        int32_t base_yaw = (int32_t)MEM32(r + 0x1C), lim = (int32_t)MEM32(r + 0x20), u, b;
        u = (-base_yaw - pd_atan2(l[2], l[0])) & 0xFFFF;
        if (u > 0x8000) u -= 0x10000;
        if (u > lim) u = lim; else if (u < -lim) u = -lim;
        u += base_yaw;
        pd_rot(M, 1, u);
        for (i = 0; i < 3; i++) l[i] = d[0] * M[i][0] + d[1] * M[i][1] + d[2] * M[i][2];
        l[1] += fx12_f(r + 0x18);
        b = pd_atan2(l[1], l[0]);
        pd_rot(M, 2, b);
        pd_rot(M, 1, -u);
    }
    pd_rot(M, 2, (int32_t)MEM32(r + 0x2C));
    pd_rot(M, 1, (int32_t)MEM32(r + 0x28));
    pd_rot(M, 0, (int32_t)MEM32(r + 0x24));
    for (i = 0; i < 4; i++) for (j = 0; j < 4; j++) fx12_w(C_WORK_MAT + 0x10u * (uint32_t)i + 4u * (uint32_t)j, M[i][j]);
    eax = ob;
    PUSH32(esp, 0);
    if (DOA3_IS_PAL()) { extern void eu_sub_0017E1E0(void); eu_sub_0017E1E0(); } else sub_0017D900();
    eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = si;
}
/* rollback.408: the second object call (out of the generated probe list;
 * rollback.483: its knife diagnostic is gone, the wrapper stays) */
void sub_0017EA20_gen(void);
void sub_0017EA20(void)
{
    extern volatile int g_fib_slice_due;
    extern void xbox_fiber_timeslice(void);
    sub_0017EA20_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_00041DC0_gen(void);
void sub_00041DC0(void)
{
    uint32_t slot = eax, p = MEM32(esp + 4);
    if (p < 4 && MEM8(slot) == 0x11) {
        uint32_t k = (slot - (C_CLOTH_BLKS + p * 0x216E0u + 0x259Cu)) / 0x178u;
        if (k < 8 && s_fx12[p][k].rec) pd_run(s_fx12[p][k].rec);
        esp += 4;
        return;
    }
    if (p < 4 && MEM8(slot) == 12) {
        uint32_t k = (slot - (C_CLOTH_BLKS + p * 0x216E0u + 0x259Cu)) / 0x178u;
        if (k < 8 && s_fx12[p][k].rec) fx12_run(p, &s_fx12[p][k]);
        esp += 4;   /* the return slot, as the original's ret */
        return;
    }
    if (DOA3_IS_PAL()) { extern void eu_sub_00041D90_gen(void); eu_sub_00041D90_gen(); }
    else sub_00041DC0_gen();
}
void sub_0003B120_gen(void);
void sub_0003B120(void)
{
    uint32_t slot = MEM32(esp + 4), table = MEM32(esp + 8);
    uint32_t xh = table ? xtb_header(table) : 0;
    if (xh && MEM32(xh) == 0x32425458u && MEM32(xh + 8) != table) {
        uint32_t scr = MEM32(xh + 8), at = table, o = scr, i, arg = esp + 8;
        while (MEM8(at) != 0xFF && at - table < 8 * 256u) { MEM32(o) = MEM32(at); MEM32(o + 4) = MEM32(at + 4); at += 8; o += 8; }
        for (i = 0; i < MEM32(xh + 4); i++, o += 8) { MEM32(o) = MEM32(xh + 16 + 8 * i); MEM32(o + 4) = MEM32(xh + 20 + 8 * i); }
        MEM32(o) = 0xFF; MEM32(o + 4) = xh - scr;
        MEM32(arg) = scr;
        if (DOA3_IS_PAL()) { extern void eu_sub_0003B0F0_gen(void); eu_sub_0003B0F0_gen(); }
        else sub_0003B120_gen();
        MEM32(arg) = table;
        fprintf(stderr, "[CLOTH] slot %u: %u DOA3 cutscene prop record(s) added to the setup\n", slot, MEM32(xh + 4));
        fflush(stderr);
    } else if (DOA3_IS_PAL()) { extern void eu_sub_0003B0F0_gen(void); eu_sub_0003B0F0_gen(); }
    else sub_0003B120_gen();
    if (slot < 4) {
        uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, si = edi;
        uint32_t h = table ? ovf_header(table) : 0, i, node;
        s_ovf[slot].n = 0;
        if (h && MEM32(h) == 0x3246564Fu && MEM32(h + 4) <= 256) {
            s_ovf[slot].rt = MEM32(h + 8);
            node = MEM32(h + 12);
            for (i = 0; i < MEM32(h + 4); i++) {
                eax = s_ovf[slot].rt + i * 0x68u;
                ecx = MEM32(h + 16 + 4 * i);
                PUSH32(esp, node);
                PUSH32(esp, 0);
                if (DOA3_IS_PAL()) { extern void eu_sub_0003BCB0(void); eu_sub_0003BCB0(); } else sub_0003BCE0();
                esp += 4;
                node += (eax & 0xFF) * 0x40u;
            }
            s_ovf[slot].n = MEM32(h + 4);
            fprintf(stderr, "[CLOTH] slot %u: %u chains past DOA3's 40 run from the costume's overflow list\n", slot, s_ovf[slot].n);
            fflush(stderr);
        }
        fx12_setup(slot, table);
        eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = si;
    }
}

/* rb317: DOA3 runs Zack's taunt particles (the antennae glow: a type-9 cloth
 * record, sub_00041E70, active while the selector byte 0x593020 + p is 1)
 * only in his costume 2: sub_0004A180's character-0 case tests the costume
 * byte at 0x58438D + p * 10 for 2. A converted DOA2U costume (0x40 and up)
 * whose cloth has a type-9 or (rb318) type-12 record (DOA2U zac02 / zac04 /
 * zac06) gets the same test:
 * the byte reads 2 for the call. */
/* rb320: DOA3 knows Gen Fu's hat by his costume number: sub_0001E060 (the
 * move condition that turns 2 2 F+P+K into the hat toss: Gen, costume 1,
 * hat not knocked off at 0x4DA15C + slot) and sub_00040E80 (the hat record
 * during the toss, move 0xEE, and the win pose putting it back on, 0xE3).
 * DOA2U's own test is a costume flag (section A type 0xC, DOA2.xbe
 * FUN_00110470). A converted DOA2U costume (0x40 and up) of Gen whose cloth
 * has a hat (type-0) record reads as costume 1 for those calls (fighters
 * at 0x59CF58 + i * 0x68: +1 character, +2 costume, +3 slot). */
static int gen_hat_fake(uint8_t saved[2])
{
    int i, m = 0;
    for (i = 0; i < 2; i++) {
        uint32_t f = C_FIGHT_REC + (uint32_t)i * 0x68u, slot = MEM8(f + 3);
        if (MEM8(f + 1) == 6 && MEM8(f + 2) >= 0x40 && slot < 4 && MEM8(C_CLOTH_BLKS + slot * 0x216E0u + 4) > 0) {
            saved[i] = MEM8(f + 2); MEM8(f + 2) = 1; m |= 1 << i;
        }
    }
    return m;
}
static void gen_hat_restore(int m, const uint8_t saved[2])
{
    int i;
    for (i = 0; i < 2; i++) if (m & (1 << i)) MEM8(C_FIGHT_REC + (uint32_t)i * 0x68u + 2) = saved[i];
}
void sub_0001E060_gen(void);
void sub_0001E060(void)
{
    uint8_t sv[2];
    int m = gen_hat_fake(sv);
    if (DOA3_IS_PAL()) { extern void eu_sub_0001E080_gen(void); eu_sub_0001E080_gen(); }
    else sub_0001E060_gen();
    gen_hat_restore(m, sv);
}
void sub_00040E80_gen(void);
void sub_00040E80(void)
{
    uint8_t sv[2];
    int m = gen_hat_fake(sv);
    if (DOA3_IS_PAL()) { extern void eu_sub_00040E50_gen(void); eu_sub_00040E50_gen(); }
    else sub_00040E80_gen();
    gen_hat_restore(m, sv);
}
void sub_0004A180_gen(void);
void sub_0004A180(void)
{
    uint32_t p = ecx, a = C_ZACK_INFO + p * 10u;
    uint8_t co = 0;
    int fake = 0;
    if (p < 4 && MEM8(a) == 0 && MEM8(a + 1) >= 0x40) {
        uint32_t blk = C_CLOTH_BLKS + p * 0x216E0u, k, n = MEM8(blk + 5);
        for (k = 0; k < n && k < 16; k++)
            if (MEM8(blk + 0x259Cu + k * 0x178u) == 9 || MEM8(blk + 0x259Cu + k * 0x178u) == 12) { fake = 1; break; }
        if (fake) { co = MEM8(a + 1); MEM8(a + 1) = 2; }
    }
    if (DOA3_IS_PAL()) { extern void eu_sub_0004A160_gen(void); eu_sub_0004A160_gen(); }
    else sub_0004A180_gen();
    if (fake) MEM8(a + 1) = co;
}
static void cloth_overflow_run(unsigned slot)
{
    uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, si = edi;
    uint32_t blk = C_CLOTH_BLKS + slot * 0x216E0u, i;
    if (MEM8(blk) & 1) {
        for (i = 0; i < s_ovf[slot].n; i++) {
            esi = s_ovf[slot].rt + i * 0x68u; ebx = blk;
            PUSH32(esp, 0);
            if (DOA3_IS_PAL()) { extern void eu_sub_0003BDA0(void); eu_sub_0003BDA0(); } else sub_0003BDD0();
        }
    } else {
        ecx = s_ovf[slot].rt; eax = s_ovf[slot].n;
        PUSH32(esp, 0);
        if (DOA3_IS_PAL()) { extern void eu_sub_0003C050(void); eu_sub_0003C050(); } else sub_0003C080();
    }
    eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = si;
}

/* 0x3B850(fighter, slot): one fighter's cloth for the frame (blocks at
 * 0x4E0758 + slot * 0x216E0, bone-to-world matrices at 0x590850 + fighter *
 * 0x5C0). Debug > Show cloth colliders (1.0.4): after the game's body, the
 * fighter's collision lists (type-1 chains: runtime +0x4C, 0x68 each from
 * +0xC, count at +2; type-2 grids: +0x26C, 0x280 each from +0x104C, count
 * at +3) are copied with their bones' matrices for the overlay. Read only,
 * and only while the option is on. */
void sub_0003B850_gen(void);
extern volatile LONG g_doa3_frame_paused;
static SRWLOCK s_cloth_lock = SRWLOCK_INIT;
static ClothCollider s_cloth[4][CLOTH_DEBUG_MAX / 4];
static int s_cloth_n[4];
static unsigned long long s_cloth_t[4];
static void cloth_capture(unsigned fighter, unsigned slot)
{
    uint32_t blk = 0x4E0758u + slot * 0x216E0u, bones = 0x590850u + fighter * 0x5C0u;
    uint32_t seen[96];
    unsigned char seen_kind[96], seen_index[96], seen_more[96];
    int nseen = 0, n = 0, kind, i, s;
    ClothCollider tmp[CLOTH_DEBUG_MAX / 4];
    /* each list once, with the first piece using it and how many more do */
    for (kind = 0; kind < 2; kind++) {
        int cnt = MEM8(blk + (kind ? 3u : 2u));
        for (i = 0; i < cnt && i < 40; i++) {
            uint32_t list = kind ? MEM32(blk + 0x104Cu + (uint32_t)i * 0x280u + 0x26Cu)
                                 : MEM32(blk + 0xCu + (uint32_t)i * 0x68u + 0x4Cu);
            int k, dup = -1;
            if (!list || list >= 0x04000000u) continue;
            for (k = 0; k < nseen; k++) if (seen[k] == list) dup = k;
            if (dup >= 0) { if (seen_more[dup] < 255) seen_more[dup]++; continue; }
            if (nseen >= 96) continue;
            seen[nseen] = list; seen_kind[nseen] = (unsigned char)kind;
            seen_index[nseen] = (unsigned char)i; seen_more[nseen] = 0; nseen++;
        }
    }
    for (i = 0; i < (int)s_ovf[slot].n && i < 200; i++) {   /* rb310: overflow chains (40 on) */
        uint32_t list = MEM32(s_ovf[slot].rt + (uint32_t)i * 0x68u + 0x4Cu);
        int k, dup = -1;
        if (!list || list >= 0x04000000u) continue;
        for (k = 0; k < nseen; k++) if (seen[k] == list) dup = k;
        if (dup >= 0) { if (seen_more[dup] < 255) seen_more[dup]++; continue; }
        if (nseen >= 96) continue;
        seen[nseen] = list; seen_kind[nseen] = 0;
        seen_index[nseen] = (unsigned char)(40 + i); seen_more[nseen] = 0; nseen++;
    }
    for (s = 0; s < nseen; s++) {
        uint32_t list = seen[s];
        int e;
        for (e = 0; e < 32 && MEM8(list + 1) != 0xFF; e++, list += 0x1C) {
            unsigned bone = MEM8(list), q;
            if ((bone >= 23 && bone != 0xFF) || n >= CLOTH_DEBUG_MAX / 4) continue;
            for (q = 0; q < 16; q++)   /* bone 0xFF: world space */
                tmp[n].m[q] = bone == 0xFF ? (q % 5 ? 0.0f : 1.0f)
                                           : MEMF(bones + bone * 0x40u + q * 4u);
            for (q = 0; q < 6; q++) tmp[n].p[q] = MEMF(list + 4u + q * 4u);
            tmp[n].shape = MEM8(list + 1);
            tmp[n].player = (unsigned char)fighter;
            tmp[n].bone = (unsigned char)bone;
            tmp[n].kind = seen_kind[s];
            tmp[n].index = seen_index[s];
            tmp[n].shared = seen_more[s];
            n++;
        }
    }
    AcquireSRWLockExclusive(&s_cloth_lock);
    memcpy(s_cloth[slot], tmp, sizeof(ClothCollider) * (size_t)n);
    s_cloth_n[slot] = n;
    s_cloth_t[slot] = GetTickCount64();
    ReleaseSRWLockExclusive(&s_cloth_lock);
}
void sub_0003B850(void)
{
    unsigned fighter = MEM8(esp + 4), slot = MEM8(esp + 8);
    if (DOA3_IS_PAL()) { extern void eu_sub_0003B820_gen(void); eu_sub_0003B820_gen(); }
    else sub_0003B850_gen();
    if (slot < 4 && s_ovf[slot].n) cloth_overflow_run(slot);   /* rb310 */
    if ((combat_debug_flags() & COMBAT_CLOTH) && slot < 4 && fighter < 4)
        cloth_capture(fighter, slot);   /* host code: guest registers untouched */
}
int cloth_debug_snapshot(ClothCollider *out, int max, float matrix[16])
{
    int s, n = 0;
    unsigned long long now = GetTickCount64();
    unsigned q;
    if (!(combat_debug_flags() & COMBAT_CLOTH)) return 0;
    AcquireSRWLockShared(&s_cloth_lock);
    for (s = 0; s < 4; s++) {
        int k;
        /* Kept while held (frame advance or the game's pause), which
         * stops the cloth calls; otherwise stale lists expire. */
        if (!s_cloth_t[s] || (now - s_cloth_t[s] > 250 && !g_doa3_frame_paused &&
            !(MEM8(0x5A27A0) == 1 && MEM8(0x596A37) == 1))) continue;
        for (k = 0; k < s_cloth_n[s] && n < max; k++) out[n++] = s_cloth[s][k];
    }
    ReleaseSRWLockShared(&s_cloth_lock);
    for (q = 0; q < 16; q++) matrix[q] = MEMF(0x598C30u + q * 4u);
    return n;
}

void sub_000437A0_gen(void);
void sub_0017E1D0(void);
void sub_000437A0(void)
{
    uint32_t e = edi, obj, sa, sb, sc, sd, ss, si, sp;
    float m[16], sc_ = 1.01f, a = 1.0f;
    int k, r;
    if (MEM8(e) != 4) {
        if (DOA3_IS_PAL()) { extern void eu_sub_00043780_gen(void); eu_sub_00043780_gen(); }
        else sub_000437A0_gen();
        return;
    }
    MEM8(e) = 5;
    if (DOA3_IS_PAL()) { extern void eu_sub_00043780_gen(void); eu_sub_00043780_gen(); }
    else sub_000437A0_gen();
    MEM8(e) = 4;
    obj = eax;   /* sub_000456A0's object, left in eax by the body */
    if (!obj) return;
    sa = eax; sb = ebx; sc = ecx; sd = edx; ss = esi; si = edi;
    for (k = 0; k < 16; k++) m[k] = MEMF(C_WORK_MAT + 4u * k);
    for (k = 0; k < 7; k++) {
        int pass;
        for (r = 0; r < 16; r++) MEMF(C_WORK_MAT + 4u * r) = r < 12 ? m[r] * sc_ : m[r];
        for (pass = 0; pass < 2; pass++) {
            union { float f; uint32_t u; } af;
            af.f = a;
            sp = esp;
            eax = obj;
            PUSH32(esp, (uint32_t)pass); PUSH32(esp, af.u);
            PUSH32(esp, 0);
            if (DOA3_IS_PAL()) { extern void eu_sub_0017EAB0(void); eu_sub_0017EAB0(); } else sub_0017E1D0();
            esp = sp;
        }
        sc_ += 0.07f; a *= 0.6f;
    }
    for (k = 0; k < 16; k++) MEMF(C_WORK_MAT + 4u * k) = m[k];
    eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = si;
}

void sub_0003DE90_gen(void);
static int cloth_has_turned(uint32_t rec)
{
    uint32_t ol = MEM32(rec + 0x27C), n = (uint32_t)MEM8(rec + 5) * MEM8(rec + 6), k;
    if (!ol || !MEM32(rec + 0x268)) return 0;
    for (k = 0; k < n; k++) {
        while (MEMF(ol) != 999.0f) { if (MEMF(ol + 12) == 1.0f) return 1; ol += 16; }
        ol += 16;
    }
    return 0;
}
static int unit3(float *v)
{
    float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    if (!(l > 1e-12f)) return 0;
    v[0] /= l; v[1] /= l; v[2] /= l;
    return 1;
}
static void cloth_turn_offsets(uint32_t rec, uint32_t obj)
{
    enum { MAXN = 1024 };
    static float T[MAXN][3];
    int cols = MEM8(rec + 5), rows = MEM8(rec + 6), n = cols * rows, c, r, k;
    uint32_t ol = MEM32(rec + 0x27C), vl = MEM32(rec + 0x268), vbp, slot;
    if (rows < 2 || n > MAXN) return;
    for (c = 0; c < cols; c++) {
        uint32_t p0 = C_CLOTH_GRID_TMP + 16u * (uint32_t)(c * rows);
        for (r = 0; r < rows; r++) {
            uint32_t a = r < rows - 1 ? p0 + 16u * (uint32_t)(r + 1) : p0 + 16u * (uint32_t)r;
            uint32_t b = r < rows - 1 ? p0 : p0 + 16u * (uint32_t)(r - 1);
            for (k = 0; k < 3; k++) T[c * rows + r][k] = MEMF(a + 4u * k) - MEMF(b + 4u * k);
        }
    }
    /* the vertex buffer, locked as DOA3's body does (Lock(vb, 0, 0, &p, 0x20)) */
    esp -= 4; slot = esp; MEM32(slot) = 0;
    PUSH32(esp, 0x20); PUSH32(esp, slot); PUSH32(esp, 0); PUSH32(esp, 0); PUSH32(esp, MEM32(obj + 0x14));
    PUSH32(esp, 0);
    if (DOA3_IS_PAL()) { extern void eu_sub_001DE700(void); eu_sub_001DE700(); } else sub_001DDDC0();
    vbp = MEM32(slot); esp += 4;
    if (!vbp) return;
    for (k = 0; k < n; k++) {
        uint32_t pn = C_CLOTH_GRID_TMP + 16u * (uint32_t)k, w;
        float A[3], B[3], C[3];
        int ok;
        if (MEMF(ol) == 999.0f) { ol += 16; continue; }
        A[0] = -T[k][0]; A[1] = -T[k][1]; A[2] = -T[k][2];
        B[0] = 0.0f; B[1] = T[k][2]; B[2] = -T[k][1];
        ok = unit3(A) && unit3(B);
        C[0] = A[1] * B[2] - A[2] * B[1];
        C[1] = A[2] * B[0] - A[0] * B[2];
        C[2] = A[0] * B[1] - A[1] * B[0];
        w = MEM32(vl);
        for (;;) {
            float ox = MEMF(ol), oy = MEMF(ol + 4), oz = MEMF(ol + 8);
            int mine = ok && MEMF(ol + 12) == 1.0f;
            float px = MEMF(pn) + ox * C[0] + oy * A[0] + oz * B[0];
            float py = MEMF(pn + 4) + ox * C[1] + oy * A[1] + oz * B[1];
            float pz = MEMF(pn + 8) + ox * C[2] + oy * A[2] + oz * B[2];
            if (w != 0xFFFFFFFFu) {
                uint32_t bit;
                do {
                    bit = w & 1;
                    if (mine) { MEMF(vbp + w - bit) = px; MEMF(vbp + w - bit + 4) = py; MEMF(vbp + w - bit + 8) = pz; }
                    vl += 4; w = MEM32(vl);
                } while (bit);
            }
            ol += 16;
            if (MEMF(ol) == 999.0f) break;
        }
        ol += 16;
    }
}
/* rb305: a DOA2U type-5 record (thigh/shin jiggle) whose points are
 * simulated in one bone's frame but written into another bone's object
 * (zac07's and bas05's lower pant legs: thigh records, shin objects). The
 * converter marks it in byte 1 (0x80 | the object's bone, DOA3 leaves it
 * 0); after DOA3's write (sub_00043CC0: the record's inverse bone matrix,
 * then the +0x24 vertex list, bit 0 = more vertices for the same point),
 * each written position turns from the record's frame to the object's:
 * R_object R_record^T, the two DOAU -> DOA3 limb frames. */
void sub_00043CC0_gen(void);
void sub_00043CC0(void)
{
    uint32_t rt = eax, hdr = MEM32(esp + 4), rec = MEM32(rt + 4);
    uint32_t mark = rec ? MEM8(rec + 1) : 0;
    if (DOA3_IS_PAL()) { extern void eu_sub_00043CA0_gen(void); eu_sub_00043CA0_gen(); }
    else sub_00043CC0_gen();
    if (mark & 0x80) {
        uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, si = edi;
        float Ro[9], Rr[9], M[9];
        uint32_t slot, vbp, list = MEM32(rec + 0x24), w, k, cnt = MEM16(rt);
        int i, j;
        doa2u_limb_frame((int)(mark & 0x7F), Ro);
        doa2u_limb_frame((int)MEM8(rec), Rr);
        for (i = 0; i < 3; i++) for (j = 0; j < 3; j++)
            M[3 * i + j] = Ro[3 * i] * Rr[3 * j] + Ro[3 * i + 1] * Rr[3 * j + 1] + Ro[3 * i + 2] * Rr[3 * j + 2];
        esp -= 4; slot = esp; MEM32(slot) = 0;
        PUSH32(esp, 0x20); PUSH32(esp, slot); PUSH32(esp, 0); PUSH32(esp, 0); PUSH32(esp, MEM32(hdr + 0x14));
        PUSH32(esp, 0);
        if (DOA3_IS_PAL()) { extern void eu_sub_001DE700(void); eu_sub_001DE700(); } else sub_001DDDC0();
        vbp = MEM32(slot); esp += 4;
        if (vbp && list) {
            w = MEM32(list);
            for (k = 0; k < cnt; k++) {
                uint32_t bit;
                if (w == 0xFFFFFFFFu) continue;
                do {
                    uint32_t a;
                    float x0, y0, z0;
                    bit = w & 1;
                    a = vbp + w - bit;
                    x0 = MEMF(a); y0 = MEMF(a + 4); z0 = MEMF(a + 8);
                    MEMF(a) = M[0] * x0 + M[1] * y0 + M[2] * z0;
                    MEMF(a + 4) = M[3] * x0 + M[4] * y0 + M[5] * z0;
                    MEMF(a + 8) = M[6] * x0 + M[7] * y0 + M[8] * z0;
                    list += 4; w = MEM32(list);
                } while (bit);
            }
        }
        eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = si;
    }
}
void sub_0003DE90(void)
{
    uint32_t rec = MEM32(esp + 4), obj = MEM32(esp + 12);
    int turned = cloth_has_turned(rec);
    if (DOA3_IS_PAL()) { extern void eu_sub_0003DE60_gen(void); eu_sub_0003DE60_gen(); }
    else sub_0003DE90_gen();
    if (turned) {
        uint32_t sa = eax, sb = ebx, sc = ecx, sd = edx, ss = esi, si = edi;
        cloth_turn_offsets(rec, obj);
        eax = sa; ebx = sb; ecx = sc; edx = sd; esi = ss; edi = si;
    }
}

void sub_000CD110_gen(void);
void sub_000CD110(void)
{
    uint32_t slot = eax & 0xFF, ch = edx & 0xFF, port = ecx;
    if (DOA3_IS_PAL()) { extern void eu_sub_000CD1B0_gen(void); eu_sub_000CD1B0_gen(); }
    else sub_000CD110_gen();
    if (ch <= 0x18 && port < 4) {
        uint32_t v = disc_variants(ch, slot), btn = MEM8(C_SEL_BTNS + 1 + port * 8), want;
        int lt = (MEM32(C_PAD_AGG + port * 0x2C) & 0x4000u) != 0;
        want = lt ? 3 : (btn & 4) ? 1 : (btn & 8) ? 2 : 0;
        if (want && want >= v && doa3_opt_costume(ch, slot, want) >= 0)   /* 1.0.4: v 0 = DOA2U */
            eax = (eax & ~0xFFu) | want;
        else if (d2_of_slot(ch, slot) >= 0)
            eax &= ~0xFFu;   /* 1.0.4: a DOA2U costume without that alternate: the costume */
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* 2.0.1.18: Story's outfit easter eggs. 0x7DDE0(cl = the player's costume
 * id, [esp+4] = the player's character, [esp+8] = an opponent's) -> the
 * costume that opponent wears for the player's outfit (Hayate's COS.3 ->
 * Hayabusa's COS.3; Ayane's COS.3 -> Kasumi hair down), or 0xFF. It finds
 * the player's outfit by its costume slot (0xCD900), and a costume of a new
 * slot (DOA2U, DOA3++, a storage costume) has a slot number past the disc
 * costumes the player has unlocked: the number a locked disc costume would
 * have (Matt: Hayate in a 3++ costume listed third, his disc COS.3 locked,
 * met Hayabusa in COS.3). 2.0.1.19 (Matt): only the disc costumes and their
 * colours (ids below 0x40) are the tables' outfits; any other costume (DOA2U,
 * DOA3++, storage, also one worn on a disc costume's button) gets 0xFF and
 * the Story table keeps its own costume. One exception: DOA2U's school
 * uniform aya03 (and its colour aya04) is Ayane's disc COS.3 outfit, so it
 * counts as that costume (Matt: the same pick as DOA3 aya03 / aya04).
 * 2.1.0.76 (Matt, from Gultigargar): a second one: a costume worn on a
 * button of Hayate's (0x0B, "nin") disc COS.3, DOA3++'s ninD3 on X, is that
 * outfit's colour, so it counts as his disc COS.3 (its first disc id) and
 * Hayabusa still wears his COS.3. Only Hayate's COS.3: no general rule.
 * (Its esp-probe wrapper is removed.) */
void sub_0007DDE0_gen(void);
void sub_0007DDE0(void)
{
    uint32_t ch = MEM8(esp + 4), cos = ecx & 0xFF, a;
    int i;
    if (ch <= 0x18 && cos >= 0x40 && cos != 0xFF) {
        static int s_log;
        uint32_t grp = MEM8(C_CHAR_GROUP + ch), slot, alt;
        if (ch == 0x0D && d2_lookup(ch, cos, &i, &a) && pp_row(grp, i) < 0 &&
            doa2u_number((int)grp, i) == 0x03 && a <= 1) {
            ecx = (ecx & ~0xFFu) | (a ? 0x04u : 0x03u);   /* DOA3 aya03 / aya04 */
            if (DOA3_IS_PAL()) { extern void eu_sub_0007DCA0_gen(void); eu_sub_0007DCA0_gen(); }
            else sub_0007DDE0_gen();
            return;
        }
        if (ch == 0x0B && doa3_opt_lookup(ch, cos, &slot, &alt) && slot == 2 && alt &&
            disc_variants(ch, 2)) {   /* 2.1.0.76: Hayate's COS.3 button */
            uint32_t vt = MEM32(C_DISC_VARIANTS + ch * 4), ct = MEM32(C_DISC_IDS + ch * 4);
            ecx = (ecx & ~0xFFu) | MEM8(ct + MEM8(vt) + MEM8(vt + 1));   /* COS.3's first disc id */
            if (DOA3_IS_PAL()) { extern void eu_sub_0007DCA0_gen(void); eu_sub_0007DCA0_gen(); }
            else sub_0007DDE0_gen();
            return;
        }
        if (s_log < 8) {
            s_log++;
            fprintf(stderr, "[STORY] character %02X costume %02X is not a disc costume: no outfit easter egg\n", ch, cos);
            fflush(stderr);
        }
        eax = (eax & ~0xFFu) | 0xFF;
        esp += 4;   /* ret (the caller pops the arguments) */
        return;
    }
    if (DOA3_IS_PAL()) { extern void eu_sub_0007DCA0_gen(void); eu_sub_0007DCA0_gen(); }
    else sub_0007DDE0_gen();
}
/* 0xCD900(cl = character, [esp+4] = costume id, [esp+8] = option out) ->
 * costume slot. A storage-option id maps back to its disc costume + button. */
void sub_000CD900_gen(void);
void sub_000CD900(void)
{
    uint32_t ch = ecx & 0xFF, id = MEM8(esp + 4), out = MEM32(esp + 8), slot, alt;
    if (ch <= 0x18 && id >= 0x40 && id != 0xFF &&
        doa3_opt_lookup(ch, id, &slot, &alt)) {
        if (out) MEM8(out) = (uint8_t)alt;
        eax = slot;
        esp += 4;
        return;
    }
    if (DOA3_IS_PAL()) { extern void eu_sub_000CD9A0_gen(void); eu_sub_000CD9A0_gen(); }
    else sub_000CD900_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* DOA3 0.1.32: Random on Character Select without Ein.
 * 0xCD9E0 builds the grid: with Random allowed (state +0x1D8, 0 on Story's
 * select) and Ein unlocked (0x5A0B47) it uses all 18 cells of the table
 * 0x29CA60 (10 bytes per cell, byte 0 = character, 3 = Ein, 0xFF = Random);
 * otherwise 16 cells, leaving out Ein and Random. The select code already
 * handles a cell whose character is 0xFE as a locked slot: drawn with the
 * lock sprite 0x313 (texture 7 of the chr_sel sprite file, 0xCF9C2),
 * refused with sound 0x29 (0xCB614), skipped by Random (0xCCA3F). So with
 * Random allowed and Ein locked, Ein's cell (8, byte 0x29CAB0) is set to
 * 0xFE and the 18-cell grid is used. Every other call puts the 3 back.
 * Hand edits in gen/recomp_0003.c call these. */
#define EIN_CELL_CHAR 0x29CAB0u
uint8_t doa3_ein_grid_gate(uint8_t ein_unlocked)
{
    if (!ein_unlocked) {
        if (MEM8(EIN_CELL_CHAR) != 0xFE) {
            fprintf(stderr, "[SELECT] Ein locked: Random shown, Ein's slot locked\n");
            fflush(stderr);
        }
        MEM8(EIN_CELL_CHAR) = 0xFE;
        return 1;
    }
    MEM8(EIN_CELL_CHAR) = 3;
    return ein_unlocked;
}
void doa3_ein_grid_restore(void)
{
    MEM8(EIN_CELL_CHAR) = 3;
}

/* 0.2.7: dip switches "Only show round's replay / winner on final round".
 * Round flow (0x72F50, state 0x5B1424 = phase 0x596A37): 1 fight, 2 KO,
 * 3 replay, 4 round result. The KO winner's round count is raised as the
 * phase goes to 2 (0x737F5..0x73857: side records 0x59CF58 + side * 0x68,
 * +0x60 = rounds won); rounds to win are 0x588837. The match is decided
 * when a side has reached that count.
 *  - Replay: when the KO phase ends (0x73F5D) the game already goes straight
 *    to phase 4 without a replay in some cases (Team Battle, Survival,
 *    draws, ...): call B3950, phase 4 (0x73F70). A round that does not
 *    decide the match now takes that path.
 *  - Winner: phase 4's pose loop (0x75311..0x75584) counts ebp frames down
 *    and leaves to 0x7558A early when 0x7DC00 sees a skip press. A round
 *    that does not decide the match now leaves before the loop's first
 *    frame, the same exit. Hand edits in gen/recomp_0001.c call these. */
static int round_decides_match(void)
{
    unsigned need = MEM8(0x588837), w0 = MEM8(0x59CFB8), w1 = MEM8(0x59D020);
    return need == 0 || w0 >= need || w1 >= need;
}
int doa3_round_skip_replay(void)
{
    if (DOA3_IS_PAL()) return 0;
    int skip = dip_get(DIP_REPLAY_FINAL_ONLY) && !round_decides_match();
    fprintf(stderr, "[ROUND] KO ends: mode %u, rounds won %u-%u of %u -> %s\n", MEM8(0x5A2858),
            MEM8(0x59CFB8), MEM8(0x59D020), MEM8(0x588837), skip ? "replay skipped" : "game decides");
    fflush(stderr);
    return skip;
}
/* 0.2.9: skipping only the pose loop still showed the round result banner
 * for a frame: phase 4 sets it up before the loop (0x7502E: banner id
 * 0x588836 = 8/9/0xB, then the announcer call 0x1C7920 with 0x800A/B/6)
 * and sleeps a frame (0x7509A). A skipped round now takes the game's own
 * no-banner path there (0x7501E: phase 4, banner 0xFF, no call; used for
 * Team Battle and a few special opponents) as well. */
/* 0.2.11: and with the banner and both of phase 4's sleeps gone, one frame
 * of the pose scene (the winner's camera, set up before the pose loop) was
 * still presented: the one between the end of phase 4's task and the next
 * round's setup. While a skipped round is in phase 4 (0x596A37 == 4) the
 * frames are rendered as usual but not presented, so the screen keeps the
 * KO frame until the next round's Get Ready, as with the replay skip. */
int g_round_hold;
static void round_hold_begin(int skip)
{
    if (skip && !g_round_hold) {
        g_round_hold = 1;
        fprintf(stderr, "[ROUND] holding the KO frame until the next round (frame %u)\n", g_doa3_frames_presented);
        fflush(stderr);
    }
}
/* Called once per frame before it is presented: 1 = do not present it. */
static int round_hold_frame(void)
{
    if (DOA3_IS_PAL() || !g_round_hold) return 0;
    if (MEM8(0x596A37) == 4) return 1;
    g_round_hold = 0;
    fprintf(stderr, "[ROUND] next round shown (frame %u)\n", g_doa3_frames_presented);
    fflush(stderr);
    return 0;
}
int doa3_round_skip_winner_banner(void)
{
    if (DOA3_IS_PAL()) return 0;
    int skip = dip_get(DIP_WINNER_FINAL_ONLY) && !round_decides_match();
    round_hold_begin(skip);
    fprintf(stderr, "[ROUND] round result: mode %u, rounds won %u-%u of %u -> %s\n", MEM8(0x5A2858),
            MEM8(0x59CFB8), MEM8(0x59D020), MEM8(0x588837), skip ? "banner and winner pose skipped" : "shown");
    fflush(stderr);
    return skip;
}
int doa3_round_skip_winner(void)
{
    if (DOA3_IS_PAL()) return 0;
    int skip = dip_get(DIP_WINNER_FINAL_ONLY) && !round_decides_match();
    round_hold_begin(skip);
    return skip;
}

/* DOA3 0.1.31: dip switch "Random is default stage option".
 * Stage Select init (0xD8470) takes the starting cursor as its argument;
 * every caller passes the constant 2 (Beach (Day)) except the one at
 * 0xCADAC, which passes the remembered stage (state +0x1EA) and sets
 * g_stage_cursor_keep first. The cursor byte is 0x9B7BAA, indexing the
 * order list 0x9B76C4[0x29CA5A]; table entry 0x0E is Random, which the
 * init appends at the end of the list. Called after the list is built. */
/* 0.2.9/0.2.10: Team Battle. The cursor the screen draws and confirms is
 * the select state's +0x1EA (state 0x9B79C0, so +0x1EA is 0x9B7BAA, which
 * D8470 sets from the cursor returned here; highlight 0xD2760: (+0x1EA -
 * carousel first 0x9B78F4) * 0x71; confirm 0xD586D). In Team Battle the
 * Stage Select is set up from inside the mode setup 0xD65A0, whose common
 * tail (0xD6750) then writes +0x1EA = 2 again and +0x1F4 = that entry's
 * stage: the carousel (stage list 0x29CA56: 5 Tag stages + Random) was
 * centred on Random while the P1 highlight sat on Pancratium, one slot past
 * the right edge. When the switch picked Random during a mode setup, the
 * wrapper puts +0x1EA and +0x1F4 back on Random after that tail. */
int g_stage_cursor_keep;
static int s_setup_random = -1;   /* Random's index, if picked during 0xD65A0 */
static int s_keep_row = -1;       /* the row at the cursor asked for, before the list is built again */
void sub_000D8470_gen(void);
void sub_000D8470(void)
{
    s_keep_row = d2s_stage_list_row(MEM8(esp + 4));
    CALL_GEN(000D8470, 000D8530);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
uint8_t doa3_stage_initial_cursor(uint8_t cur)
{
    int keep = g_stage_cursor_keep;
    unsigned n, i;
    g_stage_cursor_keep = 0;
    if (keep) {   /* 2026-12-23: the remembered stage, not its number: the DOA2U stage switch may have changed the list */
        int at = d2s_stage_list_find(s_keep_row);
        return at >= 0 ? (uint8_t)at : cur;
    }
    if (cur != 2 || !dip_get(DIP_RANDOM_STAGE_DEFAULT)) return cur;
    n = MEM8(DOA3_VA(0x29CA5A));
    if (n > 48) n = 48;   /* rollback.488: the imported stages make the list longer (d2s_stage_list) */
    for (i = 0; i < n; i++)
        if (MEM8(DOA3_VA(0x9B76C4) + i) == 0x0E) {
            s_setup_random = (int)i;
            return (uint8_t)i;
        }
    return cur;
}
void sub_000D65A0_gen(void);
void sub_000D65A0(void)
{
    uint32_t st = MEM32(esp + 4);
    s_setup_random = -1;
    CALL_GEN(000D65A0, 000D6660);
    if (s_setup_random >= 0 && st && MEM8(st + 0x1EA) != (uint8_t)s_setup_random) {
        uint8_t i = (uint8_t)s_setup_random;
        static unsigned s_logged;
        if (s_logged++ < 8) {
            fprintf(stderr, "[STAGE] mode setup reset the cursor to %u; back on Random (%u)\n", MEM8(st + 0x1EA), i);
            fflush(stderr);
        }
        MEM8(st + 0x1EA) = i;
        MEM32(st + 0x1F4) = MEM8((uint32_t)MEM8(DOA3_VA(0x9B76C4) + i) * 16u + g_stage_rows + 1u);
    }
    s_setup_random = -1;
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* rollback.480: DOA2U's Yozakura as stage 0x58 (yozakura.c): its ground,
 * its load setup and its update and draw, on the stage id. */
void sub_000DBA40_gen(void);
void sub_000DBA40(void)
{
    CALL_GEN(000DBA40, 000DBAD0);
    d2s_after_floor();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* LoadFile (EAX the file id, the buffer on the stack): Yozakura's sound bank is a T: file */
void sub_00085C40_gen(void);
void sub_00085C40(void)
{
    d2s_load_file();
    CALL_GEN(00085C40, 00085D30);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* PlayFootstepSE (ECX the fighter, AX the type): DOA2U's on Yozakura */
void sub_00099B30_gen(void);
void sub_00099B30(void)
{
    if (d2s_footstep()) esp += 4;
    else CALL_GEN(00099B30, 00099C80);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* PlayBodyFallSoundEffect (ECX the fighter, AX the type): DOA3's own, then on
 * an imported stage DOA2U's second sound for the surface (d2s.c) */
void sub_00099A40_gen(void);
void sub_00099A40(void)
{
    uint32_t f = ecx;
    CALL_GEN(00099A40, 00099B90);
    d2s_body_fall(f);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_000E8A70_gen(void);
void sub_000E8A70(void)
{
    if (!d2s_stage_loaded()) CALL_GEN(000E8A70, 000E8A00);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_000E8590_gen(void);
void sub_000E8590(void)
{
    { void d2s_states_check(void); d2s_states_check(); }   /* testing: DOA3_YOZTEST_STATES */
    if (!d2s_draw_current()) CALL_GEN(000E8590, 000E8520);
}
/* rollback.490: the fight-list builders (StoryModeInit, SetupTagBattleFights,
 * SetupTimeAttackTagFights, SetupSurvivalFights). The first fight's stage is
 * read from the list in the frame it is built, so a stage test puts its stage
 * there at once (d2s_test_fight_list; nothing outside DOA3_YOZAKURA_STORY). */
void sub_00076E50_gen(void);
void sub_00077390_gen(void);
void sub_000776D0_gen(void);
void sub_00077A70_gen(void);
void sub_00076E50(void) { CALL_GEN(00076E50, 00076D00); d2s_test_fight_list(); }
void sub_00077390(void)
{
    int fresh = MEM8(DOA3_VA(0x596ADCu)) == 0 && MEM8(DOA3_VA(0x598B25u)) == 1;   /* the five fights are drawn in this call (2026-12-20) */
    CALL_GEN(00077390, 00077240);
    if (fresh) d2s_random_tag_list();
    d2s_test_fight_list();
}
void sub_000776D0(void)
{
    int fresh = MEM8(DOA3_VA(0x596ADCu)) == 0 && MEM8(DOA3_VA(0x598B25u)) == 1;   /* the five fights are drawn in this call (2026-12-20) */
    CALL_GEN(000776D0, 00077580);
    if (fresh) d2s_random_tag_list();
    d2s_test_fight_list();
}
void sub_00077A70(void) { CALL_GEN(00077A70, 00077920); d2s_test_fight_list(); }
/* The Stage Select list builder (0xCD620, cdecl (mode); 1 = Tag): the
 * dip switch adds Yozakura's row before Random in the single fights' list. */
void sub_000CD620_gen(void);
void sub_000CD620(void)
{
    CALL_GEN(000CD620, 000CD6C0);
    d2s_stage_list();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* LoadStageLights (0xBC530, EAX the 4 light descs) and SetStageFog
 * (0xBD830): DOA3's per-stage tables end at stage 0x4D, so Yozakura's
 * (0x58) come from DOA2U's tables (yozakura.c). */
void sub_000BC530_gen(void);
void sub_000BC530(void)
{
    if (!d2s_stage_lights()) CALL_GEN(000BC530, 000BC770);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_000BD830_gen(void);
void sub_000BD830(void)
{
    if (!d2s_stage_fog()) CALL_GEN(000BD830, 000BDA70);
}
void sub_000BC680_gen(void);
void sub_000BC680(void)
{
    d2s_fighter_lights_enter();
    CALL_GEN(000BC680, 000BC8C0);
    d2s_fighter_lights_leave();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* The render list executor (EAX the list, [ESP+4] its end): after the
 * frame's opaque list (0xAD8A78), DOA2U Yozakura's effects list, queued by
 * DrawStageObject into a buffer of its own (yozakura.c). */
void sub_00180730_gen(void);
void sub_00180730(void)
{
    uint32_t list = eax;
    CALL_GEN(00180730, 00181010);
    if (list == DOA3_VA(0xAD8A78u)) { yoz_fx_flush(); d2s_late(); }
}

/* Fighter opaque (0x49BA0 / EU 0x49B80) and fighter blended/hair (0x180FA0 /
 * EU 0x181880) draw passes: bracket with NOP marker 0xB7 so STAGE ONLY DOA2U
 * bloom can mask fighter pixels on SV_Target1. Emitted only when DOA2U stages
 * are enabled and STAGE ONLY bloom is active (zero push-buffer changes in
 * netplay or normal DOA3 play). */
static int s_fighter_mask_depth;
static void fighter_mask_emit(uint32_t on)
{
    extern void d2s_set_rs(uint32_t state, uint32_t v);
    uint32_t sv[7] = { eax, ecx, edx, ebx, esi, edi, g_seh_ebp };
    d2s_set_rs(0x40100u, 0xB7000000u | (on & 1u));
    eax = sv[0]; ecx = sv[1]; edx = sv[2]; ebx = sv[3];
    esi = sv[4]; edi = sv[5]; g_seh_ebp = sv[6];
}
void sub_00049BA0_gen(void);
void sub_00049BA0(void)
{
    int mark = dip_get(DIP_2U_STAGES) && (dip_get(DIP_2U_BLOOM) == DIP_2U_BLOOM_STAGE);
    if (mark && s_fighter_mask_depth++ == 0) fighter_mask_emit(1u);
    CALL_GEN(00049BA0, 00049B80);
    if (mark && --s_fighter_mask_depth == 0) fighter_mask_emit(0u);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_00180FA0_gen(void);
void sub_00180FA0(void)
{
    int mark = dip_get(DIP_2U_STAGES) && (dip_get(DIP_2U_BLOOM) == DIP_2U_BLOOM_STAGE);
    if (mark && s_fighter_mask_depth++ == 0) fighter_mask_emit(1u);
    CALL_GEN(00180FA0, 00181880);
    if (mark && --s_fighter_mask_depth == 0) fighter_mask_emit(0u);
}

/* A material's texture stage (ESI the stage, EDI its record): DOA3 sets the
 * stage's ops for types 0-11; an imported stage's types past 11 (DOA2U's
 * FUN_00286540 sets them: Yozakura's cherry trees) take DOA2U's ops. */
void sub_0017E410_gen(void);
void sub_0017E410(void)
{
    uint32_t stage = esi, rec = edi;
    CALL_GEN(0017E410, 0017ECF0);
    d2s_tex_type_2u(stage, rec);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* Dip switch "Same costume, different option" (0.1.28).
 * Character Select keeps a costume from being highlighted when an opposing
 * player on the same character has it (0xCCC70: an opponent's cursor record
 * on that slot; 0xCCD40: the opposing side's confirmed picks -- slot
 * 0x9B7C00[side*5+i] (0xFF = none), character 0x588838[..], costume id
 * 0x5A26F8[..]). Cursor record S: +0x14 character, +0x16 grid index, slot at
 * S + (int8)index, +0x1A side (bit 0).
 * With the switch on, such a costume can be highlighted when it has two or
 * more options (disc options plus storage options) and at least one is not
 * confirmed by the other side; confirming (0xCB760, buttons 0xD10) is
 * refused only for the exact costume + option the other side confirmed. */
static uint32_t costume_slot_ids(uint32_t ch, uint32_t slot, uint8_t ids[8])
{
    uint32_t grp, have, max, count, vt, ct, total, n = 0, s, base = 0, a, v;
    if (ch > 0x18) return 0;
    grp = MEM8(C_CHAR_GROUP + ch);
    have = doa3_debug_unlock_read8(C_UNLOCK_COSTUMES + grp, MEM8(C_UNLOCK_COSTUMES + grp));
    max = MEM8(C_DISC_MAX_SLOTS + ch);
    count = have < max ? have : max;
    vt = MEM32(C_DISC_VARIANTS + ch * 4); ct = MEM32(C_DISC_IDS + ch * 4); total = MEM8(C_DISC_TOTAL + ch);
    if (slot >= count) {   /* a numbered storage costume: one option */
        int d = d2_of_slot(ch, slot);
        ids[n++] = (uint8_t)(0x40 + (slot - count));
        for (a = 1; d >= 0 && a <= 3; a++)   /* 1.0.4: a DOA2U costume's alternates */
            if (d2_id(ch, d, a) >= 0) ids[n++] = (uint8_t)d2_id(ch, d, a);
        return n;
    }
    if (!vt || !ct) return 0;
    for (s = 0; s < slot; s++) base += MEM8(vt + s);
    v = MEM8(vt + slot);
    for (a = 0; a < v && base + a < total && n < 8; a++) ids[n++] = MEM8(ct + base + a);
    for (a = v; a <= 3 && n < 8; a++) {
        int id = doa3_opt_costume(ch, slot, a);
        if (id >= 0) ids[n++] = (uint8_t)id;
    }
    return n;
}
static uint32_t record_side(uint32_t rec)
{
    uint32_t sv_eax = eax, sv_ebx = ebx, sv_ecx = ecx, sv_edx = edx, sv_esi = esi, sv_edi = edi, sv_esp = esp, r;
    eax = rec;
    PUSH32(esp, 0);
    if (DOA3_IS_PAL()) { extern void eu_sub_000CCF90(void); eu_sub_000CCF90(); } else sub_000CCEF0();
    r = eax & 1;
    eax = sv_eax; ebx = sv_ebx; ecx = sv_ecx; edx = sv_edx; esi = sv_esi; edi = sv_edi; esp = sv_esp;
    return r;
}
static int costume_taken_by_other_side(uint32_t side, uint32_t ch, uint32_t id)
{
    uint32_t other = (side & 1) ^ 1, m;
    for (m = 0; m < 5; m++) {
        uint32_t k = other * 5 + m;
        if (MEM8(C_CONF_SLOTS + k) != 0xFF && MEM8(C_CONF_CHARS + k) == ch && MEM8(C_CONF_COS + k) == id)
            return 1;
    }
    return 0;
}
static int slot_taken_by_other_side(uint32_t side, uint32_t ch, uint32_t slot)
{
    uint32_t other = (side & 1) ^ 1, m;
    for (m = 0; m < 5; m++) {
        uint32_t k = other * 5 + m;
        if (MEM8(C_CONF_SLOTS + k) != 0xFF && MEM8(C_CONF_CHARS + k) == ch &&
            costume_slot_of(ch, MEM8(C_CONF_COS + k)) == (int)slot)
            return 1;
    }
    return 0;
}
void sub_000CCC70_gen(void);
void sub_000CCC70(void)   /* al = slot, edi = cursor record -> eax nonzero = blocked */
{
    uint32_t slot = eax & 0xFF, rec = edi;
    if (DOA3_IS_PAL()) { extern void eu_sub_000CCD10_gen(void); eu_sub_000CCD10_gen(); }
    else sub_000CCC70_gen();
    if (eax && dip_get(DIP_SHARED_COSTUMES) && !slot_alts_are_hairstyles(MEM8(rec + 0x14), slot)) {
        uint32_t ch = MEM8(rec + 0x14), side = record_side(rec), n, i, free = 0;
        uint8_t ids[8];
        n = costume_slot_ids(ch, slot, ids);
        for (i = 0; i < n; i++) if (!costume_taken_by_other_side(side, ch, ids[i])) free++;
        if (n >= 2 && free >= 1) eax = 0;
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
uint32_t doa3_costume_confirm_mask(uint32_t rec, uint32_t port)
{
    uint32_t ch, slot, v, btn, a, want, grp, have, max, count;
    int lt, id = -1;
    if (!dip_get(DIP_SHARED_COSTUMES) || port >= 4) return 0xD10u;
    ch = MEM8(rec + 0x14);
    slot = MEM8(rec + (uint32_t)(int32_t)(int8_t)MEM8(rec + 0x16));
    if (ch > 0x18) return 0xD10u;
    v = disc_variants(ch, slot);
    btn = MEM8(C_SEL_BTNS + 1 + port * 8);
    lt = (MEM32(C_PAD_AGG + port * 0x2C) & 0x4000u) != 0;
    if (lt && v >= 4) a = (btn & 1) ? 3 : ((btn & 4) && v >= 5) ? 4 : ((btn & 8) && v >= 6) ? 5 : 3;
    else a = ((btn & 4) && v >= 2) ? 1 : ((btn & 8) && v >= 3) ? 2 : 0;
    want = lt ? 3 : (btn & 4) ? 1 : (btn & 8) ? 2 : 0;
    if (want && want >= v && doa3_opt_costume(ch, slot, want) >= 0) a = want;   /* 1.0.4: v 0 = DOA2U */
    if (a && a >= v) id = doa3_opt_costume(ch, slot, a);
    else if (v) {
        uint32_t vt = MEM32(C_DISC_VARIANTS + ch * 4), ct = MEM32(C_DISC_IDS + ch * 4), s, base = 0;
        for (s = 0; s < slot; s++) base += MEM8(vt + s);
        id = MEM8(ct + base + a);
    } else {
        grp = MEM8(C_CHAR_GROUP + ch);
        have = doa3_debug_unlock_read8(C_UNLOCK_COSTUMES + grp, MEM8(C_UNLOCK_COSTUMES + grp));
        max = MEM8(C_DISC_MAX_SLOTS + ch);
        count = have < max ? have : max;
        if (slot >= count) id = (int)(0x40 + (slot - count));
    }
    if ((id >= 0 && costume_taken_by_other_side(record_side(rec), ch, (uint32_t)id)) ||
        (slot_alts_are_hairstyles(ch, slot) && slot_taken_by_other_side(record_side(rec), ch, slot))) {
        static int s_log;
        if (s_log < 16) {
            s_log++;
            fprintf(stderr, "[SHARED] confirm refused: character %02X costume %02X is the other side's pick\n", ch, id);
            fflush(stderr);
        }
        if (MEM16(C_SEL_BTNS + port * 8) & 0xD10u) {
            uint32_t sv_eax = eax, sv_ebx = ebx, sv_ecx = ecx, sv_edx = edx, sv_esi = esi, sv_edi = edi, sv_esp = esp;
            eax = 0x29;
            PUSH32(esp, 0);
            if (DOA3_IS_PAL()) { extern void eu_sub_000A5A30(void); eu_sub_000A5A30(); } else sub_000A5610();
            eax = sv_eax; ebx = sv_ebx; ecx = sv_ecx; edx = sv_edx; esi = sv_esi; edi = sv_edi; esp = sv_esp;
        }
        return 0;
    }
    return 0xD10u;
}

void doa3_costume_watch(void)
{
    static uint32_t s_last = 0xFFFFFFFFu;
    static int s_n;
    uint32_t now = MEM8(C_FIGHT_REC + 1) | (MEM8(C_FIGHT_REC + 2) << 8) |
                   (MEM8(C_FIGHT_REC + 0x69) << 16) | ((uint32_t)MEM8(C_FIGHT_REC + 0x6A) << 24);
    if (now != s_last && s_n < 100) {
        s_n++;
        fprintf(stderr, "[COSTUME] frame %u: fighting P1 character %02X costume %02X, P2 character %02X costume %02X (mode %u/%u)\n",
                g_doa3_frames_presented, now & 0xFF, (now >> 8) & 0xFF, (now >> 16) & 0xFF, now >> 24,
                MEM8(C_GAME_MODE), MEM8(C_SUB_MODE));
        fflush(stderr);
    }
    s_last = now;
}

static uint16_t xpp_lstick_menu_bits(uint32_t port, int16_t lx, int16_t ly)
{
    static uint8_t s_on[4];         /* bit0 x axis, bit1 y axis engaged */
    static int s_log;
    extern int netplay_active(void);
    uint8_t phase, paused, on;
    int ax = lx < 0 ? -(int)lx : lx, ay = ly < 0 ? -(int)ly : ly;
    uint16_t bits = 0;
    int gated;
    if (port >= 4 || !dip_get(DIP_LSTICK_MENUS)) return 0;
    phase = MEM8(0x596A37u);
    paused = MEM8(0x5A27A0u);
    /* rollback.89: netplay from boot keeps the fold (both games run the
     * same guest code with the same pads, and the switch is on there) */
    /* rollback.260: signed. A rollback's resimulation sets the frame count
     * back (rollback_fight_window.c), so the reader's frame was ahead of it,
     * the unsigned difference wrapped and the stick was folded on every
     * resimulated fight frame but not on the live ones: the games went apart
     * wherever a player on the stick was resimulated (rb259, four players:
     * every input the same, the host's fighters a little off). A reader
     * frame ahead of this one is a fight being resimulated. */
    /* rollback.262: in netplay, inside the fight's rollback window (the
     * same test as rollback_fight_window.c's net_in_window: mode 2 or more,
     * phase 1 to 3, guest state every game shares) the stick is never
     * folded, whatever the reader did: rb261, four-player VS Tag, a live
     * frame where the reader had not run for over 3 frames folded the stick
     * (player 2's held buttons 0x81 against 0x80, 0x591F54, d-pad up) and
     * the same frame resimulated did not, so the games split by which of
     * them ran it again. Outside the window nothing is resimulated and the
     * reader rule stands. */
    {   extern int netboot_active(void);
        int ago = (int)(g_doa3_frames_presented - g_fight_stick_frame);
        unsigned mode = MEM8(0x5A2858u);
        int window = netboot_active() && mode >= 2 && phase >= 1 && phase <= 3;
        gated = (netplay_active() && !netboot_active()) ||
            (paused != 1 && (window || (g_fight_stick_seen && ago <= 3))); }
    on = s_on[port];
    on = (uint8_t)((ax >= 0x5000 || ((on & 1) && ax >= 0x3000)) ? (on | 1) : (on & ~1));
    on = (uint8_t)((ay >= 0x5000 || ((on & 2) && ay >= 0x3000)) ? (on | 2) : (on & ~2));
    /* rollback.260: the axes' on/off state moves only where the stick is
     * folded (the menus, never resimulated): fight frames, resimulated a
     * different number of times on each PC, left it different after a fight */
    if (!gated) s_on[port] = on;
    if (!on) return 0;
    /* 8-way: the minor axis counts only within 22.5 degrees of a diagonal. */
    if ((on & 1) && (ax * 1000 >= ay * 414)) bits |= lx < 0 ? 0x0004 : 0x0008;   /* LEFT / RIGHT */
    if ((on & 2) && (ay * 1000 >= ax * 414)) bits |= ly > 0 ? 0x0001 : 0x0002;   /* UP / DOWN */
    if (s_log < 24) {
        static uint16_t s_last = 0xFFFF;
        if (bits != s_last) {
            s_log++;
            fprintf(stderr, "[DIP] left stick -> pad bits %X port %u phase %u paused %u mode %u fight-reader %d frames ago: %s (frame %u)\n",
                    bits, port, phase, paused, MEM8(0x5A2858u),
                    g_fight_stick_seen ? (int)(g_doa3_frames_presented - g_fight_stick_frame) : -9999,
                    gated ? "fight, not folded" : "folded", g_doa3_frames_presented);
            fflush(stderr);
        }
        s_last = bits;
    }
    return gated ? 0 : bits;
}

static uint32_t xpp_port_of(uint32_t h)
{
    uint32_t p = h - 0x0AD00001u;
    return p < 4 ? p : 0;
}

void sub_00211A96(void)   /* XInputGetState(handle, pState) -> 0, ret 8 */
{
    uint32_t h = MEM32(esp + 4), st = MEM32(esp + 8), port = xpp_port_of(h);
    uint16_t buttons = 0;
    uint8_t an[8] = {0};
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;
    int i;
    {
        uint8_t raw[32] = {0};
        if (doa3_input_state(port, (XBOX_INPUT_STATE *)raw) == 0) {
            extern void doa3_perf_input_sample(unsigned port);
            if (!doa3_input_replay_active()) doa3_perf_input_sample(port);
            buttons = *(uint16_t *)(raw + 4);
            memcpy(an, raw + 6, 8);
            lx = *(int16_t *)(raw + 14); ly = *(int16_t *)(raw + 16);
            rx = *(int16_t *)(raw + 18); ry = *(int16_t *)(raw + 20);
            buttons |= xpp_lstick_menu_bits(port, lx, ly);
        }
    }
    {   extern int doa3_boot_skip_press(void);
        if (doa3_boot_skip_press()) buttons |= 0x0010u;   /* rollback.149: START, boot movie skip */
    }
    if (!doa3_input_replay_active()) { static int s_log = 0, s_was = 0;
        int now = (buttons != 0), ai;
        for (ai = 0; ai < 8; ai++) if (an[ai] >= 30) now = 1;
        if (now && !s_was && s_log < 24) {
            s_log++;
            fprintf(stderr, "[XPP] press port %u buttons %04X analog %02X %02X (frame %u) state at %08X\n",
                    port, buttons, an[0], an[1], g_doa3_frames_presented, st);
            fflush(stderr);
        }
        s_was = now;
    }
    if (st) {
        MEM32(st) = doa3_xpp_next_packet(port);   /* dwPacketNumber */
        MEM16(st + 4) = buttons;      /* wButtons */
        for (i = 0; i < 8; i++) MEM8(st + 6 + i) = an[i];
        MEM16(st + 14) = (uint16_t)lx; MEM16(st + 16) = (uint16_t)ly;
        MEM16(st + 18) = (uint16_t)rx; MEM16(st + 20) = (uint16_t)ry;
    }
    eax = 0;
    esp += 12;
}

void sub_00211B07(void)   /* XInputSetState(handle, pFeedback), ret 8 */
{
    uint32_t port = MEM32(esp + 4) - 0x0AD00001u;
    uint32_t fb = MEM32(esp + 8);
    eax = doa3_input_feedback(port, fb ? (void *)&MEM8(fb) : NULL);
    esp += 12;
}
/* mp_UpdatePlayerJoinAndStartInput (0x88910, once per frame). START in the
 * title-attract loop (main strand 2, action 2 = mv_op) should set the
 * attract input word 0x5C9248, which mp_UpdateTitleAttract turns into the
 * exit. START never skipped mv_op on 3.1: log the gate state whenever a
 * pad's per-frame aggregate (0x73C8D8 + pad*0x2C) has START (0x10). */
void sub_00088910_gen(void);
void sub_00088910(void)
{
    static int s_n;
    uint32_t agg0 = MEM32(0x73C8D8u), pre = MEM32(0x5C9248u);
    int any = 0, p;
    for (p = 0; p < 4; p++) if (MEM8(0x73C8D8u + p * 0x2C) & 0x10) any = 1;
    training_coop_start_begin(0);
    sub_00088910_gen();
    training_coop_start_end();
    if (any && s_n < 40) {
        s_n++;
        fprintf(stderr, "[JOIN] START seen (frame %u): agg0 %08X aa5 %u strand %u action %u mode %u a2c %u c9364 %u c9288 %08X "
                "joinP1 %u joinP2 %u c9248 %u->%u c9254 %08X\n",
                g_doa3_frames_presented, agg0, MEM8(0x596AA5u), MEM8(0x598E80u), MEM8(0x5A262Au),
                MEM32(0x5A2858u), MEM8(0x596A2Cu), MEM8(0x5C9364u), MEM32(0x5C9288u),
                MEM8(0x596A32u), MEM8(0x596A33u), pre, MEM32(0x5C9248u), MEM32(0x5C9254u));
        fflush(stderr);
    }
}

/* Battle pause trigger (0x8A2E0): returns the controller of the first human
 * player whose pad has START in its per-frame aggregate (0x73C8D8 +
 * pad*0x2C), or whose assigned pad (0x30E3F4[player]) is not in the open
 * mask 0x73C8C8 -- the "controller gone" case, which also pauses. In fights
 * on 3.1 it fires every frame for player 1 with no START held. Log the
 * inputs each time it reports a player (first 30). */
void sub_0008A2E0_gen(void);
void sub_0008A2E0(void)
{
    static int s_n;
    training_coop_start_begin(1);
    sub_0008A2E0_gen();
    training_coop_start_end();
    if ((eax & 0xFF) != 0xFF && s_n < 30) {
        int p;
        s_n++;
        fprintf(stderr, "[PAUSE] trigger -> %02X (frame %u): uiActive %u openmask %08X mode %u assign",
                eax & 0xFF, g_doa3_frames_presented, MEM8(0x5A27A0u), MEM32(0x73C8C8u), MEM8(0x5A2858u));
        for (p = 0; p < 4; p++) fprintf(stderr, " %02X", MEM8(0x30E3F4u + p));
        fprintf(stderr, " claimed");
        for (p = 0; p < 4; p++) fprintf(stderr, " %u", MEM8(0xC5985Cu + p));
        fprintf(stderr, " agg+8");
        for (p = 0; p < 4; p++) fprintf(stderr, " %08X", MEM32(0x73C8D8u + p * 0x2C));
        fprintf(stderr, " human %u %u\n", MEM8(0x59CF58u), MEM8(0x59CF58u + 0x68));
        fflush(stderr);
    }
}

/* Title-attract exit (0x53EB0): with attract input pending (0x5C9248) and
 * action 2 (mv_op), mp_UpdateTitleAttract calls this every frame. First call
 * arms a 60-frame fade (0x5A697A = 1, counter 0x5A6970); when the counter
 * runs out 0x53F20 ends the action. All of it is gated on 0x5A8B97 == 0.
 * START reached 0x5C9248 on 3.1 and mv_op still played on: log the gate. */
void sub_00053EB0_gen(void);
void sub_00053EB0(void)
{
    static int s_n;
    uint8_t gate = MEM8(0x5A8B97u), armed = MEM8(0x5A697Au);
    int32_t cnt = (int32_t)MEM32(0x5A6970u);
    sub_00053EB0_gen();
    if (s_n < 40 && (s_n < 8 || (g_doa3_frames_presented % 60u) == 0)) {
        s_n++;
        fprintf(stderr, "[ATTRACT] exit fade 0x53EB0 (frame %u): gate 5A8B97=%u armed %u->%u counter %d->%d ret %u\n",
                g_doa3_frames_presented, gate, armed, MEM8(0x5A697Au), cnt, (int32_t)MEM32(0x5A6970u), eax);
        fflush(stderr);
    }
}

/* The attract movie player (0xD7490, the pad index in eax -> ebx): plays
 * mv_op.sfd and leaves early when the pad's aggregate word at
 * 0x73C8D8 + pad*0x2C has bits 0x300 or 0x30. START did not skip it on
 * 3.1; log which pad it watches and that word while it runs. */
void sub_000D7490_gen(void);
void sub_000D7490(void)
{
    fprintf(stderr, "[ATTRACT] movie player 0xD7490 for pad %d (frame %u); words:", (int)eax, g_doa3_frames_presented);
    {   uint32_t pp;
        for (pp = 0; pp < 4; pp++) fprintf(stderr, " %08X", MEM32(0x73C8D8u + pp * 0x2C));
    }
    fprintf(stderr, "\n");
    fflush(stderr);
    sub_000D7490_gen();
    fprintf(stderr, "[ATTRACT] movie player returned (frame %u)\n", g_doa3_frames_presented);
    fflush(stderr);
}
#else
int cloth_debug_snapshot(ClothCollider *out, int max, float matrix[16])
{ (void)out; (void)max; (void)matrix; return 0; }
void doa3_netplay_force_pads(uint32_t mask)
{
    static int s_warned = 0;
    (void)mask;
    if (!s_warned) { s_warned = 1; doa3_port_todo_once("doa3_netplay_force_pads"); }
}
#endif /* DOA3_XBE_ID_JAPAN (XPP) */

/* Page-table integrity diagnostic (DOA3_PTCHK=1 on 3.0). Its table addresses
 * are 3.0's; a no-op here. */
void doa3_ptinfo_check(const char *where)
{
    (void)where;
}

/* NtReadFile diagnostic hook (kernel_bridge.c); unset. */
void (*g_kernel_ptinfo_hook)(const char *where);

/* CRT initializer lookup used by main.c before recomp_lookup(). 3.0 kept a
 * separate table (gen/recomp_ctors.c); here the __xi/__xc entries are seeded
 * like any other function (tools.xbe_layout --crt-initializers), so they are
 * in the dispatch table and this defers to it. */
recomp_func_t doa3_crt_lookup(uint32_t va)
{
    (void)va;
    return 0;
}

/* ======================================================================
 * Overrides for this XBE.
 * ====================================================================== */

/* (none yet) */


/* ── D3D 4134 push buffer (3.1) ─────────────────────────────────────
 * There is no GPU: the push buffer is translated to D3D11 synchronously
 * when the driver kicks it off, so by the time the driver looks, the "GPU"
 * has consumed everything and passed every fence.
 *
 * CDevice fields in this build (from the generated code):
 *   [dev+0x00] write cursor          [dev+0x08] flags (4 = recording into
 *   [dev+0x24]/[dev+0x28] ring start/end      [dev+0x35C]; 0x2000 = no GPU yet)
 *   [dev+0x2C] last kicked cursor    [dev+0x2264] FIFO channel window
 *   [dev+0x30] next fence time (+2 per fence, InsertFence 0x1E28B0)
 *   [dev+0x34] -> fence semaphore the GPU writes the last finished time to;
 *              BlockOnTime (0x1E2960) spins until it reaches its target.
 * 3.0 does the same job in its KickOff override at 0x1B88C0
 * (reference/recomp_manual_30.c). */
#if defined(DOA3_XBE_ID_JAPAN)
extern int  pgraph_d3d11_method(int subchannel, uint32_t method, uint32_t param);
extern void pgraph_d3d11_method_run(int subchannel, uint32_t method, const uint32_t *params,
                                    uint32_t count, int incr);
static uint32_t s_pb4134_parsed;

static int s_pb4134_flip;     /* a FLIP_STALL went by: the frame is complete */

/* NV2A push-buffer control words besides method headers:
 *   old jump  001x xxxx xxxx xxxx xxxx xxxx xxxx xx00  (word & 0xE0000003) == 0x20000000
 *   new jump  word & 3 == 1        call  word & 3 == 2     return  0x00020000
 * Targets are physical addresses; guest RAM is mapped 1:1 from VA 0.
 * The translator used to skip these words and carry on with the next word
 * in the ring. After a jump the words that follow are whatever an earlier
 * lap left there, and those were translated as commands: stale draws with
 * stale vertex pointers every frame. A call (D3D's RunPushBuffer, the
 * precompiled buffers) was not followed at all. Follow both; a jump inside
 * the ring itself (the wrap back to its start) ends this span, KickOff picks
 * the ring up from its start next time. */
static unsigned s_pb_ctl[4], s_pb_ctl_logged;
/* 1.0.4: osricen's black screen (issue #9, 1.0.3 log and trace). After an
 * hour and a half, in Options, the walk met its first calls and unknown
 * control words ("call 8 ... unknown 21") and translated a run of index
 * data as methods 0x024C-0x0354: SET_DEPTH_FUNC 0x004E004D ([BADZFUNC]) and
 * SET_SURFACE_CLIP 0xBF08xxxx / 0x3F08xxxx (floats), which the game sets
 * only with a render target. Every later draw was scissored to 50x57 host
 * pixels and the screen stayed black with the game running. Matt's 0.1.8
 * sound test traces showed the same kind of garbage depth func.
 * Until the cause of the lost place is found: once a span shows an unknown
 * control word, the rest of it is walked for the frame end only, not
 * translated, and the first few are logged with the words around them
 * ([PBDESYNC]); the translator also refuses impossible surface clips and
 * depth functions (nv2a_pgraph_d3d11.c). Calls are logged too ([PBCALL]):
 * this session had none until then. */
static void pb_desync_log(const char *what, uint32_t at, uint32_t from, uint32_t to,
                          uint32_t ring_lo, uint32_t ring_hi, int in_call)
{
    extern unsigned g_doa3_frames_presented;
    static unsigned s_n;
    uint32_t a;
    if (s_n >= 8) return;
    s_n++;
    fprintf(stderr, "[PBDESYNC] frame %u thread %lu: %s at %08X (span %08X-%08X, ring %08X-%08X, in call %d); words from %08X:",
            g_doa3_frames_presented, GetCurrentThreadId(), what, at, from, to, ring_lo, ring_hi, in_call,
            at >= 0x1040 ? at - 0x40 : at);
    for (a = at >= 0x1040 ? at - 0x40 : at; a < at + 0x40 && a < 0x08000000u; a += 4)
        fprintf(stderr, "%s%08X", a == at ? " [" : " ", MEM32(a));
    fprintf(stderr, " ]\n");
    fflush(stderr);
}
/* rollback.144: shadow, when given, is a copy of [from, to) taken when the
 * span was kicked off (netplay render thread): the walk reads the span from
 * it, so the game reusing that part of the ring meanwhile cannot change
 * what is drawn. Calls into other buffers still read guest memory. */
static void pb4134_translate_span_sh(uint32_t from, uint32_t to, int translate, uint32_t ring_lo,
                                     uint32_t ring_hi, int *flip, const unsigned char *shadow)
{
    uint32_t pos = from, budget = 8u << 20, ret_to = 0;
    int in_call = 0;
#define PB_IN_SHADOW(a, n) (shadow && (a) >= from && (a) + (n) <= to)
#define PB_WORD(a) (PB_IN_SHADOW(a, 4u) ? *(const uint32_t *)(shadow + ((a) - from)) : MEM32(a))
#define PB_PTR(a, n) (PB_IN_SHADOW(a, n) ? (const uint32_t *)(shadow + ((a) - from)) : (const uint32_t *)XBOX_PTR(a))
    while (budget--) {
        uint32_t word;
        if (!in_call && pos + 4 > to) break;
        if (pos < 0x1000 || pos >= 0x08000000u) break;
        word = PB_WORD(pos); pos += 4;
        if (word == 0) continue;
        if ((word & 0xE0000003u) == 0x20000000u || (word & 3u) == 1u) {      /* jump */
            uint32_t tgt = ((word & 3u) == 1u) ? (word & ~3u) : (word & 0x1FFFFFFCu);
            tgt &= 0x07FFFFFFu;
            s_pb_ctl[0]++;
            if (s_pb_ctl_logged < 24) {
                s_pb_ctl_logged++;
                fprintf(stderr, "[PB] jump at %08X -> %08X (ring %08X-%08X, span end %08X, call %d)\n",
                        pos - 4, tgt, ring_lo, ring_hi, to, in_call);
            }
            if (!in_call && tgt >= ring_lo && tgt < ring_hi) {
                if (tgt <= pos - 4) break;          /* wrap to the ring start: span ends */
                pos = tgt;                          /* skip forward inside the ring */
                continue;
            }
            pos = tgt;                              /* into another buffer (or back) */
            continue;
        }
        if ((word & 3u) == 2u) {                                                /* call */
            s_pb_ctl[1]++;
            if (translate) {
                static unsigned s_calls;
                if (s_calls < 16) {
                    uint32_t t = word & 0x07FFFFFCu;
                    s_calls++;
                    fprintf(stderr, "[PBCALL] at %08X -> %08X (span %08X-%08X, in call %d): %08X %08X %08X %08X\n",
                            pos - 4, t, from, to, in_call,
                            t >= 0x1000 ? MEM32(t) : 0, t >= 0x1000 ? MEM32(t + 4) : 0,
                            t >= 0x1000 ? MEM32(t + 8) : 0, t >= 0x1000 ? MEM32(t + 12) : 0);
                }
            }
            if (in_call) break;                     /* the NV2A has one return slot */
            ret_to = pos; in_call = 1;
            pos = word & 0x07FFFFFCu;
            continue;
        }
        if (word == 0x00020000u) {                                              /* return */
            s_pb_ctl[2]++;
            if (in_call) { in_call = 0; pos = ret_to; continue; }
            continue;
        }
        {
            uint32_t kind = word & 0xE0030003u;
            if (kind == 0 || kind == 0x40000000u) {      /* increasing / non-increasing */
                uint32_t count = (word >> 18) & 0x7FF, method = word & 0x1FFC;
                uint32_t sub = (word >> 13) & 7, i;
                if (count == 0) continue;
                if (!in_call && pos + count * 4 > to) break;
                /* NV097_FLIP_STALL, end of D3DDevice_Swap */
                if (kind == 0 ? (method <= 0x130 && 0x130 <= method + (count - 1) * 4) : method == 0x130)
                    *flip = 1;
                if (translate)
                    pgraph_d3d11_method_run((int)sub, method, PB_PTR(pos, count * 4u), count, kind == 0);
                pos += count * 4;
                (void)i;
            } else {
                s_pb_ctl[3]++;                       /* unknown control word */
                if (translate) {
                    pb_desync_log("unknown control word", pos - 4, from, to, ring_lo, ring_hi, in_call);
                    translate = 0;                   /* the rest: frame end only */
                }
            }
        }
    }
}

#undef PB_IN_SHADOW
#undef PB_WORD
#undef PB_PTR
static void pb4134_translate_span(uint32_t from, uint32_t to, int translate, uint32_t ring_lo,
                                  uint32_t ring_hi, int *flip)
{
    pb4134_translate_span_sh(from, to, translate, ring_lo, ring_hi, flip, NULL);
}

/* Host-thread-only counters. PB time is a subset of the frame interval;
 * worker time is a subset of pacing, not additional time to sum with it. */
static struct {
    LONGLONG presented, pace, workers, longest_worker, pb;
    unsigned kicks;
} s_frame_perf;
static LONGLONG s_phase_prev_present;      /* last frame's present, QPC ticks */
double g_doa3_phase_ms[7] = { -1, -1, -1, -1, -1, -1, -1 };
unsigned g_doa3_phase_kicks;

static void pb4134_translate(uint32_t from, uint32_t to, int translate)
{
    extern uint32_t g_pb4134_ring_lo, g_pb4134_ring_hi;
    /* Always timed (0.0.181): a QPC read per kick-off is negligible and the
     * 5-second [PERF-5S] summary needs it without the diagnostics switch. */
    LONGLONG begin = doa3_perf_now();
    pb4134_translate_span(from, to, translate, g_pb4134_ring_lo, g_pb4134_ring_hi, &s_pb4134_flip);
    if (begin) {
        s_frame_perf.pb += doa3_perf_now() - begin;
        ++s_frame_perf.kicks;
    }
}
uint32_t g_pb4134_ring_lo, g_pb4134_ring_hi;
volatile uint32_t g_doa3_pb_dev;
extern int doa3_rollback_tasks_enabled(void);
static int rollback_tasks_on(void) { return doa3_rollback_tasks_enabled(); }

/* ---- Rollback branch: his push-buffer walker state, kept in step ----------
 * Production translation stays in pb4134_translate_span / the render thread.
 * s_submission mirrors its cursor and flip so the rollback checkpoint code
 * (doa3_gpu_frontend_*) captures and restores them; while the rollback tasks
 * are on, kick-off runs synchronously through nv2a_submission_kick (method
 * digest for the replay comparisons). */
static Nv2aSubmissionState s_submission=NV2A_SUBMISSION_INITIAL;
static uint32_t submission_read(void *opaque,uint32_t address)
{ (void)opaque; return MEM32(address); }
static void submission_write(void *opaque,uint32_t address,uint32_t value)
{ (void)opaque; MEM32(address)=value; }
static int submission_method(void *opaque,uint32_t sub,uint32_t method,uint32_t value)
{
    (void)opaque; pgraph_d3d11_method((int)sub,method,value); return 1;
}
static int submission_data_packet(void *opaque,uint32_t sub,uint32_t method,uint32_t address,uint32_t count)
{
    (void)opaque;
    /* Only the walker's checked, non-incrementing RAM payload reaches here.
     * No MMIO, command execution, or asynchronous guest writer is involved. */
    return pgraph_d3d11_data_packet((int)sub,method,
        (const uint32_t *)XBOX_PTR(address),count);
}
static void submission_control(void *opaque,unsigned kind,uint32_t address,uint32_t value)
{
    (void)opaque; ++s_pb_ctl[kind];
    if(kind<3 && s_pb_ctl_logged<24) {
        static const char *names[]={"jump","call","return"}; ++s_pb_ctl_logged;
        fprintf(stderr,"[PB] %s at %08X -> %08X\n",names[kind],address,value);
    }
}
static void submission_mirror(void)
{
    s_submission.parsed=s_pb4134_parsed; s_submission.flip=(uint32_t)s_pb4134_flip;
}
int doa3_submission_capture(Nv2aSubmissionState *out)
{
    if(!out) return 0;
    submission_mirror();
    *out=s_submission; return 1;
}
static const Nv2aSubmissionOps s_submission_ops={
    submission_read,submission_write,submission_method,submission_control,NULL,0,submission_data_packet};

int doa3_gpu_frontend_capture(void *out,size_t bytes)
{
    if(!out || !nv2a_rollback_queue_capture(out,bytes))return 0;
    submission_mirror();
    Nv2aQueueSnapshot *s=out;s->queue.submission=s_submission;s->queue.targets=g_doa3_targets;
    return nv2a_rollback_queue_validate_live(out,bytes);
}
int doa3_gpu_frontend_validate(const void *in,size_t bytes)
{
    if(!nv2a_rollback_queue_validate_live(in,bytes))return 0;
    const Nv2aQueueSnapshot *s=in;
    return s->queue.submission.translate==s_submission.translate &&
           s->queue.submission.tracing==s_submission.tracing;
}
int doa3_gpu_frontend_restore(const void *in,size_t bytes)
{
    if(!xbox_kernel_replay_owned() || !doa3_gpu_frontend_validate(in,bytes) ||
       !nv2a_rollback_queue_restore(in,bytes))return 0;
    const Nv2aQueueSnapshot *s=in;s_submission=s->queue.submission;g_doa3_targets=s->queue.targets;
    s_pb4134_parsed=s_submission.parsed; s_pb4134_flip=(int)s_submission.flip;   /* the production walker's copy */
    return 1;
}

/* ── Asynchronous GPU (0.0.195; default since 0.0.197, DOA3_ASYNC_GPU=0 off)
 * KickOff queues the span instead of translating it; a render
 * thread translates the queue in order, and only then marks the span
 * consumed -- DMA_GET and the fence semaphore, the two things the game
 * reads to know the GPU is done with memory -- the way the console's GPU
 * runs behind the CPU. At the end of a frame the render thread copies the
 * finished guest frame into one of two buffers; the game thread presents
 * the newest one at its next frame end, then paces and runs the frame
 * callback as before. The game is at most one frame ahead of the render
 * thread. The game thread finds the frame end (FLIP_STALL) itself with a
 * header-only walk of the span, which skips every data run.
 *
 * Off while the host movie presenter owns the screen, before the first
 * movie hand-over, and in netplay; switching drains the queue first. */
static void d3d4134_capture_frame(unsigned frame);
static void doa3_mtrace_frame(unsigned next);
#define PBQ_N 512
typedef struct {
    uint32_t from, to, ring_lo, ring_hi;
    uint32_t chan, sem, semval, cursor;   /* consumed-marks, written after the span */
    int      translate, marks, flip;
    unsigned frame;                      /* with flip: this frame's number */
    unsigned present_no;                 /* with flip: g_doa3_frames_presented once it is shown */
    unsigned char *shadow;               /* rollback.144: copy of [from, to), freed by the render thread */
} PbItem;
static PbItem          s_pbq[PBQ_N];
static volatile LONG   s_pbq_head, s_pbq_tail;          /* head: next to run; tail: next free */
static HANDLE          s_pbq_work, s_pbq_done;          /* auto-reset events */
static HANDLE          s_rthread;
static volatile LONG   s_frames_done;                   /* frames the render thread finished */
static volatile LONG   s_frames_presented;              /* frames the game thread showed */
static unsigned        s_frames_submitted;              /* game thread only */
static int             s_async_on = -1;                 /* the switch */
static int             s_async_active;                  /* game thread: currently asynchronous */
static LONG            s_buf_frame[2] = { -1, -1 };     /* frame held by each copy */
LONGLONG               g_doa3_rthread_busy;             /* QPC ticks spent translating, for [PERF-5S] */

static int pbq_empty(void) { return s_pbq_head == s_pbq_tail; }
volatile LONG g_doa3_rthread_slow_ms;   /* Debug: extra ms per command batch on the render thread */
static volatile LONG s_rthread_frame_delay_ms;

static DWORD WINAPI pb_render_thread(LPVOID unused)
{
    extern void d3d8_Lock(void), d3d8_Unlock(void);
    extern int d3d8_AsyncFrameCopy(int buf);
    extern void pgraph_d3d11_flush(void);
    (void)unused;
    for (;;) {
        PbItem it;
        int flip = 0;
        if (pbq_empty()) { WaitForSingleObject(s_pbq_work, INFINITE); continue; }
        it = s_pbq[s_pbq_head % PBQ_N];
        if (it.flip && s_rthread_frame_delay_ms > 0) {
            /* rollback.144, DOA3_RTHREAD_FRAME_DELAY_MS: the render thread
             * waits once per frame, before the frame's last batch, as a
             * slower machine's drawing would take that much longer */
            Sleep((DWORD)s_rthread_frame_delay_ms);
        }
        if (it.translate && g_doa3_rthread_slow_ms > 0) {
            /* Debug > "Simulate a slow GPU thread": each batch of graphics
             * commands waits, so the render thread falls behind the game
             * within a frame, as on a slower machine. */
            Sleep((DWORD)g_doa3_rthread_slow_ms);
        }
        if (it.translate) {
            LONGLONG begin = doa3_perf_now();
            d3d8_Lock();
            pb4134_translate_span_sh(it.from, it.to, 1, it.ring_lo, it.ring_hi, &flip, it.shadow);
            if (it.flip) {
                /* The frame end: the pgraph flush and the copy the game
                 * thread will present. Wait until it has shown the frame
                 * that used this copy last (two frames back). */
                d3d8_Unlock();
                while (s_frames_presented < (LONG)it.frame - 2)
                    WaitForSingleObject(s_pbq_work, 2);
                d3d8_Lock();
                pgraph_d3d11_flush();
                /* rollback.139: the game thread counts the frame (at its
                 * present, as when synchronous); this thread only labels */
                d3d4134_capture_frame(it.present_no);
                doa3_mtrace_frame(it.present_no + 1);
                if (d3d8_AsyncFrameCopy((int)(it.frame & 1))) s_buf_frame[it.frame & 1] = (LONG)it.frame;
            }
            d3d8_Unlock();
            g_doa3_rthread_busy += doa3_perf_now() - begin;
        }
        if (it.shadow) { free(it.shadow); it.shadow = NULL; }
        if (it.marks) {
            MemoryBarrier();
            if (it.chan) {
                MEM32(it.chan + 0x40) = it.cursor & 0x3FFFFFFu;   /* DMA_PUT */
                MEM32(it.chan + 0x44) = it.cursor & 0x3FFFFFFu;   /* DMA_GET: consumed */
            }
            if (it.sem) MEM32(it.sem) = it.semval;
        }
        if (it.flip) InterlockedExchange(&s_frames_done, (LONG)it.frame);
        MemoryBarrier();
        InterlockedIncrement(&s_pbq_head);
        SetEvent(s_pbq_done);
    }
    return 0;
}

/* rollback.139: the render thread in netplay (opt-in for testing).
 * DOA3_NETPLAY_ASYNC=1: the game runs a frame ahead of the render thread,
 * as offline (one more frame before a frame is shown); =2: each frame waits
 * for its own translation, so only work within a frame overlaps. Either
 * way the guest sees exactly what it sees synchronously: the game thread
 * walks each kick-off with the checkpointed walker (translation off) and
 * writes DMA_GET, the kick cursor and the fence semaphore itself, at once;
 * the render thread only translates (the renderer never writes guest
 * memory). */
static int s_net_async = -1;
static int pb_net_async(void)
{
    if (s_net_async < 0) {
        const char *e = getenv("DOA3_NETPLAY_ASYNC");
        /* rollback.146: same frame (2) by default, Matt and Gultigargar's
         * choice after the rb144 session (no added frame before a frame is
         * shown); DOA3_NETPLAY_ASYNC=0 turns it off, =1 is kept for tests */
        s_net_async = (e && (*e == '0' || *e == '1' || *e == '2')) ? *e - '0' : 2;
        if (s_net_async) fprintf(stderr, "[ASYNC] netplay: render thread allowed (%s)\n",
                                 s_net_async == 1 ? "game a frame ahead" : "same frame");
        /* DOA3_RTHREAD_SLOW_MS: Debug's "Simulate a slow GPU thread", for
         * a test that the game does not depend on the render thread's pace */
        e = getenv("DOA3_RTHREAD_SLOW_MS");
        if (e && atoi(e) > 0) InterlockedExchange(&g_doa3_rthread_slow_ms, atoi(e));
        e = getenv("DOA3_RTHREAD_FRAME_DELAY_MS");
        if (e && atoi(e) > 0) InterlockedExchange(&s_rthread_frame_delay_ms, atoi(e));
    }
    return s_net_async;
}
static int pb_async_wanted(void)
{
    extern volatile int g_doa3_post_movie;
    extern int doa3_movie_host_owns_screen(void);
    extern int netplay_active(void);
    if (s_async_on < 0) {
        /* On by default since 0.0.197; DOA3_ASYNC_GPU=0 translates at
         * kick-off on the game thread as before. */
        const char *e = getenv("DOA3_ASYNC_GPU");
        s_async_on = !(e && *e == '0');
        if (s_async_on) {
            extern void d3d8_LockInit(void);
            d3d8_LockInit();
            s_pbq_work = CreateEventA(NULL, FALSE, FALSE, NULL);
            s_pbq_done = CreateEventA(NULL, FALSE, FALSE, NULL);
            s_rthread = CreateThread(NULL, 1 << 20, pb_render_thread, NULL, 0, NULL);
            if (!s_pbq_work || !s_pbq_done || !s_rthread) s_async_on = 0;
            fprintf(stderr, "[ASYNC] GPU commands on a render thread: %s\n", s_async_on ? "on" : "failed, off");
        }
    }
    /* Not g_doa3_post_movie: only the USA build ever sets it (0.0.195 never
     * switched on). Ten seconds of frames keeps boot synchronous; a movie
     * owning the screen or netplay switches back. */
    (void)g_doa3_post_movie;
    /* Rollback branch: the rollback tasks checkpoint and replay the renderer
     * from the game thread, so translation stays at kick-off while on. */
    {   extern int doa3_rollback_tasks_enabled(void);
        extern int doa3_native_frame_active(void);
        if (doa3_rollback_tasks_enabled() || netplay_active()) {
            /* rollback.139, DOA3_NETPLAY_ASYNC=1 (or 2): the render thread in
             * netplay too, never during a resimulation */
            return s_async_on && pb_net_async() && g_doa3_frames_presented > 600 &&
                   !doa3_movie_host_owns_screen() && !doa3_native_frame_active();
        }
    }
    return s_async_on && g_doa3_frames_presented > 600 && !doa3_movie_host_owns_screen() && !netplay_active();
}

/* Game thread: wait for the render thread, keeping the window alive. */
static void pb_wait(int (*done)(LONG), LONG arg)
{
    extern void doa3_pump_messages(void);
    while (!done(arg)) {
        MsgWaitForMultipleObjects(1, &s_pbq_done, FALSE, 2, QS_ALLINPUT);
        doa3_pump_messages();
    }
}
static int pb_is_drained(LONG unused) { (void)unused; return pbq_empty(); }
static int pb_frame_is_done(LONG f) { return s_frames_done >= f; }
/* rollback.139: wait until the render thread has translated everything
 * queued (before the game thread touches the renderer itself). */
void doa3_pb_drain(void)
{
    if (s_async_active && s_async_on > 0 && !pbq_empty()) pb_wait(pb_is_drained, 0);
}

static void pbq_push(const PbItem *it)
{
    while (s_pbq_tail - s_pbq_head >= PBQ_N - 1) {         /* full: let it catch up */
        extern void doa3_pump_messages(void);
        MsgWaitForMultipleObjects(1, &s_pbq_done, FALSE, 2, QS_ALLINPUT);
        doa3_pump_messages();
    }
    s_pbq[s_pbq_tail % PBQ_N] = *it;
    MemoryBarrier();
    InterlockedIncrement(&s_pbq_tail);
    SetEvent(s_pbq_work);
}

/* End of a frame (D3DDevice_Swap's FLIP_STALL reached the "GPU"): show it,
 * pump the window, and run the vertical-blank interrupt the display would
 * raise -- CMiniport's VBlank handler (0x1E4AA0, this = dev+0x2268) bumps
 * the vblank count, completes pending flips, signals the vblank event and
 * calls the game's vertical-blank callback. 3.0 does the equivalent by hand
 * in its SetFence override. Called after KickOff has finished its own work,
 * with every guest register put back afterwards. */
void sub_001E4AA0(void);
/* 60 Hz frame pacing (3.0: the Present-wrapper pacer in
 * reference/recomp_manual_30.c). On hardware the flip waits for the vertical
 * blank, and every per-frame counter in the game follows the flips 1:1; here
 * the flip completes at once, so the game free-ran at ~500 frames/s (the
 * twenty-eighth run showed the legal screen for 8 captured frames and the
 * TECMO logo for one). Hold each flip to the next 1/60 s deadline. While
 * waiting, give the CPU to ready worker fibers -- on hardware the CRI
 * decoder/streaming threads run while the game thread waits for vblank. */
/* 1.0.2.8: set by the hand edit in sub_0006BF10 (Omega's after-image GPU
 * delay loop); this frame takes three vertical blanks, as on hardware. */
volatile long g_doa3_gpu_delay_frame;
static void d3d4134_pace(void)
{
    /* Controlled sessions schedule worker laps from the deterministic clock,
     * never from how long the host took to render/present the frame.
     * rollback.20: the sync test still holds each flip to 60 Hz of wall
     * time (no worker laps while waiting); other controlled sessions run
     * unpaced as before. */
    extern int g_doa3_pace_det;
    int det = g_xbox_det_active;
    if (det && !g_doa3_pace_det) return;
    extern int xbox_fiber_workers_ready(void);
    extern int xbox_fiber_is_primary(void);
    extern void xbox_fiber_yield(void);
    extern int doa3_workers_may_run(void);
    extern int netplay_active(void);
    static LONGLONG s_qpf, s_next, s_lap_est;
    static HANDLE s_timer;
    LARGE_INTEGER now;
    LONGLONG period;
    {   /* rollback.218: a spectator catching up with the session runs unpaced */
        extern int netboot_fast_forward(void);
        if (netboot_fast_forward()) { s_next = 0; return; }
    }
    if (!s_qpf) {
        LARGE_INTEGER f;
        QueryPerformanceFrequency(&f);
        s_qpf = f.QuadPart;
        s_timer = CreateWaitableTimerExW(NULL, NULL, 0x00000002 /* HIGH_RESOLUTION */,
                                         TIMER_MODIFY_STATE | SYNCHRONIZE);
        if (!s_timer)
            s_timer = CreateWaitableTimerExW(NULL, NULL, 0, TIMER_MODIFY_STATE | SYNCHRONIZE);
    }
    period = s_qpf / 60;
    if (det) {
        /* rollback.35: on the controlled clock the voice cursors the game sees
         * advance 800 samples per frame while the voices it hears run on the
         * sound card's clock, so the frame rate must follow that clock, not
         * just QPC: the two drift apart, and CRI's streams, written ahead of
         * the cursor the game sees, then run dry or get overwritten while
         * heard. Keep the heard voices within two frames of it by running
         * frames 2 % slower or faster. Wall-clock only; no guest-visible
         * effect. */
        int lead = ds_det_lead();
        if (lead > 1600) period -= period / 50;
        else if (lead < -1600) period += period / 50;
        {   /* rollback.114: netplay time sync -- the game that runs ahead of
             * the other one stretches its frames */
            extern long long netboot_pace_extra(long long period);
            period += (LONGLONG)netboot_pace_extra((long long)period);
        }
    }
    QueryPerformanceCounter(&now);
    if (!s_next) s_next = now.QuadPart;
    s_next += period;
    if (InterlockedExchange(&g_doa3_gpu_delay_frame, 0) && !det)
        s_next += 2 * period;   /* the console's GPU stall: 20 fps, as on hardware */
    if (det) {
        /* rollback.53: on the controlled clock the hold follows the lockstep
         * sound clock, which advanced for it (ds_det_frame); a replayed
         * frame's delay loop no longer stretches the next real frame */
        extern int ds_det_take_held(void);
        s_next += ds_det_take_held() * period;
    }
    /* overran by more than 8 frames: write the hitch off, re-anchor */
    if (now.QuadPart - s_next > period * 8) s_next = now.QuadPart;
    /* 1.0.2: a worker lap cannot be interrupted, and while a movie plays one
     * lap is the decode of a whole picture (up to ~15 ms). Started with only
     * a few ms left before the vblank, it overran it: in the movies about a
     * third of the frames came 1-10 ms late and the next one early, so the
     * pictures were held for uneven times. A lap now starts only if the
     * longest recent lap fits in the time left, except the first lap of a
     * frame, which always runs (no worker can be starved; on a PC whose
     * decode is longer than a frame that lap is as late as before; with the
     * vblank aligned below, that first lap comes at the start of the frame). The
     * estimate decays by 1/32 per frame, so ordinary laps (well under 1 ms)
     * are never held back once a movie is over. Not during netplay. */
    s_lap_est -= s_lap_est / 32;
    int laps_this_frame = 0;
    {   /* the guest vblank fires at this frame's deadline (xbox_fiber.c), so
         * the workers it wakes -- the movie decoder -- start their lap at the
         * beginning of the next frame with the whole frame ahead of them */
        extern void xbox_fiber_vblank_align(long long deadline);
        if (!det) xbox_fiber_vblank_align(s_next);   /* the controlled clock has its own vblank */
    }
    for (;;) {
        LONGLONG rem;
        QueryPerformanceCounter(&now);
        rem = s_next - now.QuadPart;
        if (rem <= 0) {
            extern void xbox_fiber_vblank_tick(void);
            if (!det) xbox_fiber_vblank_tick();   /* the deadline's vblank, now */
            break;
        }
        extern int xbox_fiber_is_coroutine(void);
        extern void xbox_fiber_vblank_tick(void);
        if (!det) xbox_fiber_vblank_tick();
        int lap_fits = !laps_this_frame || rem > s_lap_est || netplay_active();
        if (!det && rem * 1000 > s_qpf && lap_fits && (xbox_fiber_is_primary() || xbox_fiber_is_coroutine()) &&
            doa3_workers_may_run() && xbox_fiber_workers_ready()) {
            LONGLONG worker_begin = doa3_perf_now();
            LARGE_INTEGER lap_begin, lap_end;
            QueryPerformanceCounter(&lap_begin);
            xbox_fiber_yield();             /* a worker lap while we wait */
            QueryPerformanceCounter(&lap_end);
            ++laps_this_frame;
            if (lap_end.QuadPart - lap_begin.QuadPart > s_lap_est)
                s_lap_est = lap_end.QuadPart - lap_begin.QuadPart;
            if (worker_begin) {
                LONGLONG elapsed = doa3_perf_now() - worker_begin;
                s_frame_perf.workers += elapsed;
                if (elapsed > s_frame_perf.longest_worker)
                    s_frame_perf.longest_worker = elapsed;
            }
            continue;
        }
        if (s_timer && rem * 2000 > s_qpf) {
            LARGE_INTEGER due;
            LONGLONG wait = rem - s_qpf / 2000;
            if (wait > s_qpf / 1000) wait = s_qpf / 1000;   /* re-check workers each ms */
            due.QuadPart = -(wait * 10000000 / s_qpf);
            if (SetWaitableTimer(s_timer, &due, 0, NULL, NULL, FALSE))
                WaitForSingleObject(s_timer, 20);
            else
                Sleep(0);
        } else {
            YieldProcessor();
        }
    }
}

/* The screenshot that goes with a menu-requested method trace (the frame
 * doa3_mtrace_frame picked), just before it is presented. rollback.483:
 * the DOA3_CAPTURE_FRAMES ranges are gone. */
extern unsigned g_doa3_frames_presented;   /* nv2a_pgraph_d3d11.c */
static void d3d4134_capture_frame(unsigned frame)
{
    if (g_doa3_aa_shot && frame == g_doa3_aa_shot) {
        extern void doa3_capture_backbuffer(const char *path);
        char path[64];
        sprintf(path, "aa_%05u.bmp", frame);
        doa3_capture_backbuffer(path);
    }
}

/* Method trace of chosen frames (the automatic captures' 305-310 and
 * 590-612, or the menu's request) writes mtrace_NNNN.txt with every NV2A
 * method of frame NNNN. Called at each flip with the number of the frame
 * that comes next. */
/* Method-trace files: one ~3 MB text file per traced frame on busy stages,
 * written by ~130k small fprintf calls. A 4 MB stdio buffer turns that into
 * a handful of large writes instead of hundreds of 4 KB ones. */
static FILE *doa3_mtrace_open(const char *name)
{
    FILE *f = doa3_diag_fopen(name, "w");
    if (f) setvbuf(f, NULL, _IOFBF, 4u << 20);
    return f;
}

volatile LONG g_doa3_trace_request;   /* set by the menu (General > Logging) */
volatile LONG g_doa3_trace_frames;    /* 1.0.2: frames still to trace (Debug tab) */
static void doa3_mtrace_frame(unsigned next)
{
    extern FILE *g_doa3_mtrace;
    extern void pgraph_mtrace_flush_run(void);
    static int s_init, s_n;
    static unsigned s_lo[8], s_hi[8];
    int k;
    if (!s_init) {
        const char *e = doa3_auto_capture_enabled() ? "305-310,590-612" : "";
        s_init = 1;
        while (*e && s_n < 8) {
            char *end; unsigned a = strtoul(e, &end, 10), b = a;
            if (end == e) break;
            if (*end == '-') { e = end + 1; b = strtoul(e, &end, 10); }
            if (a) { s_lo[s_n] = a; s_hi[s_n] = b; s_n++; }
            e = (*end == ',') ? end + 1 : end;
        }
    }
    if (g_doa3_mtrace) { pgraph_mtrace_flush_run(); fclose(g_doa3_mtrace); g_doa3_mtrace = NULL; }
    {   /* Debug > Diagnostics > "Trace the next frame": one method trace plus
         * its screenshot, on demand (works with automatic captures off). */
        extern volatile LONG g_doa3_trace_request;
        /* 1.0.2: Debug > "Trace the next N frames" counts down here, one
         * trace per frame end. */
        if (InterlockedExchange(&g_doa3_trace_request, 0) ||
            (g_doa3_trace_frames > 0 && InterlockedDecrement(&g_doa3_trace_frames) >= 0)) {
            char path[64];
            g_doa3_aa_shot = next;
            sprintf(path, "mtrace_manual_%05u.txt", next);
            g_doa3_mtrace = doa3_mtrace_open(path);
            fprintf(stderr, "[TRACE] requested from the menu: tracing frame %u -> %s + aa_%05u.bmp\n", next, path, next);
            return;
        }
    }
    for (k = 0; k < s_n; k++)
        if (next >= s_lo[k] && next <= s_hi[k]) {
            char path[64];
            sprintf(path, "mtrace_%04u.txt", next);
            g_doa3_mtrace = doa3_mtrace_open(path);
            return;
        }
    if (!doa3_auto_capture_enabled()) return;
    /* The frame-buffer-effect captures (mtrace_fb_* plus aa_*.bmp on the
     * first draw that samples a frame buffer, then every 10 s) are gone
     * (0.1.3): Omega's after-image they were added for was fixed long ago,
     * and the REPLAY -> WINNER cross-fade samples a frame buffer at every
     * match end, so they fired there -- the ~80 ms capture held the
     * cross-fade's first frame (the REPLAY outline without its fill) on
     * screen for 4-5 refreshes instead of one. */
    /* The movie-end captures (mtrace_mvend_* plus mvend_*.bmp at +1, +6,
     * +15, +30 and +60 frames after each of the first four movies, ~22 MB
     * per screenshot at 32:9) are gone (0.0.136). */
    /* Multisampled screens (character select): trace and screenshot one frame
     * two seconds after each switch into 2x2 supersampling (at most 6). */
    {   extern uint32_t doa3_aa_resolve_source(void);
        static int s_prev, s_cnt; static unsigned s_at;
        int on = doa3_aa_resolve_source() != 0;
        if (on && !s_prev && s_cnt < 6) { s_at = next + 120; s_cnt++; }
        s_prev = on;
        if (s_at && next == s_at) {
            char path[64];
            s_at = 0;
            g_doa3_aa_shot = next;
            sprintf(path, "mtrace_aa_%05u.txt", next);
            g_doa3_mtrace = doa3_mtrace_open(path);
            fprintf(stderr, "[AA] tracing frame %u (multisampled screen) -> %s + aa_%05u.bmp\n", next, path, next);
            return;
        }
    }
    /* The periodic traces (four consecutive frames every 1500, at most 48
     * files) are gone: on a tester's low-end PC the four ~3 MB X Octagon
     * traces at frame 3000 froze the game for ~10 s (the log's 5-second
     * [DRAW] lines: frames 2971 -> 3000 -> 3002). Event-triggered traces
     * (multisampled screens, frame-buffer effects, movie ends) remain. */
}

/* Every 5 s, always (0.0.181): where the host thread's frame time went,
 * averaged over all frames and over the frames that missed 60 fps (interval
 * > 17.5 ms). game = guest code outside push-buffer translation, pb =
 * translation (state and draws), flush/aux = end of frame, present =
 * compose + overlay + DXGI, pace = the 60 Hz wait (CRI workers run inside
 * it). Draws per frame from the translator's counter. One line per 5 s;
 * at most 720 lines (an hour). */
#include "../../nv2a/nv2a_pgraph_d3d11.h"
static void perf_5s(double interval, const double ph[7], double present, double ms)
{
    static double sum[2][8]; static unsigned n[2], frames; static double worst;
    static DWORD s_next; static unsigned s_lines; static uint32_t s_draws_prev;
    PgraphD3D11Stats st;
    uint32_t draws;
    double v[8];
    int k, slow;
    (void)ms;
    if (interval < 0.0 || ph[0] < 0.0) return;
    pgraph_d3d11_get_stats(&st);
    draws = st.draw_calls - s_draws_prev; s_draws_prev = st.draw_calls;
    v[0] = interval; v[1] = ph[0]; v[2] = ph[1]; v[3] = ph[2] + ph[3];
    v[4] = present; v[5] = ph[5] < 0 ? 0 : ph[5]; v[6] = ph[6] < 0 ? 0 : ph[6]; v[7] = (double)draws;
    slow = interval > 17.5;
    for (k = 0; k < 8; k++) { sum[0][k] += v[k]; if (slow) sum[1][k] += v[k]; }
    n[0]++; if (slow) n[1]++;
    if (interval > worst) worst = interval;
    frames++;
    if (!s_next) s_next = GetTickCount() + 5000;
    if ((int)(GetTickCount() - s_next) < 0) return;
    if (s_lines < 720 && n[0]) {
        int r;
        s_lines++;
        fprintf(stderr, "[PERF-5S] frames %u (%u over 17.5 ms, worst %.1f ms)", n[0], n[1], worst);
        for (r = 0; r < 2; r++) {
            double c = n[r] ? (double)n[r] : 1.0;
            if (r && !n[1]) break;
            fprintf(stderr, " | %s: interval %.2f game %.2f pb %.2f flush+aux %.2f present %.2f pace %.2f (workers %.2f) draws %.0f",
                    r ? "slow" : "all", sum[r][0] / c, sum[r][1] / c, sum[r][2] / c, sum[r][3] / c,
                    sum[r][4] / c, sum[r][5] / c, sum[r][6] / c, sum[r][7] / c);
        }
        fprintf(stderr, "\n");
    }
    memset(sum, 0, sizeof sum); n[0] = n[1] = 0; worst = 0.0; frames = 0;
    s_next = GetTickCount() + 5000;
}

/* 1.0: D3DDevice_SetGammaRamp (0x1DC360, stdcall flags, ramp). The game's
 * Options > Video > Regulator builds a 3 x 256-byte ramp at 0xA48928 from
 * gamma / brightness / contrast (0x17B800) and sets it with flags 1, so the
 * XDK queues it for the vblank handler 0x1E4C80 to write into the DAC
 * palette (0x1E1B64, PRMDIO, a stub here). Hand the ramp to the present
 * blit instead, whichever way it is set. */
void sub_001DC360_gen(void);
void sub_001DC360(void)
{
    extern void d3d8_gamma_set(const unsigned char ramp[768]);
    uint32_t ramp = MEM32(esp + 8);
    if (ramp) d3d8_gamma_set((const unsigned char *)XBOX_PTR(ramp));
    if (DOA3_IS_PAL()) { extern void eu_sub_001DCCA0_gen(void); eu_sub_001DCCA0_gen(); }
    else sub_001DC360_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* Dip LedgeThrowDamage (0.2.19, 0.2.20). The ledge handler 0xA92C0 carries a
 * throw's damage into the fall (AccumulatedThrowOrHoldDamage 0x9B2858[side])
 * and GetMoveDamage adds it to every fall-type-3 impact. With one ledge there
 * is one impact. Crossing a second ledge (Lorelei Tier 1 -> 3, 3 -> 4) reruns
 * the handler, which stores 0 because the victim is no longer THROWN / HELD,
 * so the throw's damage is lost; just keeping it (0.2.19) put it on both the
 * impact and the landing. Now the hand edit in sub_000A92C0_gen keeps it at
 * the second ledge and marks the side, and after the hit pass 0xB9140 the
 * first damage taken (SustainedDamage +0x22, or health +0x20 dropping) clears it, so it lands once,
 * with the first impact. */
/* GetFallDamageForPlayer (0xA68A0-ish, Lorelei second-ledge phase 0x9B243E
 * == 5) deals 5 for the ledge impact only in moves 0x425B / 0x425C. Matt's
 * trace of 46T over the edge: impact in 0x425E, landing in 0x4267 (the
 * instant-throw fall: 0x425B, then 0x4265), so it dealt 25 + 25 (35 + 35). */
int doa3_ledge_impact_move(uint32_t move)
{
    /* Matt's move table: 0x425B / 0x425C HC_CASTLE_FR_UP / _DW (roof hit
     * fall, 5 damage), 0x425D / 0x425E HC_CASTLE2_FR_UP / _DW (the stage
     * transition fall, face up / face down). 0.2.27 guessed 0x425F. */
    return dip_get(DIP_LEDGE_THROW_DAMAGE) && (move == 0x425D || move == 0x425E);
}

static uint8_t s_ledge_carry[2];
static uint16_t s_ledge_hp[2];
int doa3_ledge_throw_keep(uint32_t side)
{
    uint16_t mv;
    if (side > 1 || !dip_get(DIP_LEDGE_THROW_DAMAGE)) return 0;
    mv = MEM16(0x59CF86 + side * 0x68);       /* the victim's ledge-fall move */
    if (mv != 0x423E && mv != 0x4241) return 0;
    if (!MEM16(0x9B2858 + side * 2)) return 0;
    s_ledge_carry[side] = 1;
    s_ledge_hp[side] = MEM16(0x59CF78 + side * 0x68);
    return 1;
}
void sub_000B9140_gen(void);
void sub_000B9140(void)
{
    CALL_GEN(000B9140, 000B9380);
    for (unsigned side = 0; side < 2; ++side) {
        if (!s_ledge_carry[side]) continue;
        if (MEM16(DOA3_VA(0x59CF7A) + side * 0x68) ||               /* the impact landed: */
            MEM16(DOA3_VA(0x59CF78) + side * 0x68) < s_ledge_hp[side]) { /* sustained, or health down */
            MEM16(DOA3_VA(0x9B2858) + side * 2) = 0;
            s_ledge_carry[side] = 0;
        } else if (!MEM8(DOA3_VA(0x9B25BC) + side) || MEM8(DOA3_VA(0x596A37)) != 1) {
            s_ledge_carry[side] = 0;                       /* fall over / round over */
        }
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* Dip InvertedTagAttacks: in co-op Tag play, FUN_00012470 (same VA 0x12470 in
 * JAPAN and EUROPE) reads the inactive partner's F+P+K tag-in input and passes
 * the direction through FUN_0001C570, which flips Left/Right using the active
 * fighter's PlayerDisplayDirection. While the active fighter is back-facing
 * (0x4DA19C[side] != 0 / EU 0x4DABDC[side] != 0), SetPlayerAngle has already
 * inverted PlayerDisplayDirection (except during moves 0x90..0x95), so the
 * inactive partner's 6F+P+K (0xCC) and 4F+P+K (0xCD) come out swapped. When
 * the dip switch is on, swap 0xCC <-> 0xCD in that back-facing state. */
void sub_00012470_gen(void);
void sub_00012470(void)
{
    uint32_t side = eax & 1u;
    CALL_GEN(00012470, 00012470);
    if (dip_get(DIP_INVERTED_TAG_ATTACKS)) {
        uint32_t mv = eax & 0xFFFFu;
        if ((mv == 0xCCu || mv == 0xCDu) &&
            MEM8((DOA3_IS_PAL() ? 0x4DABDCu : 0x4DA19Cu) + side) != 0u) {
            uint16_t cur = MEM16((DOA3_IS_PAL() ? 0x59D998u : 0x59CF58u) + side * 0x68u + 0x2Eu);
            if (cur < 0x90u || cur > 0x95u)
                eax = (eax & ~0xFFFFu) | (mv == 0xCCu ? 0xCDu : 0xCCu);
        }
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* Dip BufferedBackdashFreestep: in ProcessIdleAndGuardInputs_ai (JP 0x1A611,
 * EU 0x1A631), DOA3 pushes the directional-fallback move into NextMoveBuffer
 * even when the tail of NextMoveBuffer already holds the exact same move ID.
 * When Back Dash (44) is buffered out of recovery while continuing to hold
 * back, a stale WALK_BACKWARDS (2) stays in NextMoveBuffer[0] through the
 * entire Back Dash, delays Free Step 4 (0x1E) by 1 frame, and then the
 * trailing 2 immediately cancels Free Step 4 into WALK_BACKWARDS on frame 1.
 * DOA2U (FUN_0001D390 at 0x1D619-0x1D62B) fixes this by skipping the push
 * when idx >= 1 and NextMoveBuffer[side][idx - 1] == move. */
int doa3_skip_dup_idle_move(uint32_t side, uint8_t idx, uint16_t move)
{
    if (!dip_get(DIP_BUFFERED_BACKDASH_FREESTEP)) return 0;
    if ((int8_t)idx < 1 || side > 1u) return 0;
    uint32_t buf_va = DOA3_IS_PAL() ? 0x4DABE0u : 0x4DA1A0u;
    uint16_t prev = MEM16(buf_va + (side * 4u + (uint32_t)((int8_t)idx - 1)) * 2u);
    return prev == move;
}

/* 1.0.2: Debug > Frame advance. At the end of a frame (after it was shown)
 * the game thread is held while g_doa3_frame_pause is set; each step lets
 * one more frame run. While held, the window is redrawn with the last
 * finished frame and the overlay, messages are pumped, the audio output is
 * silent (audio_apply_volume) and the watchdog stays quiet. With "trace
 * each step", the stepped frame is traced: the trace is armed here for the
 * next frame, as doa3_mtrace_frame does at a frame end. Never during online
 * play or while a movie owns the screen. The guest's clocks stand still
 * while held (xbox_clock_hold): with them running, the first frame after a
 * hold saw all the held time pass at once. */
volatile LONG g_doa3_frame_pause;      /* UI: hold at frame ends */
volatile LONG g_doa3_frame_steps;      /* UI: frames to let through */
volatile LONG g_doa3_frame_paused;     /* the game thread is being held */
volatile LONG g_doa3_frame_step_trace; /* UI: trace each stepped frame */
volatile LONG g_doa3_frame_slow_ms;    /* UI: extra milliseconds per frame (debug) */
static void doa3_frame_pause_point(void)
{
    extern int netplay_active(void);
    extern int doa3_movie_host_owns_screen(void);
    extern long d3d8_PresentPaused(int buf);
    extern void d3d8_Lock(void), d3d8_Unlock(void);
    extern void doa3_pump_messages(void);
    extern void xbox_clock_hold(int on);
    extern void xbox_clock_advance(LONGLONG ticks);
    static LONGLONG s_step_began;   /* QPC when the last step's frame started */
    LARGE_INTEGER now, freq;
    int buf = -1;
    if (g_doa3_frame_slow_ms > 0 && !netplay_active()) {
        /* Debug > "Simulate a slow PC": every frame takes this much longer,
         * with every clock running, to reproduce what slow machines see. */
        Sleep((DWORD)g_doa3_frame_slow_ms);
    }
    if (!g_doa3_frame_pause) return;
    /* 1.0.4: 2 = the Esc menu's "Pause while this menu is open", which may
     * also hold a movie (the game's menus play movies behind them; the
     * guest's clocks and sound stand still, so it resumes in step). Frame
     * advance (1) still never stops a movie. */
    if (netplay_active() || (doa3_movie_host_owns_screen() && g_doa3_frame_pause != 2)) {
        InterlockedExchange(&g_doa3_frame_pause, 0);
        InterlockedExchange(&g_doa3_frame_steps, 0);
        return;
    }
    if (g_doa3_frame_steps > 0) {          /* a step already granted: hold after it */
        InterlockedDecrement(&g_doa3_frame_steps);
        if (g_doa3_frame_steps > 0) return;
    }
    /* Stop the guest's clocks first: the drain below waits for the render
     * thread, which is slow while each frame is traced, and none of that
     * time should reach the game. */
    xbox_clock_hold(1);
    InterlockedExchange(&g_doa3_frame_paused, 1);
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    if (s_async_active) {
        /* Let the render thread finish everything queued, then show the
         * newest finished copy (the frame the game just ended). */
        LONG f;
        pb_wait(pb_is_drained, 0);
        f = s_frames_done;
        if (s_buf_frame[f & 1] == f) buf = (int)(f & 1);
    }
    {   /* A stepped frame should look like 1/60 s to the game: credit the
         * clock with what its run fell short of that. */
        LONGLONG period = freq.QuadPart / 60;
        if (s_step_began && now.QuadPart - s_step_began < period)
            xbox_clock_advance(period - (now.QuadPart - s_step_began));
        s_step_began = 0;
    }
    fprintf(stderr, "[PAUSE] held after frame %u\n", g_doa3_frames_presented);
    while (g_doa3_frame_pause && g_doa3_frame_steps <= 0) {
        if (s_async_active) d3d8_Lock();
        d3d8_PresentPaused(buf);
        if (s_async_active) d3d8_Unlock();
        doa3_pump_messages();
        Sleep(15);
    }
    if (g_doa3_frame_pause && g_doa3_frame_steps > 0) {
        /* The step's frames run now (one per press); the hold comes back
         * at the end of the last. */
        if (g_doa3_frame_step_trace) {
            if (s_async_active) d3d8_Lock();
            InterlockedExchange(&g_doa3_trace_request, 1);
            doa3_mtrace_frame(g_doa3_frames_presented + 1);
            if (s_async_active) d3d8_Unlock();
        }
    }
    if (g_doa3_frame_pause && g_doa3_frame_steps > 0) {
        QueryPerformanceCounter(&now);
        s_step_began = now.QuadPart;
    }
    xbox_clock_hold(0);
    InterlockedExchange(&g_doa3_frame_paused, 0);
}

static LONGLONG s_gap_pace;   /* perf: pace time inside the last present-to-entry gap */
static void d3d4134_frame_done(uint32_t dev, unsigned async_frame)
{
    { void hcam_frame_end(void); extern void hcam_frame_done(void); hcam_frame_end(); hcam_frame_done(); }   /* rollback.202: the game's camera back, every frame (resims too) */
    { void free_camera_frame_restore(void); free_camera_frame_restore(); }   /* rollback.188: restore slot before rollback snapshots & resims too */
    {   extern void doa3_world_map_apply(void);
        doa3_world_map_apply();
        menu_shortcut_frame();      /* rollback.234/235: who pressed Start (offline too) */
        d2s_frame();                /* rollback.480: DOA2U stages' test screenshots / autopilot */
        /* rollback.238: the game's soft reset, 0x89AC0: Start + Back held on
         * a controller (0x73C8D0 + n * 0x2C) for 180 calls, counted at
         * 0x5C9368 + n * 4, calls 0x89820. In netplay (a session, a
         * recording, a spectator alike) the counts start again every frame,
         * so it never fires. Not an override of 0x89AC0: it is in the
         * game-flow task's explicit continuation (rollback_match.py), which
         * runs the lifted body, not a wrapper (rb237 failed that check). */
        {   extern int netboot_active(void);
            if (netboot_active()) {
                unsigned n;
                for (n = 0; n < 4u; n++) MEM32(0x5C9368u + n * 4u) = 0;
            } } }
    {   extern void doa3_prof_set_thread(void);
        static int s_prof_reg;
        if (!s_prof_reg) { s_prof_reg = 1; doa3_prof_set_thread(); } }
    extern void pgraph_d3d11_flush(void);
    extern void doa3_present_frame(void);
    uint32_t sv_eax = eax, sv_ecx = ecx, sv_edx = edx, sv_ebx = ebx;
    uint32_t sv_esi = esi, sv_edi = edi, sv_esp = esp, sv_seh = g_seh_ebp;
    int perf_on = doa3_perf_begin() != 0;      /* [PERF-PHASE] lines only with diagnostics */
    LONGLONG entry = doa3_perf_now(), flushed, prepared, presented;
    if (doa3_native_frame_active()) {         /* rollback replay: no present */
        extern void d3d8_ReplayFrameComplete(void);
        pgraph_d3d11_flush();
        ++g_doa3_frames_presented;
        doa3_native_frame_flip();
        {   /* rollback.80: a whole-match sync rollback replays the clock
             * where the native frame steps it (DOA3_DET_BOOT, below) */
            extern int g_doa3_replay_step_at_present;
            extern void xbox_det_frame(void);
            if (g_doa3_replay_step_at_present) { xbox_det_frame(); ds_det_frame(); }
        }
        doa3_deliver_dpcs();
        d3d8_ReplayFrameComplete();
        goto frame_callback;
    }
    {   /* rollback.26, DOA3_DET_BOOT: one controlled-clock frame per
         * presented frame, with DirectSound's game-visible voice cursors on the
         * same clock (ds_det_*). */
        extern int g_doa3_det_boot;
        extern void xbox_det_frame(void);
        if (g_doa3_det_boot) {
            if (!ds_det_active()) {
                int ok = ds_det_begin();
                fprintf(stderr, "[DET-BOOT] frame %u: DirectSound on the controlled clock%s\n",
                        g_doa3_frames_presented, ok ? "" : " REFUSED");
            }
            xbox_det_frame();
            ds_det_frame();
            {   extern void netboot_frame(unsigned frame);
                netboot_frame(g_doa3_frames_presented); }   /* rollback.89: netplay hash check, acks */
            {   /* rollback.43, DOA3_DET_HASH=n (frames, e.g. 60): every n
                 * frames on the controlled clock from boot, a hash of the whole
                 * guest RAM and of each 8 MB slice. Two PCs run the same build
                 * with no input; the first line that differs gives the frame,
                 * and the slices where it is. */
                static int s_hash_every = -1;
                if (s_hash_every < 0) { const char *e = getenv("DOA3_DET_HASH"); s_hash_every = e ? atoi(e) : 0; }
                if (s_hash_every > 0 && g_doa3_frames_presented % (unsigned)s_hash_every == 0) {
                    extern void *xbox_GetMemoryBase(void);
                    extern size_t xbox_GetMemorySize(void);
                    extern unsigned long long doa3_hash_bytes(const void *data, size_t bytes);
                    const unsigned char *ram = (const unsigned char *)xbox_GetMemoryBase();
                    size_t size = xbox_GetMemorySize(), slice = 8u << 20, at;
                    char line[512]; int n;
                    n = snprintf(line, sizeof line, "[DET-HASH] frame %u: %016llX |", g_doa3_frames_presented,
                                 doa3_hash_bytes(ram, size));
                    for (at = 0; at < size && n < (int)sizeof line - 12; at += slice)
                        n += snprintf(line + n, sizeof line - n, " %08X",
                                      (unsigned)doa3_hash_bytes(ram + at, size - at < slice ? size - at : slice));
                    fprintf(stderr, "%s\n", line);
                }
            }
            {   /* rollback.45, DOA3_DET_BLOCKS=n: at frame n (and every 600
                 * frames after it), the hash of every 64 KB block of guest
                 * RAM, 16 per line with the first block's address, so two
                 * PCs' logs show which blocks differ. */
                static int s_blocks_at = -1;
                if (s_blocks_at < 0) { const char *e = getenv("DOA3_DET_BLOCKS"); s_blocks_at = e ? atoi(e) : 0; }
                if (s_blocks_at > 0 && g_doa3_frames_presented >= (unsigned)s_blocks_at &&
                    (g_doa3_frames_presented - (unsigned)s_blocks_at) % 600u == 0) {
                    extern void *xbox_GetMemoryBase(void);
                    extern size_t xbox_GetMemorySize(void);
                    extern unsigned long long doa3_hash_bytes(const void *data, size_t bytes);
                    const unsigned char *ram = (const unsigned char *)xbox_GetMemoryBase();
                    size_t size = xbox_GetMemorySize(), at, k;
                    for (at = 0; at + (64u << 10) <= size; at += 16u * (64u << 10)) {
                        char line[256]; int n = snprintf(line, sizeof line, "[DET-BLOCKS] frame %u %08X:",
                                                         g_doa3_frames_presented, (unsigned)at);
                        for (k = 0; k < 16 && at + (k + 1) * (64u << 10) <= size; ++k)
                            n += snprintf(line + n, sizeof line - n, " %08X",
                                          (unsigned)doa3_hash_bytes(ram + at + k * (64u << 10), 64u << 10));
                        fprintf(stderr, "%s\n", line);
                    }
                }
            }
            {   /* rollback.69, DOA3_DET_RAW=addr[,addr...] (64 KB blocks, hex):
                 * at frames 660 and 6060 on the controlled clock, the raw bytes
                 * of those blocks, 64 per line, so two PCs' logs show exactly
                 * which values differ in a block DET-BLOCKS flagged. */
                static int s_raw_n = -1;
                static uint32_t s_raw[8];
                if (s_raw_n < 0) {
                    const char *e = getenv("DOA3_DET_RAW");
                    s_raw_n = 0;
                    while (e && *e && s_raw_n < 8) {
                        char *end;
                        unsigned long v = strtoul(e, &end, 16);
                        if (end == e) break;
                        s_raw[s_raw_n++] = (uint32_t)v & ~0xFFFFu;
                        e = *end == ',' ? end + 1 : end;
                    }
                }
                if (s_raw_n > 0 && (g_doa3_frames_presented == 660u || g_doa3_frames_presented == 6060u)) {
                    extern void *xbox_GetMemoryBase(void);
                    extern size_t xbox_GetMemorySize(void);
                    const unsigned char *ram = (const unsigned char *)xbox_GetMemoryBase();
                    size_t size = xbox_GetMemorySize();
                    int b, j, k;
                    for (b = 0; b < s_raw_n; ++b) {
                        if ((size_t)s_raw[b] + 0x10000u > size) continue;
                        for (j = 0; j < 0x10000; j += 64) {
                            char line[200]; int n = snprintf(line, sizeof line, "[DET-RAW] frame %u %08X:",
                                                             g_doa3_frames_presented, s_raw[b] + (unsigned)j);
                            for (k = 0; k < 64; ++k)
                                n += snprintf(line + n, sizeof line - n, "%02X", ram[s_raw[b] + j + k]);
                            fprintf(stderr, "%s\n", line);
                        }
                    }
                    fflush(stderr);
                }
            }
        }
    }
    if (!async_frame) {
        pgraph_d3d11_flush();
        flushed = entry ? doa3_perf_now() : 0;
        d3d4134_capture_frame(++g_doa3_frames_presented);
        doa3_mtrace_frame(g_doa3_frames_presented + 1);
    } else {
        /* The render thread flushes and copies each frame; wait for the one
         * before this, so the game is at most one frame ahead (netplay
         * DOA3_NETPLAY_ASYNC=2: for this one). rollback.139: the frame is
         * counted here, on the game thread, as when synchronous. */
        pb_wait(pb_frame_is_done, (LONG)async_frame - (s_net_async == 2 && rollback_tasks_on() ? 0 : 1));
        flushed = entry ? doa3_perf_now() : 0;
        ++g_doa3_frames_presented;
    }
    { void doa3_adx_frame(unsigned frame); doa3_adx_frame(g_doa3_frames_presented); }
    { void game_audio_bgm_watch(void); game_audio_bgm_watch(); }
    game_audio_frame();               /* game volumes, streamer mode */
    {   extern void netplay_poll(void);
        netplay_poll(); }             /* rollback.92: the Online screen's connection (never polled on 3.1 before) */

    prepared = entry ? doa3_perf_now() : 0;
    /* 1.0.2: while a movie plays, wait for the frame's deadline first and
     * present after it, so every movie frame goes out on the 60 Hz grid.
     * Presenting first (as in gameplay, for the lowest input delay) put each
     * movie frame out whenever the game finished it, and the frames that
     * carried a picture decode (every other one) went out several ms later
     * than the rest. */
    extern int doa3_movie_host_owns_screen(void);   /* movie frames arriving */
    extern int netplay_active(void);
    int pace_first = !async_frame && doa3_movie_host_owns_screen() && !netplay_active();
    LONGLONG pace_first_ticks = 0;
    if (pace_first) {
        LONGLONG pace_begin = doa3_perf_now();
        doa3_frame_pause_point();
        d3d4134_pace();
        if (pace_begin) pace_first_ticks = doa3_perf_now() - pace_begin;
    }
    if (entry) {   /* hand the phase split to the frame capture (main.c) */
        extern double g_doa3_phase_ms[7]; extern unsigned g_doa3_phase_kicks;
        LARGE_INTEGER fq; double ms;
        QueryPerformanceFrequency(&fq); ms = 1000.0 / fq.QuadPart;
        g_doa3_phase_ms[0] = s_frame_perf.presented ?
            (entry - s_frame_perf.presented - s_gap_pace - s_frame_perf.pb) * ms : -1.0;
        g_doa3_phase_ms[1] = s_frame_perf.pb * ms;
        g_doa3_phase_ms[2] = (flushed - entry) * ms;
        g_doa3_phase_ms[3] = (prepared - flushed) * ms;
        g_doa3_phase_ms[4] = s_phase_prev_present ? s_phase_prev_present * ms : -1.0;
        g_doa3_phase_ms[5] = s_frame_perf.presented ? s_frame_perf.pace * ms : -1.0;
        g_doa3_phase_ms[6] = s_frame_perf.presented ? s_frame_perf.workers * ms : -1.0;
        g_doa3_phase_kicks = s_frame_perf.kicks;
    }
    {   /* 0.2.11: a skipped winner pose is rendered but not shown. The
         * asynchronous path shows the previous frame, so its decision is the
         * one recorded for that frame. */
        static int s_hold[2];
        int hold = round_hold_frame();
        if (!async_frame) { if (!hold) doa3_present_frame(); }
        else {
            extern void doa3_present_async(int buf);
            LONG f = (LONG)async_frame - (s_net_async == 2 && rollback_tasks_on() ? 0 : 1);
            s_hold[async_frame & 1] = hold;
            if (!s_hold[f & 1]) doa3_present_async(s_buf_frame[f & 1] == f ? (int)(f & 1) : -1);
            InterlockedExchange(&s_frames_presented, f);
        }
    }
    presented = entry ? doa3_perf_now() : 0;
    if (entry) {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        double ms = 1000.0 / frequency.QuadPart;
        perf_5s(s_frame_perf.presented ? (presented - s_frame_perf.presented) * ms : -1.0,
                g_doa3_phase_ms, (presented - prepared - pace_first_ticks) * ms, ms);
        if (perf_on && s_frame_perf.presented &&
            (presented - s_frame_perf.presented) * ms >= 25.0) {
            fprintf(stderr, "[PERF-PHASE] frame %u interval %.3f pace-prev %.3f workers-prev %.3f longest-worker %.3f before-flush %.3f pb-subset %.3f kicks %u flush %.3f auxiliary %.3f present %.3f end-qpc %lld\n",
                g_doa3_frames_presented,
                (presented - s_frame_perf.presented) * ms,
                s_frame_perf.pace * ms, s_frame_perf.workers * ms,
                s_frame_perf.longest_worker * ms,
                (entry - s_frame_perf.presented - s_gap_pace) * ms,
                s_frame_perf.pb * ms, s_frame_perf.kicks,
                (flushed - entry) * ms, (prepared - flushed) * ms,
                (presented - prepared) * ms, (long long)presented);
        }
        s_frame_perf.presented = presented;
        s_phase_prev_present = presented - prepared - pace_first_ticks;
        s_frame_perf.pb = s_frame_perf.workers = s_frame_perf.longest_worker = 0;
        s_frame_perf.kicks = 0;
    }
    if (!pace_first) {
        doa3_frame_pause_point();   /* 1.0.2: Debug > Frame advance */
        LONGLONG pace_begin = entry ? doa3_perf_now() : 0;
        d3d4134_pace();
        if (entry) s_frame_perf.pace = doa3_perf_now() - pace_begin;
        else memset(&s_frame_perf, 0, sizeof s_frame_perf);
    } else {
        if (entry) s_frame_perf.pace = pace_first_ticks;
        else memset(&s_frame_perf, 0, sizeof s_frame_perf);
    }
    /* the pace that lies between this present and the next frame's entry
     * (none when it ran before the present) */
    s_gap_pace = pace_first ? 0 : s_frame_perf.pace;
    eax = sv_eax; ecx = sv_ecx; edx = sv_edx; ebx = sv_ebx;    /* the worker laps */
    esi = sv_esi; edi = sv_edi; esp = sv_esp; g_seh_ebp = sv_seh;
frame_callback:
    eax = sv_eax; ecx = sv_ecx; edx = sv_edx; ebx = sv_ebx;
    esi = sv_esi; edi = sv_edi; esp = sv_esp; g_seh_ebp = sv_seh;
    ecx = dev + 0x2268;
    PUSH32(esp, 0);
    if (DOA3_IS_PAL()) { extern void eu_sub_001E53E0(void); eu_sub_001E53E0(); }
    else sub_001E4AA0();
    eax = sv_eax; ecx = sv_ecx; edx = sv_edx; ebx = sv_ebx;
    esi = sv_esi; edi = sv_edi; esp = sv_esp; g_seh_ebp = sv_seh;
}

void sub_001E27C0_gen(void);
void sub_001E27C0(void)
{
    static int s_log;
    const int s_on = 1;   /* rollback.483: always translate (DOA3_PB=0 is gone) */
    uint32_t dev = ecx, flags = MEM32(dev + 8), cursor, start, end, sem;
    unsigned async_flip_frame = 0;
    {   extern volatile uint32_t g_doa3_pb_dev; g_doa3_pb_dev = dev; }   /* rollback diff map labels */
    if (flags & 0x2000) {            /* no live GPU channel: the original only does bookkeeping */
        static unsigned s_nogpu;
        if (s_pb4134_parsed && s_nogpu < 8) {
            s_nogpu++;
            fprintf(stderr, "[PBNOGPU] frame %u: kick-off with no live GPU channel (flags %08X), not translated\n",
                    g_doa3_frames_presented, flags);
        }
        if (DOA3_IS_PAL()) { extern void eu_sub_001E3100_gen(void); eu_sub_001E3100_gen(); }
        else sub_001E27C0_gen();
        return;
    }
    cursor = (flags & 4) ? MEM32(dev + 0x35C) : MEM32(dev);
    start = MEM32(dev + 0x24); end = MEM32(dev + 0x28);
    g_pb4134_ring_lo = start; g_pb4134_ring_hi = end + 4;
    {   /* 1.0.4.28: [dev+0x2C], the last kicked cursor, is written only by
         * KickOff (this override, or the original above while there is no
         * live GPU channel). If it is not where this walk stopped, kick-offs
         * went by without being translated, and walking on from the old
         * place reads a ring that has since been rewritten: data read as
         * methods. That is the garbage behind osricen's black screen and
         * Gultigargar's inside-out fighters, both right after a movie. Go on
         * from the driver's own last kick instead. */
        static unsigned s_resync;
        uint32_t last = MEM32(dev + 0x2C);
        if (s_pb4134_parsed && last != s_pb4134_parsed && last >= start && last <= end) {
            if (s_resync < 16) {
                s_resync++;
                fprintf(stderr, "[PBRESYNC] frame %u: walk at %08X, driver's last kick %08X (cursor %08X, ring %08X-%08X)\n",
                        g_doa3_frames_presented, s_pb4134_parsed, last, cursor, start, end);
            }
            s_pb4134_parsed = last;
        }
    }
    {   /* Asynchronous GPU: switching either way drains the queue first. */
        int want = pb_async_wanted();
        if (want != s_async_active) {
            if (s_async_on > 0) pb_wait(pb_is_drained, 0);
            s_async_active = want;
            static unsigned s_async_log_n;
            if (want) {
                s_frames_done = s_frames_presented = (LONG)s_frames_submitted;
                s_buf_frame[0] = s_buf_frame[1] = -1;
                if (s_async_log_n < 8) {
                    ++s_async_log_n;
                    fprintf(stderr, "[ASYNC] render thread takes over at frame %u (walked to %08X, cursor %08X)\n",
                            g_doa3_frames_presented, s_pb4134_parsed, cursor);
                }
            } else if (s_async_log_n < 8) {
                ++s_async_log_n;
                fprintf(stderr, "[ASYNC] back to translating at kick-off (frame %u, walked to %08X, cursor %08X)\n",
                        g_doa3_frames_presented, s_pb4134_parsed, cursor);
            }
        }
    }
    if (s_async_active && rollback_tasks_on()) {
        /* rollback.139 netplay: the checkpointed walker with translation
         * off does the guest-visible part (the walk, flip, DMA_GET, the
         * kick cursor, the fence semaphore) exactly as synchronously; the
         * render thread gets the same spans to translate. */
        uint32_t from = s_pb4134_parsed, save_tr = s_submission.translate, save_trc = s_submission.tracing;
        PbItem it[2];
        int n = 0, r;
        memset(it, 0, sizeof it);
        s_submission.parsed = s_pb4134_parsed;
        s_submission.translate = 0; s_submission.tracing = 0;
        r = nv2a_submission_kick(&s_submission, &s_submission_ops, dev);
        s_submission.translate = save_tr; s_submission.tracing = save_trc;
        (void)r;
        s_pb4134_parsed = s_submission.parsed;
        if (cursor >= start && cursor <= end) {
            if (from > cursor && from <= end) {
                it[n].from = from; it[n].to = end + 4; n++;
                from = start;
            }
            if (from < start || from > cursor) from = start;
            if (cursor > from) { it[n].from = from; it[n].to = cursor; n++; }
        }
        for (int k = 0; k < n; k++) {
            it[k].ring_lo = start; it[k].ring_hi = end + 4; it[k].translate = s_on;
            /* rollback.144: the span as it is now; the game may reuse this
             * part of the ring as soon as this kick-off returns */
            if (it[k].to > it[k].from && it[k].to - it[k].from <= (8u << 20)) {
                it[k].shadow = (unsigned char *)malloc(it[k].to - it[k].from);
                if (it[k].shadow) memcpy(it[k].shadow, (const void *)XBOX_PTR(it[k].from), it[k].to - it[k].from);
            }
        }
        if (s_submission.flip) {
            s_submission.flip = 0;
            if (!n) { it[0].from = it[0].to = cursor; it[0].ring_lo = start; it[0].ring_hi = end + 4; n = 1; }
            it[n - 1].translate = 1;   /* the frame end is handled with a translation */
            it[n - 1].flip = 1;
            it[n - 1].frame = ++s_frames_submitted;
            it[n - 1].present_no = g_doa3_frames_presented + 1;
            async_flip_frame = it[n - 1].frame;
        }
        for (int k = 0; k < n; k++) pbq_push(&it[k]);
        esp += 4;                                    /* fastcall, ret 0 */
        if (async_flip_frame) d3d4134_frame_done(dev, async_flip_frame);
        return;
    }
    if (s_async_active) {
        /* Queue the spans, find the frame end with a header-only walk, and
         * leave DMA_GET and the fence semaphore to the render thread.
         * Snapshot each translated span into it.shadow (as rollback.144 does
         * for netplay async): MakeSpace (sub_001E2A89) ORs 0x80000000 onto
         * DMA_GET before comparing against low physical ring addresses, so it
         * never stalls on DMA_GET. Heavy stages like Dragon Hill emit >1 MB
         * per frame and wrap the 1 MB push-buffer ring while the render thread
         * is still reading earlier spans, overwriting them in place. */
        PbItem it;
        int flip = 0;
        memset(&it, 0, sizeof it);
        it.ring_lo = start; it.ring_hi = end + 4; it.translate = s_on;
        if (cursor >= start && cursor <= end) {
            if (s_pb4134_parsed > cursor && s_pb4134_parsed <= end) {
                uint32_t sz = (end + 4) - s_pb4134_parsed;
                pb4134_translate_span(s_pb4134_parsed, end + 4, 0, start, end + 4, &flip);
                it.from = s_pb4134_parsed; it.to = end + 4;
                if (it.translate && sz <= (8u << 20)) {
                    it.shadow = (unsigned char *)malloc(sz);
                    if (it.shadow) memcpy(it.shadow, (const void *)XBOX_PTR(it.from), sz);
                }
                pbq_push(&it);
                it.shadow = NULL;
                s_pb4134_parsed = start;
            }
            if (s_pb4134_parsed < start || s_pb4134_parsed > cursor)
                s_pb4134_parsed = start;
            it.from = s_pb4134_parsed; it.to = cursor;
            if (cursor > s_pb4134_parsed) {
                uint32_t sz = cursor - s_pb4134_parsed;
                pb4134_translate_span(s_pb4134_parsed, cursor, 0, start, end + 4, &flip);
                if (it.translate && sz <= (8u << 20)) {
                    it.shadow = (unsigned char *)malloc(sz);
                    if (it.shadow) memcpy(it.shadow, (const void *)XBOX_PTR(it.from), sz);
                }
            } else {
                it.translate = 0;                    /* nothing new: the marks only */
            }
            s_pb4134_parsed = cursor;
        } else it.translate = 0;
        it.marks = 1;
        it.chan = MEM32(dev + 0x2264);
        it.sem = MEM32(dev + 0x34);
        it.semval = MEM32(dev + 0x30) - 2;           /* every fence inserted so far */
        it.cursor = cursor;
        if (flip) {
            it.flip = 1; it.frame = ++s_frames_submitted; async_flip_frame = it.frame;
            it.present_no = g_doa3_frames_presented + 1;
        }
        pbq_push(&it);
        goto kick_diag;
    }
    if (rollback_tasks_on()) {
        /* rollback tasks on (always synchronous, see pb_async_wanted): the
         * checkpointed walker, with its method digest while tracing */
        int r;
        extern int doa3_rollback_capture_is_armed(void);
        s_submission.parsed = s_pb4134_parsed;
        s_submission.translate = (uint32_t)s_on;
        s_submission.tracing = (uint32_t)doa3_rollback_capture_is_armed();
        r = nv2a_submission_kick(&s_submission, &s_submission_ops, dev);
        (void)r;
        s_pb4134_parsed = s_submission.parsed;
        if (s_submission.flip) { s_submission.flip = 0; s_pb4134_flip = 1; }
        goto kick_diag;
    }
    if (cursor >= start && cursor <= end) {
        if (s_pb4134_parsed > cursor && s_pb4134_parsed <= end) {
            /* the ring wrapped: finish the old lap up to its jump back to
             * the start (the span stops there), then go on from the start */
            pb4134_translate(s_pb4134_parsed, end + 4, s_on);
            s_pb4134_parsed = start;
        }
        if (s_pb4134_parsed < start || s_pb4134_parsed > cursor)
            s_pb4134_parsed = start;                 /* first kick */
        if (cursor > s_pb4134_parsed) pb4134_translate(s_pb4134_parsed, cursor, s_on);
        s_pb4134_parsed = cursor;
    }
kick_diag:
    if (doa3_native_frame_active()) goto kick_commit;
    if (s_log < 8) {
        s_log++;
        fprintf(stderr, "[PB] kickoff #%d dev=%08X cursor=%08X ring=%08X-%08X fence=%08X\n",
                s_log, dev, cursor, start, end, MEM32(dev + 0x30));
    }
    {   static DWORD s_dnext;
        extern unsigned g_doa3_drop[4];
        if (GetTickCount() >= s_dnext && g_doa3_frames_presented > 1500) {
            s_dnext = GetTickCount() + 5000;
            fprintf(stderr, "[DRAW] frame %u, last 5 s of array draws: drawn %u, dropped (non-finite vertex) %u (%u verts), clipped away %u\n",
                    g_doa3_frames_presented, g_doa3_drop[2], g_doa3_drop[0], g_doa3_drop[3], g_doa3_drop[1]);
            {   /* per-draw cost of the GPU fixed-function path (timing on only) */
                extern LONGLONG g_doa3_dt[6];
                extern unsigned g_doa3_dt_n, g_doa3_dt_all;
                static unsigned s_frames_at;
                if (g_doa3_dt_n) {
                    LARGE_INTEGER f; double us, tot = 0; int k;
                    unsigned frames = g_doa3_frames_presented - s_frames_at;
                    QueryPerformanceFrequency(&f);
                    us = 1e6 / (double)f.QuadPart / (double)g_doa3_dt_n;
                    for (k = 0; k < 6; k++) tot += (double)g_doa3_dt[k];
                    fprintf(stderr, "[DRAWTIME] last 5 s: %u GPU draws (%.0f per frame), us per draw: fetch %.2f state %.2f "
                            "constants %.2f combiners %.2f d3d-draw %.2f cleanup %.2f total %.2f (%.2f ms per frame)\n",
                            g_doa3_dt_all, frames ? (double)g_doa3_dt_all / frames : 0.0,
                            g_doa3_dt[0] * us, g_doa3_dt[1] * us, g_doa3_dt[2] * us, g_doa3_dt[3] * us,
                            g_doa3_dt[4] * us, g_doa3_dt[5] * us, tot * us,
                            frames ? tot * us * g_doa3_dt_all / frames / 1000.0 : 0.0);
                    for (k = 0; k < 6; k++) g_doa3_dt[k] = 0;
                    g_doa3_dt_n = 0; g_doa3_dt_all = 0;
                }
                {   /* where the rest of the draw time goes */
                    extern LONGLONG g_doa3_kt[6], g_doa3_vpt[3];
                    extern unsigned g_doa3_vpt_verts;
                    unsigned frames = g_doa3_frames_presented - s_frames_at;
                    LARGE_INTEGER f; double ms; int k;
                    QueryPerformanceFrequency(&f);
                    if (frames) {
                        ms = 1e3 / (double)f.QuadPart / (double)frames;
                        fprintf(stderr, "[DRAWCPU] last 5 s, ms per frame: GPU-path array draws %.2f (%.0f), CPU-built array draws %.2f (%.0f; "
                                "program prepass %.2f for %.0f vertices, vertex build %.2f), inline draws %.2f (%.0f)\n",
                                g_doa3_kt[0] * ms, (double)g_doa3_kt[3] / frames,
                                g_doa3_kt[1] * ms, (double)g_doa3_kt[4] / frames,
                                g_doa3_vpt[0] * ms, (double)g_doa3_vpt_verts / frames, g_doa3_vpt[1] * ms,
                                g_doa3_kt[2] * ms, (double)g_doa3_kt[5] / frames);
                    }
                    for (k = 0; k < 6; k++) g_doa3_kt[k] = 0;
                    for (k = 0; k < 3; k++) g_doa3_vpt[k] = 0;
                    g_doa3_vpt_verts = 0;
                }
                s_frames_at = g_doa3_frames_presented;
            }
            {   extern void pgraph_texdiag_report(void);
                pgraph_texdiag_report();   /* [TEXCACHE] */
            }
            if (s_async_on > 0) {
                static unsigned s_rt_frames_at;
                unsigned frames = g_doa3_frames_presented - s_rt_frames_at;
                LARGE_INTEGER f;
                QueryPerformanceFrequency(&f);
                if (frames)
                    fprintf(stderr, "[ASYNC] last 5 s: render thread busy %.2f ms per frame, %s\n",
                            (double)g_doa3_rthread_busy * 1e3 / (double)f.QuadPart / frames,
                            s_async_active ? "active" : "inactive (boot, a movie or netplay)");
                g_doa3_rthread_busy = 0;
                s_rt_frames_at = g_doa3_frames_presented;
            }
            g_doa3_drop[0] = g_doa3_drop[1] = g_doa3_drop[2] = g_doa3_drop[3] = 0;
        }
    }
    {   static DWORD s_next;
        if (GetTickCount() >= s_next) {
            s_next = GetTickCount() + 10000;
            fprintf(stderr, "[PB] control words so far: jump %u call %u return %u unknown %u\n",
                    s_pb_ctl[0], s_pb_ctl[1], s_pb_ctl[2], s_pb_ctl[3]);
            {   extern void xbox_HeapStats(uint32_t *, uint32_t *, uint32_t *, uint32_t *,
                                           uint32_t *, uint32_t *, uint32_t *, uint32_t *);
                uint32_t bu, lim, ln, lb, fn, fb, big, oom;
                xbox_HeapStats(&bu, &lim, &ln, &lb, &fn, &fb, &big, &oom);
                fprintf(stderr, "[HEAP] bump %u KB of %u KB, live %u blocks %u KB, free %u blocks %u KB, largest %u KB, failures %u\n",
                        bu >> 10, lim >> 10, ln, lb >> 10, fn, fb >> 10, big >> 10, oom);
            }
        }
    }
kick_commit:
    if (s_async_active) {                            /* the render thread marks it consumed */
        MEM32(dev + 0x2C) = cursor;
        esp += 4;                                    /* fastcall, ret 0 */
        if (async_flip_frame) d3d4134_frame_done(dev, async_flip_frame);
        return;
    }
    {   uint32_t chan = MEM32(dev + 0x2264);
        if (chan) {
            MEM32(chan + 0x40) = cursor & 0x3FFFFFFu;   /* DMA_PUT */
            MEM32(chan + 0x44) = cursor & 0x3FFFFFFu;   /* DMA_GET: consumed */
        }
    }
    MEM32(dev + 0x2C) = cursor;
    sem = MEM32(dev + 0x34);
    if (sem) MEM32(sem) = MEM32(dev + 0x30) - 2;     /* every fence inserted so far is done */
    esp += 4;                                        /* fastcall, ret 0 */
    if (s_pb4134_flip) {
        s_pb4134_flip = 0;
        s_frames_submitted++;                        /* keeps the async frame count in step */
        d3d4134_frame_done(dev, 0);
    }
}
/* ── XAPI fibers (3.1) ──────────────────────────────────────────────
 * Same as 3.0 (reference/recomp_manual_30.c, 0x164F50/0x164FDC/0x164FEF):
 * the lifted SwitchToFiber swaps the guest esp, but its `ret` is a C return,
 * so control never reaches the other fiber -- the eleventh run logged
 * SwitchToFiber "returning" with esp on another fiber's stack. Back
 * CreateFiber / DeleteFiber / SwitchToFiber with the host coroutines in
 * xbox_fiber.c; handles are 0xF1BE0000|index, and any other handle (the
 * ConvertThreadToFiber main fiber) means "switch back to the dispatcher". */
#define XFIBER_TAG_4134 0xF1BE0000u
extern int  xbox_fiber_create_dormant(uint32_t routine_va, uint32_t param, uint32_t stack_size);
extern void xbox_fiber_destroy(int idx);
extern void xbox_fiber_switch_direct(int idx);
extern void xbox_fiber_yield_back(void);

void sub_0018C934(void)          /* CreateFiber(stack, routine, param), stdcall ret 12 */
{
    int idx = xbox_fiber_create_dormant(MEM32(esp + 8), MEM32(esp + 12), MEM32(esp + 4));
    eax = (idx > 0) ? (XFIBER_TAG_4134 | (uint32_t)idx) : 0;
    esp += 16;
}

void sub_0018C9C0(void)          /* DeleteFiber(handle), stdcall ret 4 */
{
    uint32_t h = MEM32(esp + 4);
    if ((h & 0xFFFF0000u) == XFIBER_TAG_4134) xbox_fiber_destroy((int)(h & 0xFFFF));
    esp += 8;
}

void sub_0018C9D3(void)          /* SwitchToFiber(handle), stdcall ret 4 */
{
    uint32_t h = MEM32(esp + 4);
    esp += 8;                    /* finish the call before transferring */
    if ((h & 0xFFFF0000u) == XFIBER_TAG_4134) xbox_fiber_switch_direct((int)(h & 0xFFFF));
    else xbox_fiber_yield_back();
}
#include "game/announcer_policy.h"
/* Game-volume guest calls for game_audio.c, made from the per-frame hook or
 * from inside the hooks below, always on the game thread. The caller-saved
 * registers are preserved so either context resumes untouched. */
void doa3_guest_set_music_volume(int percent)
{
    uint32_t sv_eax = eax, sv_ecx = ecx, sv_edx = edx;
    eax = (uint32_t)percent;            /* 0xA61C0 (JP) / 0xA62E0 (EU): register arg */
    PUSH32(esp, 0);
    if (DOA3_IS_PAL()) { extern void eu_sub_000A62E0(void); eu_sub_000A62E0(); }
    else sub_000A61C0();
    eax = sv_eax; ecx = sv_ecx; edx = sv_edx;
}

void doa3_guest_apply_sfx_voice(void)
{
    uint32_t sv_eax = eax, sv_ecx = ecx, sv_edx = edx;
    PUSH32(esp, 0);                     /* 0x8A3F0 (JP) / 0x8A530 (EU) */
    if (DOA3_IS_PAL()) { extern void eu_sub_0008A530(void); eu_sub_0008A530(); }
    else sub_0008A3F0();
    eax = sv_eax; ecx = sv_ecx; edx = sv_edx;
}

/* ADXT_StartAfs(adxt, partition, fid), cdecl, no return value. */
void sub_00191DD0_gen(void);
void sub_00191DD0(void)
{
    uint32_t adxt = MEM32(esp + 4), part = MEM32(esp + 8), fid = MEM32(esp + 12), p2 = part, f2 = fid;
    /* 2026-12-20: an imported stage's DOA2U music / announcer (d2s_audio.c)
     * goes to DOA2U's bgm.afs / voice.afs, mounted as partitions 4 / 5 */
    int d2s_audio_redirect(uint32_t *part, uint32_t *fid);
    int moved = d2s_audio_redirect(&p2, &f2);
    if (moved) { MEM32(esp + 8) = p2; MEM32(esp + 12) = f2; }
    sub_00191DD0_gen();
    if (moved) { MEM32(esp - 4 + 8) = part; MEM32(esp - 4 + 12) = fid; }
    game_audio_on_adxt_start(adxt, part, fid);
}

/* The CRI setup (0x1C79F0, cdecl): DOA3's three AFS partitions, then
 * (2026-12-20) DOA2U's bgm.afs / voice.afs from HDD\D_2U as partitions 4 /
 * 5 when they were imported and this is not a netplay session (d2s_audio.c) */
void sub_001C79F0_gen(void);
void sub_001C79F0(void)
{
    void d2s_audio_mount(void);
    CALL_GEN(001C79F0, 001C8330);
    d2s_audio_mount();
}

/* Movie start (eax = index into the movie table at 0x2D4DD8). */
void sub_000A47E0_gen(void);
void sub_000A47E0(void)
{
    game_audio_on_movie_start(eax);     /* preserves eax */
    {   extern void doa3_movie_hybrid_start(uint32_t index);
        uint32_t sv_eax = eax;
        doa3_movie_hybrid_start(eax);
        eax = sv_eax; }
    sub_000A47E0_gen();
}

/* SaveGame (no arguments). */
void sub_00020C80_gen(void);
void sub_00020C80(void)
{
    game_audio_before_save();
    sub_00020C80_gen();
    game_audio_after_save();
}


/* Filter Survival transitions at the common streamed-voice request entry.
 * Both direct calls and the game's sound wrappers reach this function. */
void sub_001C7920_gen(void);
void sub_001C7920(void)
{
    static Doa3AnnouncerState state;
    int d2s_audio_voice_dropped(uint32_t id);
    bool suppressed = doa3_announcer_suppress(&state, (uint16_t)eax,
        MEM8(0x5A2858), MEM8(0x596A74), MEM8(0x59CF58), MEM8(0x59CFC0),
        MEM16(0x59CF78), MEM16(0x59CFE0), g_doa3_frames_presented);
    /* 2026-12-20: with an imported stage's DOA2U announcer, DOA3's "fight"
     * (0x8002) is already in DOA2U's getready clip (d2s_audio.c) */
    if (!suppressed && d2s_audio_voice_dropped(eax)) suppressed = true;
    if (suppressed)
        esp += 4; /* Guest cdecl return: consume only the return address. */
    else
        sub_001C7920_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* doa3.1-rollback.27/28: CRI status polls used as busy-waits.
 * The CRI setup (sub_001C79F0) waits for each AFS partition's table with a
 * bare `while (sub_00190B00(pt) != 3);`, and the audio init (sub_000A5D30)
 * waits for a file with `while (sub_001907A0(adxf) != 3);` (ADXF_GetStat):
 * no kernel call, no present. The file server makes progress between those
 * polls when the host's 4 ms slice timer hands it a turn; on the controlled
 * clock the slices and the workers' vblank come only from xbox_det_frame
 * (one per presented frame), so the loops never ended (DOA3_DET_BOOT
 * stalled at heartbeat 1).
 *
 * On hardware the vblank interrupt keeps coming while the game spins.
 * Model that: a second unfinished poll of the SAME object from the game
 * thread within one presented frame is a busy-wait, and each such lap is one
 * vblank of the controlled clock (time, slices, the workers' vblank). That
 * is fixed per lap, so both machines take the same laps; a game task that
 * checks a load once a frame (or checks several different files once each)
 * never makes a second poll of one object and is unchanged. */
void doa3_det_busy_wait_lap(const char *what, uint32_t obj, unsigned *frame, uint32_t *last, unsigned *polls)
{
    extern void xbox_det_frame(void);
    extern int xbox_fiber_is_primary(void);
    if (!g_xbox_det_active || !xbox_fiber_is_primary()) return;
    if (*frame != g_doa3_frames_presented || *last != obj) {
        *frame = g_doa3_frames_presented; *last = obj; *polls = 0;
    }
    if (++*polls >= 2) {
        static unsigned s_logged;
        if (s_logged++ < 8)
            fprintf(stderr, "[DET] %s %08X wait: controlled-clock vblank from a busy-wait lap (frame %u)\n",
                    what, obj, g_doa3_frames_presented);
        xbox_det_frame();
    }
}
void sub_00190B00_gen(void);
void sub_00190B00(void)
{
    static unsigned s_frame = ~0u, s_polls; static uint32_t s_last;
    uint32_t obj = MEM32(esp + 4);
    sub_00190B00_gen();
    if (eax != 3u) doa3_det_busy_wait_lap("partition", obj, &s_frame, &s_last, &s_polls);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
void sub_001907A0_gen(void);
void sub_001907A0(void)
{
    static unsigned s_frame = ~0u, s_polls; static uint32_t s_last;
    uint32_t obj = MEM32(esp + 4);
    sub_001907A0_gen();
    if (eax != 3u) doa3_det_busy_wait_lap("file", obj, &s_frame, &s_last, &s_polls);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* DirectSound effects-image download (0xA5C60; 0x9F640 on 3.0). The audio
 * init sub_000A5DC0 runs DirectSoundCreate, then this (dsstdfx.bin into the
 * DSP), then the CRI middleware setup (sub_001C79F0: ADX threads, the AFS
 * partitions). The real download fails here, and on failure the init skips
 * the CRI setup entirely -- no partitions, so the first task's AFS open loop
 * (sub_00085C40) retried forever ("'ptid' is range outside"). The effects
 * image is not needed; report success, as 3.0 does. Register argument (eax =
 * file name), ret 0. */
void sub_000A5C60(void) { eax = 0; esp += 4; }

/* CRT memcpy/memmove (0x1B73D0 and 0x1B7CB0, the same two copies 3.0 has at
 * 0x18DF40/0x18EE90): the trailing-byte dispatch is an intra-function jump
 * table the lifter cannot follow, so copies lost their tail bytes. Native
 * memmove. cdecl(dst, src, n) -> eax = dst. */
static void crt4134_memmove(void)
{
    uint32_t dst = MEM32(esp + 4), src = MEM32(esp + 8), n = MEM32(esp + 12);
    if (n) memmove((void *)((uintptr_t)dst + g_xbox_mem_offset),
                   (void *)((uintptr_t)src + g_xbox_mem_offset), n);
    eax = dst;
    esp += 4;
}
void sub_001B73D0(void) { crt4134_memmove(); }
void sub_001B7CB0(void) { crt4134_memmove(); }

/* CRI idle/watchdog thread (0x1926B0; 3.0: 0x16A530). The original spins
 * incrementing the liveness counter [0x40C700] until the shutdown flag
 * [0x40C718] is set; on hardware it runs at idle priority and is preempted.
 * With cooperative fibers the spin starved everything else (the thirteenth
 * run: CRI started its four threads and this one never let go). Yield every
 * lap, as 3.0 does. */
extern void xbox_fiber_yield(void);
extern int xbox_fiber_run_restorable_watchdog(void);
extern int xbox_fiber_run_restorable_stream_worker(uint32_t routine);
void sub_001926F0_gen(void);
void sub_00192760_gen(void);
void sub_001927D0_gen(void);
void sub_001926F0(void) { if (!xbox_fiber_run_restorable_stream_worker(0x1926F0)) sub_001926F0_gen(); }
void sub_00192760(void) { if (!xbox_fiber_run_restorable_stream_worker(0x192760)) sub_00192760_gen(); }
void sub_001927D0(void) { if (!xbox_fiber_run_restorable_stream_worker(0x1927D0)) sub_001927D0_gen(); }
void sub_001926B0(void)
{
    if (xbox_fiber_run_restorable_watchdog()) return;
    while (MEM32(0x0040C718u) == 0) {
        MEM32(0x0040C700u) = MEM32(0x0040C700u) + 1;
        xbox_fiber_yield();
    }
    MEM32(0x0040C71Cu) = 1;
    esp += 4;
}

/* CRI file server tick (0x191D60; 3.0: 0x170710): registered as ADXM user
 * server group 2 when [0x25478C] == 1, then run by the vsync thread after
 * each vertical blank. Counted for the watchdog. */
extern int xbox_fiber_current(void);
static unsigned s_crifs_ticks;
void sub_00191D60_gen(void);
void sub_00191D60(void)
{
    if (s_crifs_ticks++ == 0) { fprintf(stderr, "[CRI] file server first tick (fiber %d)\n", xbox_fiber_current()); fflush(stderr); }
    sub_00191D60_gen();
}

/* ADX stereo decoder (0x19DC30, reached through a pointer). It wrote PCM
 * through guest 0x0825xxxx, past the end of guest RAM, which wraps onto the
 * game's .data. Log its arguments: the first 8 calls, then every call with an
 * argument past guest RAM. */
void sub_0019DC30_gen(void);
void sub_0019DC30(void)
{
    sub_0019DC30_gen();
}

/* rollback.74: movie pictures decoded by the host (movie_present.c).
 * CRI MPV decodes each slice in one of three macroblock loops, picked per
 * picture type by the picture header (table 0x21ACC8: I 0x20FA60, P
 * 0x210320, B 0x20FE60) and entered by the slice header 0x1AA1E0 as a tail
 * call with its arguments (decoder, &pointer, &remaining, &consumed). They
 * are the whole cost of a picture: variable-length decoding, inverse DCT and
 * motion compensation. With g_doa3_movie_hybrid a loop decodes nothing: it
 * takes the bit reader's byte position after the slice header and leaves
 * through the loop's own exit, whose 0x1AA0A0 call moves the pointers to
 * the next start code -- where decoding the slice would have ended, since
 * slice data never contains one. The macroblock address 0x29C is only used
 * inside the macroblock code, and the slice header sets it afresh. Sofdec's
 * timing, buffering and display are untouched; the guest just shows a
 * picture it did not draw, and the presenter shows the host's instead.
 * The same on every PC, so it keeps the controlled clock deterministic. */
extern int g_doa3_movie_hybrid;
static void sfd_skip_slice(void)
{
    uint32_t sv_ecx = ecx, sv_ebx = ebx, sv_esi = esi, sv_edi = edi;   /* ebp is per function here */
    uint32_t dec = MEM32(esp + 4), pptr = MEM32(esp + 8), prem = MEM32(esp + 12), pcons = MEM32(esp + 16);
    uint32_t at = MEM32(dec + 0xC) + (uint32_t)((int32_t)(MEM32(dec + 8) + 7) >> 3) - 8u;
    uint32_t used = at - MEM32(pptr);
    MEM32(pcons) += used;
    MEM32(prem) -= used;
    MEM32(pptr) = at;
    PUSH32(esp, pcons);
    PUSH32(esp, prem);
    PUSH32(esp, pptr);
    PUSH32(esp, 0); sub_001AA0A0();
    esp += 0xC;
    ecx = sv_ecx; ebx = sv_ebx; esi = sv_esi; edi = sv_edi;
    esp += 4;   /* ret */
}
void sub_0020FA60_gen(void);
void sub_0020FA60(void) { if (g_doa3_movie_hybrid) sfd_skip_slice(); else sub_0020FA60_gen(); }
void sub_00210320_gen(void);
void sub_00210320(void) { if (g_doa3_movie_hybrid) sfd_skip_slice(); else sub_00210320_gen(); }
void sub_0020FE60_gen(void);
void sub_0020FE60(void) { if (g_doa3_movie_hybrid) sfd_skip_slice(); else sub_0020FE60_gen(); }

/* Sofdec frame copy + colour conversion (0x19EA30; 3.0's 0x1762B0, same
 * code). Args: decoded picture, destination surface, width, height, ...
 * On Xbox the converted frame goes straight to the display and the game does
 * not Present while a movie plays, so show it from here
 * (doa3_present_movie_guest, movie_present.c). */
void sub_0019EA30_gen(void);
void sub_0019EA30(void)
{
    extern void doa3_present_movie_guest(const void *src, int w, int h, int pitch);
    static int s_n;
    uint32_t a[6]; int k;
    for (k = 0; k < 6; k++) a[k] = MEM32(esp + 4 + 4u * k);
    sub_0019EA30_gen();
    if (++s_n <= 6 || (s_n % 60) == 0) {
        fprintf(stderr, "[MOVIE] frame copy #%d (", s_n);
        fprintf(stderr, "%08X, %08X, %u, %u, %08X, %08X)\n",
                a[0], a[1], a[2], a[3], a[4], a[5]);
        fflush(stderr);
    }
    {
        uint32_t dst = a[1] & 0x07FFFFFFu;
        if (dst >= 0x1000u && dst + 2880u * 480u < 0x08000000u) {
            if (doa3_auto_capture_enabled() && (s_n == 30 || s_n == 200)) {
                /* What the guest decoded and converted: the 720x480 32bpp
                 * destination as movie_NNN.bmp, plus how much of it is lit. */
                char path[64]; FILE *f; unsigned nz = 0, k, y, x;
                for (k = 0; k < 2880u * 480u; k += 64) nz += MEM8(dst + k) != 0;
                fprintf(stderr, "[MOVIE] frame copy #%d: %u of %u sampled bytes non-zero\n",
                        s_n, nz, 2880u * 480u / 64u);
                sprintf(path, "movie_%03d.bmp", s_n);
                f = doa3_diag_fopen(path, "wb");
                if (f) {
                    uint8_t hdr[54] = { 'B', 'M' };
                    uint32_t size = 54u + 720u * 480u * 3u, v;
                    memcpy(hdr + 2, &size, 4); v = 54; memcpy(hdr + 10, &v, 4);
                    v = 40; memcpy(hdr + 14, &v, 4); v = 720; memcpy(hdr + 18, &v, 4);
                    v = 480; memcpy(hdr + 22, &v, 4); hdr[26] = 1; hdr[28] = 24;
                    fwrite(hdr, 1, 54, f);
                    for (y = 480; y-- > 0;)
                        for (x = 0; x < 720; x++) {
                            uint32_t p = dst + y * 2880u + x * 4u;
                            uint8_t bgr[3] = { MEM8(p), MEM8(p + 1), MEM8(p + 2) };
                            fwrite(bgr, 1, 3, f);
                        }
                    fclose(f);
                }
            }
            if (g_doa3_movie_hybrid) {
                /* rollback.78: the table set the frame copy used (its own
                 * choice at 0x19EA3E: the second set while the picture's
                 * time, in ms, lies in one of a[5]'s ranges) */
                extern void doa3_present_movie_hybrid(uint32_t table);
                uint32_t table = 0;
                if (MEM32(0x40DAA0u)) {
                    uint32_t r = a[5], pic = MEM32(r), n = MEM32(r + 4), j;
                    int32_t ms = (int32_t)MEM32(pic + 0x1C) / 1000;
                    table = 0xCA09C0u;
                    for (j = 0; j < n && j < 256; j++)
                        if (ms >= (int32_t)MEM32(r + 8 + 4 * j) && ms <= (int32_t)MEM32(r + 0x408 + 4 * j))
                            table = 0xC9F1C0u;
                }
                doa3_present_movie_hybrid(table);
            } else
                doa3_present_movie_guest((const void *)XBOX_PTR(dst), 720, 480, 2880);
        }
    }
}

/* Watchdog peek: the state the 3.1 boot is waiting on. */
void doa3_wdog_peek(void)
{
    uint32_t pt = MEM32(0x00C7E1A0u);
    fprintf(stderr, "[PEEK] adxm_thread_mode[0x25478C]=%u grp2fn[0x40CDF0]=%08X fs_busy[0x40C5C4]=%u "
            "fs_ticks=%u pt_state=%08X(stat %d) grp5fn[0x40CE30]=%08X\n",
            MEM32(0x0025478Cu), MEM32(0x0040CDF0u), MEM32(0x0040C5C4u), s_crifs_ticks,
            pt, pt ? (int)(int8_t)MEM8(pt + 1) : -99, MEM32(0x0040CE30u));
}

/* CRI middleware message sink (0x19A330, cdecl: formats into 0xC75500 and
 * hands it to the registered callback). The ADX/Sofdec error reporters
 * (0x1934D0 / 0x193510) end here, so log what the middleware says. */
void sub_0019A330_gen(void);
void sub_0019A330(void)
{
    static int s_n;
    uint32_t fmt = MEM32(esp + 4);
    s_n++;
    if (s_n <= 40 || (s_n & (s_n - 1)) == 0) {
        char buf[200]; int i;
        for (i = 0; i < 199; i++) {
            uint8_t c = fmt ? MEM8(fmt + i) : 0;
            if (!c) break;
            buf[i] = (c >= 0x20 && c < 0x7F) ? (char)c : '?';
        }
        buf[i] = 0;
        fprintf(stderr, "[CRI] message #%d: %s\n", s_n, buf);
        fflush(stderr);
    }
    sub_0019A330_gen();
}

/* The movie's ADX decode chain at the end of the movie. ADXT [0xC86480+0x3E00]
 * -> ADXSJD [adxt+4] (0x9C-byte slots from 0xC7BC80): +1 state (3 = decode
 * end, which ADXT's error check 0x196300 needs once the input runs dry),
 * +3 supply-ended, +8 input stream joint, +0x14/+0x18 current chunk,
 * +0x2C decoded samples, +0x34; decoder [sjd+4]: +0x10, +0x18, +0xA8 status.
 * 0x1952E0 sets decode end on: supply ended and input empty; decoder idle
 * and the next two bytes are the 0x8001 ADX end block; or [sjd+0x34] >=
 * [dec+0x18]. It only runs while the decoder [sjd+4] is idle (0x19B8F0). */
static void doa3_adx_dump(const char *why)
{
    uint32_t adxt = MEM32(0xC86480u + 0x3E00), sjd, dec, sj, ck, k;
    if (adxt < 0x1000 || adxt >= 0x08000000u) return;
    sjd = MEM32(adxt + 4);
    if (sjd < 0x1000 || sjd >= 0x08000000u) return;
    dec = MEM32(sjd + 4); sj = MEM32(sjd + 8); ck = MEM32(sjd + 0x14);
    fprintf(stderr, "[ADXSJD] %s frame %u: adxt state %u sjd %08X state %u supply-end %u decoded %u lim34 %d chunk %08X+%d",
            why, g_doa3_frames_presented, MEM8(adxt + 1), sjd, MEM8(sjd + 1), MEM8(sjd + 3),
            MEM32(sjd + 0x2C), (int)MEM32(sjd + 0x34), ck, (int)MEM32(sjd + 0x18));
    if (ck >= 0x1000 && ck < 0x08000000u)
        fprintf(stderr, " [%02X %02X %02X %02X]", MEM8(ck), MEM8(ck + 1), MEM8(ck + 2), MEM8(ck + 3));
    if (dec >= 0x1000 && dec < 0x08000000u)
        fprintf(stderr, " dec %08X +10=%d +18=%d +A8=%d", dec, (int)MEM32(dec + 0x10),
                (int)MEM32(dec + 0x18), (int)(int16_t)MEM16(dec + 0xA8));
    fprintf(stderr, "\n");
    if (!strcmp(why, "error")) {
        fprintf(stderr, "[ADXSJD] sjd:");
        for (k = 0; k < 0xA0; k += 4) fprintf(stderr, "%s%08X", (k % 32) ? " " : "\n[ADXSJD]   ", MEM32(sjd + k));
        if (dec >= 0x1000 && dec < 0x08000000u) {
            fprintf(stderr, "\n[ADXSJD] dec %08X:", dec);
            for (k = 0; k < 0xC0; k += 4) fprintf(stderr, "%s%08X", (k % 32) ? " " : "\n[ADXSJD]   ", MEM32(dec + k));
        }
        if (sj >= 0x1000 && sj < 0x08000000u) {
            fprintf(stderr, "\n[ADXSJD] input sj %08X:", sj);
            for (k = 0; k < 0x60; k += 4) fprintf(stderr, "%s%08X", (k % 32) ? " " : "\n[ADXSJD]   ", MEM32(sj + k));
        }
        fprintf(stderr, "\n");
    }
    fflush(stderr);
}

/* Once the movie's input has ended ([h+0x43D4] substream +0xF94), one
 * [ADXSJD] line every 15 frames until the ADX side ends or errors. */
void doa3_adx_frame(unsigned frame)
{
    static unsigned s_lines;
    const uint32_t h = 0xC86480u;
    uint32_t ia = MEM32(h + 0x43D4u), ib = MEM32(h + 0x43D8u);
    if (ia >= 16 || ib >= 16 || s_lines >= 80) return;
    if (MEM32(h + ia * 0x388u + 0xF94u) != 1 || MEM32(h + ib * 0x388u + 0xF94u) == 1) return;
    if (frame % 15) return;
    s_lines++;
    doa3_adx_dump("tick");
}

/* CRI error sink for formatted messages (0x19A380; the Sofdec/mwPly error
 * formatter 0x1A0040 lands here). The intro movie's handle went to state -4
 * (error) right after one of these, mid-movie. */
void sub_0019A380_gen(void);
void sub_0019A380(void)
{
    static int s_n;
    uint32_t msg = MEM32(esp + 4);
    s_n++;
    if (s_n <= 60 || (s_n & (s_n - 1)) == 0) {
        char buf[256]; int i;
        for (i = 0; i < 255; i++) {
            uint8_t c = msg ? MEM8(msg + i) : 0;
            if (!c) break;
            buf[i] = (c >= 0x20 && c < 0x7F) ? (char)c : '?';
        }
        buf[i] = 0;
        fprintf(stderr, "[CRI] error #%d (fiber %d, frame %u): %s\n", s_n, xbox_fiber_current(),
                g_doa3_frames_presented, buf);
        fflush(stderr);
        if (strstr(buf, "FF000C0")) {
            /* The movie's ADX link (sfd handle 0xC86480 + 0x3E00): ADXT
             * object, its decoder [+4] and input stream-joint [+0x14]. */
            uint32_t sfd = 0xC86480u, adxt = MEM32(sfd + 0x3E00), k;
            fprintf(stderr, "[ADXT] sfd state %d, adxt %08X:", (int)MEM32(sfd + 0x40), adxt);
            if (adxt >= 0x1000 && adxt < 0x08000000u)
                for (k = 0; k < 0x80; k += 4) fprintf(stderr, "%s%08X", (k % 32) ? " " : "\n[ADXT]   ", MEM32(adxt + k));
            fprintf(stderr, "\n");
            doa3_adx_dump("error");
            fflush(stderr);
        }
    }
    sub_0019A380_gen();
}
#else
void doa3_wdog_peek(void) { }
#endif /* DOA3_XBE_ID_JAPAN */

/* ── Manual override table ──────────────────────────────────────────
 * Map original Xbox VA -> hand-written replacement; the trailing {0,0}
 * sentinel keeps the array valid and is skipped at lookup. */
static const struct {
    uint32_t      xbox_va;
    recomp_func_t func;
} g_manual_funcs[] = {
    { 0u, 0 },  /* sentinel */
};
#define NUM_MANUAL_FUNCS (sizeof(g_manual_funcs) / sizeof(g_manual_funcs[0]))

recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{
    /* rollback.487: host callbacks at guest addresses (d2s.c's trampolines:
     * water callbacks & extra-effect hooks — active on both JAPAN and EUROPE) */
    if (xbox_va - 0x10E00u < 0x100u) { void *p = d2s_guest_fn_lookup(xbox_va); if (p) return (recomp_func_t)p; }
    if (DOA3_IS_PAL()) return NULL;
    for (size_t i = 0; i < NUM_MANUAL_FUNCS; i++) {
        if (g_manual_funcs[i].func && g_manual_funcs[i].xbox_va == xbox_va)
            return g_manual_funcs[i].func;
    }
    return NULL;
}

/* Single-EXE region dispatch: route indirect calls and fiber/thread entries to
 * either JAPAN's or EUROPE's binary-search dispatch table. */
recomp_func_t recomp_lookup(uint32_t xbox_va)
{
    extern recomp_func_t jp_recomp_lookup(uint32_t xbox_va);
    extern recomp_func_t eu_recomp_lookup(uint32_t xbox_va);
    return DOA3_IS_PAL() ? eu_recomp_lookup(xbox_va) : jp_recomp_lookup(xbox_va);
}

/* ── Guest-stack balance reports (gen/recomp_probes.c) ──────────────
 * A wrapped function returned with esp somewhere other than 4 + N bytes
 * above its entry esp. Logged in the order they happen, at most 2 per
 * function and 400 in all, so the first one in the log is the earliest
 * drift. (Built only with DOA3_PROBES.) */
void esp_probe_report(uint32_t va, uint32_t esp_in, uint32_t esp_out, uint32_t expect)
{
    static int s_total;
    static struct { uint32_t va; int n; } s_seen[512];
    static int s_nseen;
    extern unsigned long long xbox_kernel_call_count(void);
    int i;
    if (s_total >= 400) return;
    for (i = 0; i < s_nseen; i++) if (s_seen[i].va == va) break;
    if (i == s_nseen) {
        if (s_nseen == 512) return;
        s_seen[s_nseen].va = va; s_seen[s_nseen].n = 0; s_nseen++;
    }
    if (s_seen[i].n >= 2) return;
    s_seen[i].n++; s_total++;
    fprintf(stderr, "[ESP] sub_%08X: esp %08X -> %08X, moved %+d, expected %+u (after kernel call #%llu)\n",
            va, esp_in, esp_out, (int)(esp_out - esp_in), expect, xbox_kernel_call_count());
    fflush(stderr);
}

/* Crash context: the guest registers and fiber (main.c's fault handlers).
 * rollback.483: the probed-function return ring went with DOA3_TRACE_FN. */
extern int xbox_fiber_current(void);
void doa3_ring_dump(const char *why)
{
    fprintf(stderr, "[RING] %s: g_esp=%08X eax=%08X ecx=%08X edx=%08X ebx=%08X esi=%08X edi=%08X fiber %d\n",
            why, g_esp, g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi, xbox_fiber_current());
    fflush(stderr);
}

/* rollback.425: costume-specific intros and win poses for DOA2U costumes.
 * The game picks them by the fighter's costume id (record +2), so a DOA2U
 * costume (0x40+) never matches:
 * - Hitomi (0x0E): condition 0xFB of 0xB37C0 is "own costume <= 3 or 6"
 *   (her gi), which picks the 0x2CC5AC pose table (moves E3 / E1 / E2 at
 *   indexes 2-4, Matt's E1 / E2). Her gi's DOA2U alternate (kor02 on X of
 *   DOA3 02) is 0x40+.
 * - Kasumi (0x05): 0xB3950 drops pose index 2 (move B1, drawing her sword)
 *   for costumes 6-8 and 0B-10 (0xB3B94: DOA3 kas08 / kas12 / kas15 and
 *   their hair options have no sword) and keeps it for every other id, so
 *   every DOA2U costume drew a sword.
 * costume_pose_proxy gives the DOA3 id that behaves like the costume: an
 * option on a DOA3 costume (storage x/y/l files, the order's DOA2U files on
 * DOA3 costumes) acts as that costume's own first id; Kasumi's DOA2U
 * costumes as 00 (with a sword, Matt: DOA2U kas00 / 01 / 02 / 03 / 07 and
 * their hair options) or 06 (without). */
static uint32_t costume_pose_proxy(uint32_t ch, uint32_t costume)
{
    int i; uint32_t a, slot, alt;
    if (ch > 0x18 || costume < 0x40 || costume == 0xFF) return costume;
    if (d2_lookup(ch, costume, &i, &a)) {
        int r = pp_row(MEM8(C_CHAR_GROUP + ch), i);
        if (r >= 0) {   /* rollback.474: a 3++ costume poses as the disc costume of the same model */
            uint32_t px = pp_proxy(MEM8(C_CHAR_GROUP + ch), r, a);
            return px != 0xFF ? px : costume;
        }
        if (ch == 0x05) {
            int num = doa2u_number(MEM8(C_CHAR_GROUP + ch), i);
            return (num >= 0 && num <= 3) || num == 7 ? 0x00 : 0x06;
        }
        return costume;
    }
    if (doa3_opt_lookup(ch, costume, &slot, &alt) && slot < disc_slot_count(ch)) {
        uint32_t vt = MEM32(C_DISC_VARIANTS + ch * 4), ct = MEM32(C_DISC_IDS + ch * 4), s, base = 0;
        if (!vt || !ct) return costume;
        for (s = 0; s < slot; s++) base += MEM8(vt + s);
        return MEM8(ct + base);
    }
    return costume;
}
/* 2.0.1.18: a DOA3++ costume of a new slot marked as having no sword
 * (kasD4: posed as the ponytail 05, which has one) */
static int pp_no_sword(uint32_t ch, uint32_t costume)
{
    int i, r; uint32_t a, grp;
    if (ch > 0x18 || costume < 0x40 || costume == 0xFF || !d2_lookup(ch, costume, &i, &a)) return 0;
    grp = MEM8(C_CHAR_GROUP + ch);
    r = pp_row(grp, i);
    return r >= 0 && r < DOA2U_PER_GRP && a < 4 && s_pp_nosword[grp][r][a];
}
/* 0xB37C0 (condition al for side ecx): a leaf; both records' costumes read
 * as their proxies for the call */
void sub_000B37C0_gen(void);
void sub_000B37C0(void)
{
    uint8_t c0 = MEM8(C_FIGHT_REC + 2), c1 = MEM8(C_FIGHT_REC + 0x6A);
    MEM8(C_FIGHT_REC + 2) = (uint8_t)costume_pose_proxy(MEM8(C_FIGHT_REC + 1), c0);
    MEM8(C_FIGHT_REC + 0x6A) = (uint8_t)costume_pose_proxy(MEM8(C_FIGHT_REC + 0x69), c1);
    if (DOA3_IS_PAL()) { extern void eu_sub_000B3A00_gen(void); eu_sub_000B3A00_gen(); }
    else sub_000B37C0_gen();
    MEM8(C_FIGHT_REC + 2) = c0; MEM8(C_FIGHT_REC + 0x6A) = c1;
}
/* 0xB3950 (the pose for side 0x5A25FE): Kasumi's sword check (0xB3A99) done
 * again after it for a DOA2U costume without a sword: index 2 (B1) becomes
 * index 1 if the last pose was index 0, else 0, as the game does */
void sub_000B3950_gen(void);
void sub_000B3950(void)
{
    uint32_t side = MEM8(C_POSE_SIDE), rec;
    uint8_t last;
    if (side > 1) side = 0;
    rec = C_FIGHT_REC + side * 0x68;
    last = MEM8(C_POSE_LAST + side);
    if (DOA3_IS_PAL()) { extern void eu_sub_000B3B90_gen(void); eu_sub_000B3B90_gen(); }
    else sub_000B3950_gen();
    if (MEM8(rec + 1) == 0x05 && MEM8(rec + 2) >= 0x40 && MEM8(C_POSE_LAST + side) == 2 &&
        MEM16(C_POSE_MOVE + side * 2) == MEM16(C_KAS_POSE_TBL + 4) &&
        (costume_pose_proxy(0x05, MEM8(rec + 2)) == 0x06 || pp_no_sword(0x05, MEM8(rec + 2)))) {
        uint32_t k = last == 0 ? 1 : 0;
        MEM16(C_POSE_MOVE + side * 2) = MEM16(C_KAS_POSE_TBL + k * 2);
        MEM8(C_POSE_LAST + side) = (uint8_t)k;
        {
            static int s_log;
            if (s_log < 8) {
                s_log++;
                fprintf(stderr, "[POSE] Kasumi costume %02X has no sword: pose %u (move %02X) for B1\n",
                        MEM8(rec + 2), k, MEM16(C_POSE_MOVE + side * 2));
                fflush(stderr);
            }
        }
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* rollback.429: Character Select's players, for the netplay name tags. The
 * select's frame step 0xCB310 (ebx = its state) runs the handler of each
 * port's controller entry (state + 0x10 + port * 0x38: +0x13 active, +0x1A
 * the slot it picks for: side + 2 * member, so 0 / 2 the left team's
 * panels and 1 / 3 the right's). A partner slot nobody owns is picked by
 * that side's main player (Matt's 3-player VS Tag: PLAYER-2 on both right
 * panels). */
static uint32_t s_sel_state;
static unsigned s_sel_frame;
void sub_000CB310_gen(void);
void sub_000CB310(void)
{
    extern unsigned g_doa3_frames_presented;
    s_sel_state = ebx;
    s_sel_frame = g_doa3_frames_presented;
    CALL_GEN(000CB310, 000CB3B0);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* -2: not on Character Select (no step in the last few frames); -1: no
 * player; else the port picking for that slot */
int doa3_select_slot_port(int slot)
{
    extern unsigned g_doa3_frames_presented;
    uint32_t st = s_sel_state, p;
    if (!st || g_doa3_frames_presented - s_sel_frame > 3u) return -2;
    if (slot < 0 || slot > 3) return -1;
    for (p = 0; p < 4; p++) {
        uint32_t rec = st + 0x10 + p * 0x38;
        if (!(MEM32(DOA3_VA(0x73C8C8)) & (1u << p)) || !MEM8(rec + 0x13)) continue;
        if (MEM8(rec + 0x1A) == (uint32_t)slot) return (int)p;
    }
    return slot >= 2 ? doa3_select_slot_port(slot - 2) : -1;
}
/* 1 when the select has four panels (Tag) */
int doa3_select_is_tag(void)
{
    int s;
    if (MEM8(DOA3_VA(0xC59866))) return 1;
    for (s = 2; s < 4; s++) {
        uint32_t st = s_sel_state, p;
        if (!st) return 0;
        for (p = 0; p < 4; p++)
            if ((MEM32(DOA3_VA(0x73C8C8)) & (1u << p)) && MEM8(st + 0x10 + p * 0x38 + 0x13) &&
                MEM8(st + 0x10 + p * 0x38 + 0x1A) == (uint32_t)s) return 1;
    }
    return 0;
}

/* 2026-12-20: DOA2U's common animation for the vault (d2s_vault.c) into
 * DOA3's common banks once they are relocated at boot */
void sub_00083510_gen(void);
void sub_00083510(void)
{
    CALL_GEN(00083510, 000833D0);
    d2s_vault_boot();
    d2s_tumble_boot();
}
/* the common-move entry lookups (AX the move): the vault's carriers get
 * DOA2U's entries while an imported stage is loaded */
void sub_000AE660_gen(void);
void sub_000AE660(void)
{
    uint32_t e;
    if (d2s_vault_entry(LO16(eax), &e) || d2s_tumble_entry(LO16(eax), &e)) { eax = e; esp += 4; return; }
    CALL_GEN(000AE660, 000AE8A0);
}
void sub_000B12A0_gen(void);
void sub_000B12A0(void)
{
    uint32_t e;
    if (d2s_vault_entry(LO16(eax), &e) || d2s_tumble_entry(LO16(eax), &e)) { eax = e; esp += 4; return; }
    CALL_GEN(000B12A0, 000B14E0);
}
/* 2026-12-24, DOA2U's stair tumble (d2s_tumble.c has the rules): */
/* the landing handler (the fighter on the stack) */
void sub_000AB540_gen(void);
void sub_000AB540(void)
{
    if (MEM32(esp + 4u) < 2u && d2s_tumble_landing(MEM32(esp + 4u))) { CALL_SUB(000AB490, 000AB5D0); return; }   /* its tail */
    CALL_GEN(000AB540, 000AB680);
}
/* ResolveEndStateMove (EDI the fighter; AX the kind, 1 a common move) */
void sub_000ABF50_gen(void);
void sub_000ABF50(void)
{
    if (edi < 2u && d2s_tumble_next(edi)) { SET_LO16(eax, 1); esp += 4; }
    else CALL_GEN(000ABF50, 000AC090);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* the step in the air (ESI the fighter) */
void sub_000A2800_gen(void);
void sub_000A2800(void)
{
    uint32_t f = esi;
    int land = f < 2u && d2s_tumble_lands(f);
    CALL_GEN(000A2800, 000A2950);
    if (land && MEM8(DOA3_VA(0x59CF58u) + f * 0x68u + 0x50u) == 1u) {   /* DOA3's own rule left it in the air */
        uint32_t r[3] = { eax, ecx, edx };
        ecx = f;
        PUSH32(esp, 0); CALL_SUB(000A2AA0, 000A2BF0);
        eax = r[0]; ecx = r[1]; edx = r[2];
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* GetMoveDamage (the fighter on the stack; AX) */
void sub_000AE290_gen(void);
void sub_000AE290(void)
{
    uint32_t f = MEM32(esp + 4u);
    int t = f < 2u ? d2s_tumble_damage(f) : 0;
    if (t == 2) { SET_LO16(eax, d2s_tumble_cap(f, 1u)); esp += 4; }
    else {
        CALL_GEN(000AE290, 000AE4D0);
        if (t) SET_LO16(eax, d2s_tumble_cap(f, LO16(eax)));
    }
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* the fight's per-frame flags: a combo goes on over the stair */
void sub_000B5090_gen(void);
void sub_000B5090(void)
{
    int stair = d2s_tumble_ready() && d2s_stair_now(), f;
    uint8_t was[2];
    was[0] = MEM8(DOA3_VA(0x59CFB4u)); was[1] = MEM8(DOA3_VA(0x59D01Cu));
    CALL_GEN(000B5090, 000B52D0);
    for (f = 0; f < 2; f++) if (was[f] && (stair || d2s_tumbling(f ^ 1))) MEM8(DOA3_VA(0x59CFB4u) + (uint32_t)f * 0x68u) = was[f];
    if (g_fib_slice_due) xbox_fiber_timeslice();
}
/* the body's tilt to the ground (EBX the fighter): none in a tumble, as in
 * a fall */
void sub_00098180_gen(void);
void sub_00098180(void)
{
    uint32_t f = ebx;
    uint8_t was;
    if (f > 1u || !d2s_tumbling((int)f)) { CALL_GEN(00098180, 00098290); return; }
    was = MEM8(DOA3_VA(0x9B26BCu) + f);
    MEM8(DOA3_VA(0x9B26BCu) + f) = 1;
    CALL_GEN(00098180, 00098290);
    MEM8(DOA3_VA(0x9B26BCu) + f) = was;
}

/* 2026-12-20: the imported stages in DOA3's random picks (d2s.c "the
 * random picks"): FillStageListFromPool (Story's random fights, Time
 * Attack's), and GetNextFightStage's rematch Random re-roll, seen through
 * PickRandomIndexNoRepeat (called only there, EAX the table's count) */
void sub_0007E290_gen(void);
void sub_0007E290(void)
{
    if (d2s_random_fill(MEM32(esp + 4u), MEM8(esp + 8u))) { esp += 4; return; }
    CALL_GEN(0007E290, 0007E150);
}
static int s_reroll_count = -1;
void sub_0007E0F0_gen(void);
void sub_0007E0F0(void)
{
    s_reroll_count = (int)eax;
    CALL_GEN(0007E0F0, 0007DFB0);
}
void sub_00077DC0_gen(void);
void sub_00077DC0(void)
{
    uint32_t st;
    s_reroll_count = -1;
    CALL_GEN(00077DC0, 00077C70);
    if (s_reroll_count > 0 && d2s_random_rematch((uint32_t)s_reroll_count, &st)) SET_LO8(eax, (uint8_t)st);
    s_reroll_count = -1;
}
