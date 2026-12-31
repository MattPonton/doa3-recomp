/**
 * Dead or Alive 3 (EUROPE / 3.2) - Region-specific manual override shims.
 *
 * Linked alongside recomp_manual.c into the single DOA3 executable.
 * Every generated EUROPE symbol is prefixed `eu_sub_XXXXXXXX` by
 * tools/recomp/prefix_eu.py so JAPAN and EUROPE coexist in one binary.
 *
 * Shared D3D8 (KickOff, SetRenderTarget, SetGammaRamp), XAPI Fibers, CRT
 * memmove, and XInput/XPP implementations live in recomp_manual.c and switch
 * addresses at runtime via DOA3_IS_PAL(); this file forwards EUROPE's entry
 * points to them and provides EUROPE's own camera, GPU-delay, and CRI/Sofdec
 * hooks listed in tools/recomp/overrides_3.2.txt.
 */

#define RECOMP_GENERATED_CODE
#include "eu_recomp_funcs.h"
#include "xbe_layout.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "../free_camera.h"
#include "../video_settings.h"
#include "../game_audio.h"
#include "../announcer_policy.h"

extern void xbox_fiber_yield(void);
extern int  xbox_fiber_current(void);
extern unsigned g_doa3_frames_presented;
extern volatile long g_doa3_gpu_delay_frame;
extern volatile long g_ds_det_held;
extern int g_doa3_movie_hybrid;
extern void doa3_det_busy_wait_lap(const char *what, uint32_t obj,
                                   unsigned *frame, uint32_t *last, unsigned *polls);

/* Shared implementations in recomp_manual.c (runtime-switched on DOA3_IS_PAL) */
extern void sub_001E27C0(void); /* CDevice::KickOff */
extern void sub_001DC8E0(void); /* D3DDevice_SetRenderTarget */
extern void sub_001DC360(void); /* D3DDevice_SetGammaRamp */
extern void sub_0018C934(void); /* CreateFiber */
extern void sub_0018C9C0(void); /* DeleteFiber */
extern void sub_0018C9D3(void); /* SwitchToFiber */
extern void sub_001B73D0(void); /* CRT memmove */
extern void sub_0021157D(void); /* XGetDevices */
extern void sub_0021159F(void); /* XGetDeviceChanges */
extern void sub_00211823(void); /* XInputOpen */
extern void sub_00211898(void); /* XInputClose */
extern void sub_002118A4(void); /* XInputGetCapabilities */
extern void sub_00211A96(void); /* XInputGetState */
extern void sub_00211B07(void); /* XInputSetState */

/* Shared costume & DOA2U cloth/CAT handlers in recomp_manual.c */
extern void sub_00011980(void);
extern void sub_00086AD0(void);
extern void sub_00086C20(void);
extern void sub_00086CC0(void);
extern void sub_000CC980(void);
extern void sub_000CD870(void);
extern void sub_000CD7C0(void);
extern void sub_000D18A0(void);
extern void sub_0006DF00(void);
extern void sub_000CD110(void);
extern void sub_000CD900(void);
extern void sub_000CCC70(void);
extern void sub_00076B30(void);
extern void sub_0007DDE0(void);
extern void sub_000B37C0(void);
extern void sub_000B3950(void);
extern void sub_00045710(void);
extern void sub_0003B120(void);
extern void sub_0003B850(void);
extern void sub_00041DC0(void);
extern void sub_000437A0(void);
extern void sub_0003DE90(void);
extern void sub_00043CC0(void);
extern void sub_0001E060(void);
extern void sub_00040E80(void);
extern void sub_0004A180(void);

/* Shared DOA2U stage & Sparring handlers in recomp_manual.c */
extern void sub_00012470(void);
extern void sub_00012B60(void);
extern void sub_00016840(void);
extern void sub_001894B0(void);
extern void sub_00021DD0(void);
extern void sub_00051150(void);
extern void sub_00051790(void);
extern void sub_00053E60(void);
extern void sub_0008AAE0(void);
extern void sub_0018B31B(void);
extern void sub_00076E50(void);
extern void sub_00077390(void);
extern void sub_000776D0(void);
extern void sub_00077A70(void);
extern void sub_00077DC0(void);
extern void sub_0007E0F0(void);
extern void sub_0007E290(void);
extern void sub_0007F1A0(void);
extern void sub_00083510(void);
extern void sub_00085C40(void);
extern void sub_00098180(void);
extern void sub_00099A40(void);
extern void sub_00099B30(void);
extern void sub_00099D00(void);
extern void sub_000A1F00(void);
extern void sub_000A2800(void);
extern void sub_000A2AF0(void);
extern void sub_000A6F80(void);
extern void sub_000A77B0(void);
extern void sub_000A7990(void);
extern void sub_000A8510(void);
extern void sub_000AB540(void);
extern void sub_000ABAE0(void);
extern void sub_000ABB40(void);
extern void sub_000ABF50(void);
extern void sub_000AE290(void);
extern void sub_000AE660(void);
extern void sub_000B12A0(void);
extern void sub_000B5090(void);
extern void sub_000B7180(void);
extern void sub_000B9140(void);
extern void sub_000B9980(void);
extern void sub_000BC530(void);
extern void sub_000BC680(void);
extern void sub_000BD830(void);
extern void sub_000CB310(void);
extern void sub_000CD620(void);
extern void sub_000CD760(void);
extern void sub_000CD790(void);
extern void sub_000D3590(void);
extern void sub_000D65A0(void);
extern void sub_000D7660(void);
extern void sub_000D83B0(void);
extern void sub_000D8470(void);
extern void sub_000DBA40(void);
extern void sub_000DBE20(void);
extern void sub_000DC7D0(void);
extern void sub_000DCCA0(void);
extern void sub_000DCED0(void);
extern void sub_000DDDF0(void);
extern void sub_000E8290(void);
extern void sub_000E8590(void);
extern void sub_000E8A70(void);
extern void sub_000E8DC0(void);
extern void sub_000E8E60(void);
extern void sub_000E8F60(void);
extern void sub_000E8FD0(void);
extern void sub_00049BA0(void);
extern void sub_0017E410(void);
extern void sub_00180730(void);
extern void sub_00180FA0(void);
extern void sub_001C79F0(void);

/* ======================================================================
 * D3D8 / Fibers / CRT / XPP / Costumes / DOA2U Cloth forwarders
 * ====================================================================== */

void eu_sub_001E3100(void) { sub_001E27C0(); }
void eu_sub_001DD220(void) { sub_001DC8E0(); }
void eu_sub_001DCCA0(void) { sub_001DC360(); }

void eu_sub_0018D2A4(void) { sub_0018C934(); }
void eu_sub_0018D330(void) { sub_0018C9C0(); }
void eu_sub_0018D343(void) { sub_0018C9D3(); }

void eu_sub_001B7D40(void) { sub_001B73D0(); }
void eu_sub_001B8620(void) { sub_001B73D0(); }

void eu_sub_00211EBD(void) { sub_0021157D(); }
void eu_sub_00211EDF(void) { sub_0021159F(); }
void eu_sub_00212163(void) { sub_00211823(); }
void eu_sub_002121D8(void) { sub_00211898(); }
void eu_sub_002121E4(void) { sub_002118A4(); }
void eu_sub_002123D6(void) { sub_00211A96(); }
void eu_sub_00212447(void) { sub_00211B07(); }

/* Costumes (TDATA expansion, 3++, DOA2U, Character Select, Story, win poses) */
void eu_sub_00011980(void) { sub_00011980(); }
void eu_sub_00086BF0(void) { sub_00086AD0(); }
void eu_sub_00086D40(void) { sub_00086C20(); }
void eu_sub_00086DE0(void) { sub_00086CC0(); }
void eu_sub_000CCA20(void) { sub_000CC980(); }
void eu_sub_000CD910(void) { sub_000CD870(); }
void eu_sub_000CD860(void) { sub_000CD7C0(); }
void eu_sub_000D1880(void) { sub_000D18A0(); }
void eu_sub_0006DCA0(void) { sub_0006DF00(); }
void eu_sub_000CD1B0(void) { sub_000CD110(); }
void eu_sub_000CD9A0(void) { sub_000CD900(); }
void eu_sub_000CCD10(void) { sub_000CCC70(); }
void eu_sub_000769B0(void) { sub_00076B30(); }
void eu_sub_0007DCA0(void) { sub_0007DDE0(); }
void eu_sub_000B3A00(void) { sub_000B37C0(); }
void eu_sub_000B3B90(void) { sub_000B3950(); }

/* DOA2U CAT / cloth / fur / limb-frame / Gen Fu hat / Zack taunt fixes */
void eu_sub_000456F0(void) { sub_00045710(); }
void eu_sub_0003B0F0(void) { sub_0003B120(); }
void eu_sub_0003B820(void) { sub_0003B850(); }
void eu_sub_00041D90(void) { sub_00041DC0(); }
void eu_sub_00043780(void) { sub_000437A0(); }
void eu_sub_0003DE60(void) { sub_0003DE90(); }
void eu_sub_00043CA0(void) { sub_00043CC0(); }
void eu_sub_0001E080(void) { sub_0001E060(); }
void eu_sub_00040E50(void) { sub_00040E80(); }
void eu_sub_0004A160(void) { sub_0004A180(); }


/* DOA2U stages & Sparring forwarders */
void eu_sub_00012470(void) { sub_00012470(); } /* InvertedTagAttacks dip (inactive tag partner) */
void eu_sub_00012B60(void) { sub_00012B60(); } /* training_input_end */
void eu_sub_00016860(void) { sub_00016840(); } /* training_stagger_cpu */
void eu_sub_00189E10(void) { sub_001894B0(); } /* training_reset */
void eu_sub_00021D00(void) { sub_00021DD0(); } /* d2s_fall_camera (stage transition camera) */
void eu_sub_00051130(void) { sub_00051150(); } /* d2s_shadow (fighter shadow opacity/light) */
void eu_sub_00051770(void) { sub_00051790(); } /* d2s_deform_surface (deformable snow shadow plane) */
void eu_sub_00053E40(void) { sub_00053E60(); } /* boot skip: title-attract opening movie */
void eu_sub_0008AC40(void) { sub_0008AAE0(); } /* boot skip: TECMO logo fade step */
void eu_sub_0018BC8B(void) { sub_0018B31B(); } /* boot skip: Microsoft logo region check */
void eu_sub_00076D00(void) { sub_00076E50(); } /* d2s_test_fight_list (StoryModeInit) */
void eu_sub_00077240(void) { sub_00077390(); } /* d2s_random_tag_list (SetupTagBattleFights) */
void eu_sub_00077580(void) { sub_000776D0(); } /* d2s_random_tag_list (SetupTimeAttackTagFights) */
void eu_sub_00077920(void) { sub_00077A70(); } /* d2s_test_fight_list (SetupSurvivalFights) */
void eu_sub_00077C70(void) { sub_00077DC0(); } /* d2s_random_rematch (GetNextFightStage) */
void eu_sub_0007DFB0(void) { sub_0007E0F0(); } /* PickRandomIndexNoRepeat (rematch re-roll count) */
void eu_sub_0007E150(void) { sub_0007E290(); } /* d2s_random_fill (FillStageListFromPool) */
void eu_sub_0007F060(void) { sub_0007F1A0(); } /* combat_debug_capture (collision pass) */
void eu_sub_000833D0(void) { sub_00083510(); } /* d2s_vault_boot + d2s_tumble_boot */
void eu_sub_00085D30(void) { sub_00085C40(); } /* d2s_load_file (LoadFile stage sound banks) */
void eu_sub_00098290(void) { sub_00098180(); } /* d2s_tumbling (body tilt to ground) */
void eu_sub_00099B90(void) { sub_00099A40(); } /* d2s_body_fall (PlayBodyFallSoundEffect) */
void eu_sub_00099C80(void) { sub_00099B30(); } /* d2s_footstep (PlayFootstepSE) */
void eu_sub_00099E50(void) { sub_00099D00(); } /* d2s_replay_load (ReplayPlayFrame) */
void eu_sub_000A2050(void) { sub_000A1F00(); } /* d2s_landing (PredictStageFallLanding) */
void eu_sub_000A2950(void) { sub_000A2800(); } /* d2s_tumble_lands (air step) */
void eu_sub_000A2C40(void) { sub_000A2AF0(); } /* InitStageTransitionJump (Koku An / vy scale) */
void eu_sub_000A70C0(void) { sub_000A6F80(); } /* d2s_tumble_jump (transition partner jump) */
void eu_sub_000A78F0(void) { sub_000A77B0(); } /* d2s_pass_through (DetectStageFall) */
void eu_sub_000A7AD0(void) { sub_000A7990(); } /* StartWallSplatReactions (vault/stair/Koku An) */
void eu_sub_000A8650(void) { sub_000A8510(); } /* ApplyStageTierSwitch (tiers/Koku An/stair) */
void eu_sub_000AB680(void) { sub_000AB540(); } /* d2s_tumble_landing (landing handler) */
void eu_sub_000ABC20(void) { sub_000ABAE0(); } /* IsStageFallOverWallAllowed / danger group */
void eu_sub_000ABC80(void) { sub_000ABB40(); } /* Wall-throw fall-over stage approval */
void eu_sub_000AC090(void) { sub_000ABF50(); } /* d2s_tumble_next (ResolveEndStateMove) */
void eu_sub_000AE4D0(void) { sub_000AE290(); } /* d2s_tumble_damage (GetMoveDamage) */
void eu_sub_000AE8A0(void) { sub_000AE660(); } /* d2s_vault_entry / d2s_tumble_entry */
void eu_sub_000B14E0(void) { sub_000B12A0(); } /* d2s_vault_entry / d2s_tumble_entry #2 */
void eu_sub_000B52D0(void) { sub_000B5090(); } /* d2s_stair_now combo carry */
void eu_sub_000B73C0(void) { sub_000B7180(); } /* combat_debug_contact_begin/end */
void eu_sub_000B9380(void) { sub_000B9140(); } /* ledge carry flag clear */
void eu_sub_000B9BC0(void) { sub_000B9980(); } /* combat_debug_logic_tick + training_fight_tick */
void eu_sub_000BC770(void) { sub_000BC530(); } /* d2s_stage_lights (LoadStageLights) */
void eu_sub_000BC8C0(void) { sub_000BC680(); } /* d2s_fighter_lights (LoadFighterLights) */
void eu_sub_000BDA70(void) { sub_000BD830(); } /* d2s_stage_fog (SetStageFog) */
void eu_sub_000CB3B0(void) { sub_000CB310(); } /* Character Select slot state tracker */
void eu_sub_000CD6C0(void) { sub_000CD620(); } /* d2s_stage_list (Stage Select list builder) */
void eu_sub_000CD800(void) { sub_000CD760(); } /* d2s_variant_can_step left */
void eu_sub_000CD830(void) { sub_000CD790(); } /* d2s_variant_can_step right */
void eu_sub_000D3650(void) { sub_000D3590(); } /* d2s_select_variant_take_pending */
void eu_sub_000D6660(void) { sub_000D65A0(); } /* Random stage default cursor restore */
void eu_sub_000D7720(void) { sub_000D7660(); } /* d2s_stage_list_refresh (Stage Select enter) */
void eu_sub_000D8470(void) { sub_000D83B0(); } /* d2s_select_variant_arrows */
void eu_sub_000D8530(void) { sub_000D8470(); } /* d2s_stage_list_row (cursor keep) */
void eu_sub_000DBAD0(void) { sub_000DBA40(); } /* d2s_after_floor (SetupFloorAndWalls) */
void eu_sub_000DBEB0(void) { sub_000DBE20(); } /* d2s_height (Ground::SampleHeight) */
void eu_sub_000DC860(void) { sub_000DC7D0(); } /* QueryNearestWallForBoundary (DOA2U cam walls) */
void eu_sub_000DCD30(void) { sub_000DCCA0(); } /* FindStagePropTarget (turned props aim) */
void eu_sub_000DCF60(void) { sub_000DCED0(); } /* Turned props collider / wall type 0x18 */
void eu_sub_000DDE80(void) { sub_000DDDF0(); } /* Hit prop wall type 0x18 */
void eu_sub_000E8220(void) { sub_000E8290(); } /* d2s_stage_work_reset (StageWorkReset) */
void eu_sub_000E8520(void) { sub_000E8590(); } /* d2s_draw_current (DrawCurrentStage) */
void eu_sub_000E8A00(void) { sub_000E8A70(); } /* d2s_stage_loaded (HandleStageDataLoaded) */
void eu_sub_000E8D50(void) { sub_000E8DC0(); } /* d2s_prop_count */
void eu_sub_000E8DF0(void) { sub_000E8E60(); } /* d2s_prop_collider + combat_debug_hazard_object */
void eu_sub_000E8EF0(void) { sub_000E8F60(); } /* d2s_prop_disabled + combat_debug_hazard_disabled */
void eu_sub_000E8F60(void) { sub_000E8FD0(); } /* d2s_prop_impact */
void eu_sub_00049B80(void) { sub_00049BA0(); } /* fighter opaque draw (0xB7 bloom mask) */
void eu_sub_0017ECF0(void) { sub_0017E410(); } /* d2s_tex_type_2u (DOA2U texture stage ops) */
void eu_sub_00181010(void) { sub_00180730(); } /* yoz_fx_flush + d2s_late (opaque list end) */
void eu_sub_00181880(void) { sub_00180FA0(); } /* fighter blended/hair draw (0xB7 bloom mask) */
void eu_sub_001C8330(void) { sub_001C79F0(); } /* d2s_audio_mount (CRI AFS partitions 4 & 5) */

/* ======================================================================
 * Camera / Photo Mode / 16:10 Vert+ (EUROPE: 0x00029E00)
 * ====================================================================== */

static int s_eu_fc_pending;
static uint32_t s_eu_fc_camera;
static unsigned char s_eu_fc_backup[0x210 - 0xA8];

void eu_free_camera_frame_restore(void)
{
    if (!s_eu_fc_pending) return;
    memcpy((void *)XBOX_PTR(s_eu_fc_camera + 0xA8), s_eu_fc_backup, sizeof(s_eu_fc_backup));
    s_eu_fc_pending = 0;
}

void eu_sub_00029E00_gen(void);
void eu_sub_00029E00(void)
{
    uint32_t camera;
    float eye[3], target[3], override_eye[3], override_target[3];
    if (ebx >= 5) { eu_sub_00029E00_gen(); return; }
    camera = 0x4DB8D0u + ebx * 0xC80u;
    if (!MEM8(camera + 0xABC)) { eu_sub_00029E00_gen(); return; }
    if (s_eu_fc_pending && s_eu_fc_camera == camera) {
        eu_sub_00029E00_gen();
        return;
    }
    if (s_eu_fc_pending) eu_free_camera_frame_restore();
    for (int i = 0; i < 3; ++i) {
        eye[i] = MEMF(camera + 0xA8 + 4 * i);
        target[i] = MEMF(camera + 0xB8 + 4 * i);
    }
    int override_pose = free_camera_view(ebx, eye, target, override_eye, override_target);
    float original_fov = MEMF(camera + 0xD8);
    float fov = free_camera_projection_fov(ebx, original_fov);
    if (video_get_aspect() == VIDEO_ASPECT_16_10 && fov > 0.001f && fov < 3.13f) {
        fov = 2.0f * atanf((10.0f / 9.0f) * tanf(fov * 0.5f));
    }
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
        eu_sub_00029E00_gen();
        return;
    }
    memcpy(s_eu_fc_backup, (void *)XBOX_PTR(camera + 0xA8), sizeof(s_eu_fc_backup));
    if (override_pose || shake_pose) {
        for (int i = 0; i < 3; ++i) {
            MEMF(camera + 0xA8 + 4 * i) = override_eye[i];
            MEMF(camera + 0xB8 + 4 * i) = override_target[i];
        }
        MEMF(camera + 0xDC) = override_pose ? free_camera_roll() : shake_roll;
    }
    MEMF(camera + 0xD8) = fov;
    {
        uint32_t regs[] = { eax, ecx, edx, ebx, esi, edi, esp, g_seh_ebp };
        double fp[8];
        int top = g_fp_top;
        uint16_t cw = g_x87_cw;
        memcpy(fp, g_fp_stack, sizeof(fp));
        uint32_t near_saved = MEM32(0x59956Cu);
        if (override_pose && free_camera_near_cm() < 30)
            MEMF(0x59956Cu) = free_camera_near_cm() * 0.01f;
        eax = camera;
        PUSH32(esp, 0);
        eu_sub_000276F0();
        MEM32(0x59956Cu) = near_saved;
        eax = regs[0]; ecx = regs[1]; edx = regs[2]; ebx = regs[3];
        esi = regs[4]; edi = regs[5]; esp = regs[6]; g_seh_ebp = regs[7];
        memcpy(g_fp_stack, fp, sizeof(fp));
        g_fp_top = top; g_x87_cw = cw;
    }
    eu_sub_00029E00_gen();
    s_eu_fc_camera = camera;
    s_eu_fc_pending = 1;
}

/* ======================================================================
 * Omega / Genra defeat GPU delay loop (EUROPE: 0x0006BD40, JAPAN: 0x0006BF10)
 * ====================================================================== */

void eu_sub_0006BD40_gen(void);
void eu_sub_0006BD40(void)
{
    esi = 1;
    g_doa3_gpu_delay_frame = 1;
    g_ds_det_held = 2;
    eu_sub_0006BD40_gen();
}

/* ======================================================================
 * CRI / Sofdec / Audio hooks (EUROPE: 16 overrides)
 * ====================================================================== */

/* DirectSound effects-image download (dsstdfx.bin): report success so CRI initializes. */
void eu_sub_000A5DB0(void) { eax = 0; esp += 4; }

/* ADXT_StartAfs (0x00192740) */
void eu_sub_00192740_gen(void);
void eu_sub_00192740(void)
{
    uint32_t adxt = MEM32(esp + 4), part = MEM32(esp + 8), fid = MEM32(esp + 12), p2 = part, f2 = fid;
    int d2s_audio_redirect(uint32_t *part, uint32_t *fid);
    int moved = d2s_audio_redirect(&p2, &f2);
    if (moved) { MEM32(esp + 8) = p2; MEM32(esp + 12) = f2; }
    eu_sub_00192740_gen();
    if (moved) { MEM32(esp - 4 + 8) = part; MEM32(esp - 4 + 12) = fid; }
    game_audio_on_adxt_start(adxt, part, fid);
}

/* Movie start (0x000A4930, eax = index into movie table at 0x2D57D8) */
void eu_sub_000A4930_gen(void);
void eu_sub_000A4930(void)
{
    extern void doa3_movie_hybrid_start(uint32_t index);
    uint32_t sv_eax = eax;
    game_audio_on_movie_start(eax);
    doa3_movie_hybrid_start(sv_eax);
    eax = sv_eax;
    eu_sub_000A4930_gen();
}

/* SaveGame (0x00020CA0) */
void eu_sub_00020CA0_gen(void);
void eu_sub_00020CA0(void)
{
    game_audio_before_save();
    eu_sub_00020CA0_gen();
    game_audio_after_save();
}

/* Streamed voice request entry (0x001C8260): Survival announcer filter */
void eu_sub_001C8260_gen(void);
void eu_sub_001C8260(void)
{
    static Doa3AnnouncerState state;
    int d2s_audio_voice_dropped(uint32_t id);
    bool suppressed = doa3_announcer_suppress(&state, (uint16_t)eax,
        MEM8(0x5A3298u), MEM8(0x5974B4u), MEM8(0x59D998u), MEM8(0x59DA00u),
        MEM16(0x59D9B8u), MEM16(0x59DA20u), g_doa3_frames_presented);
    if (!suppressed && d2s_audio_voice_dropped(eax)) suppressed = true;
    if (suppressed)
        esp += 4;
    else
        eu_sub_001C8260_gen();
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* CRI status busy-wait polls (0x00191470 AFS partition, 0x00191110 ADXF file) */
void eu_sub_00191470_gen(void);
void eu_sub_00191470(void)
{
    static unsigned s_frame = ~0u, s_polls; static uint32_t s_last;
    uint32_t obj = MEM32(esp + 4);
    eu_sub_00191470_gen();
    if (eax != 3u) doa3_det_busy_wait_lap("partition", obj, &s_frame, &s_last, &s_polls);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

void eu_sub_00191110_gen(void);
void eu_sub_00191110(void)
{
    static unsigned s_frame = ~0u, s_polls; static uint32_t s_last;
    uint32_t obj = MEM32(esp + 4);
    eu_sub_00191110_gen();
    if (eax != 3u) doa3_det_busy_wait_lap("file", obj, &s_frame, &s_last, &s_polls);
    if (g_fib_slice_due) xbox_fiber_timeslice();
}

/* CRI idle/watchdog thread (0x00193020) */
void eu_sub_00193020(void)
{
    while (MEM32(0x0040D158u) == 0) {
        MEM32(0x0040D140u) = MEM32(0x0040D140u) + 1;
        xbox_fiber_yield();
    }
    MEM32(0x0040D15Cu) = 1;
    esp += 4;
}

/* CRI file server tick (0x001926D0) */
static unsigned s_eu_crifs_ticks;
void eu_sub_001926D0_gen(void);
void eu_sub_001926D0(void)
{
    if (s_eu_crifs_ticks++ == 0) {
        fprintf(stderr, "[CRI] file server first tick (fiber %d)\n", xbox_fiber_current());
        fflush(stderr);
    }
    eu_sub_001926D0_gen();
}

/* ADX stereo decoder (0x0019E5A0) */
void eu_sub_0019E5A0_gen(void);
void eu_sub_0019E5A0(void) { eu_sub_0019E5A0_gen(); }

/* Hybrid FMV macroblock skip (MPV I/P/B loops: 0x002103A0 / 0x00210C60 / 0x002107A0) */
static void eu_sfd_skip_slice(void)
{
    uint32_t sv_ecx = ecx, sv_ebx = ebx, sv_esi = esi, sv_edi = edi;
    uint32_t dec = MEM32(esp + 4), pptr = MEM32(esp + 8), prem = MEM32(esp + 12), pcons = MEM32(esp + 16);
    uint32_t at = MEM32(dec + 0xC) + (uint32_t)((int32_t)(MEM32(dec + 8) + 7) >> 3) - 8u;
    uint32_t used = at - MEM32(pptr);
    MEM32(pcons) += used;
    MEM32(prem) -= used;
    MEM32(pptr) = at;
    PUSH32(esp, pcons);
    PUSH32(esp, prem);
    PUSH32(esp, pptr);
    PUSH32(esp, 0); eu_sub_001AAA10();
    esp += 0xC;
    ecx = sv_ecx; ebx = sv_ebx; esi = sv_esi; edi = sv_edi;
    esp += 4;
}
void eu_sub_002103A0_gen(void);
void eu_sub_002103A0(void) { if (g_doa3_movie_hybrid) eu_sfd_skip_slice(); else eu_sub_002103A0_gen(); }
void eu_sub_00210C60_gen(void);
void eu_sub_00210C60(void) { if (g_doa3_movie_hybrid) eu_sfd_skip_slice(); else eu_sub_00210C60_gen(); }
void eu_sub_002107A0_gen(void);
void eu_sub_002107A0(void) { if (g_doa3_movie_hybrid) eu_sfd_skip_slice(); else eu_sub_002107A0_gen(); }

/* Sofdec frame copy + CSC (0x0019F3A0) */
void eu_sub_0019F3A0_gen(void);
void eu_sub_0019F3A0(void)
{
    extern void doa3_present_movie_guest(const void *src, int w, int h, int pitch);
    extern void doa3_present_movie_hybrid(uint32_t table);
    static int s_n;
    uint32_t a[6];
    for (int k = 0; k < 6; k++) a[k] = MEM32(esp + 4 + 4u * k);
    eu_sub_0019F3A0_gen();
    if (++s_n <= 6 || (s_n % 60) == 0) {
        fprintf(stderr, "[MOVIE] frame copy #%d (%08X, %08X, %u, %u, %08X, %08X)\n",
                s_n, a[0], a[1], a[2], a[3], a[4], a[5]);
        fflush(stderr);
    }
    {
        uint32_t dst = a[1] & 0x07FFFFFFu;
        if (dst >= 0x1000u && dst + 2880u * 480u < 0x08000000u) {
            if (g_doa3_movie_hybrid) {
                uint32_t table = 0;
                if (MEM32(0x40E4E0u)) {
                    uint32_t r = a[5], pic = MEM32(r), n = MEM32(r + 4), j;
                    int32_t ms = (int32_t)MEM32(pic + 0x1C) / 1000;
                    table = 0xC5BA20u;
                    for (j = 0; j < n && j < 256; j++)
                        if (ms >= (int32_t)MEM32(r + 8 + 4 * j) && ms <= (int32_t)MEM32(r + 0x408 + 4 * j))
                            table = 0xC5A220u;
                }
                doa3_present_movie_hybrid(table);
            } else {
                doa3_present_movie_guest((const void *)XBOX_PTR(dst), 720, 480, 2880);
            }
        }
    }
}

/* CRI message / error sinks (0x0019ACA0 / 0x0019ACF0) */
void eu_sub_0019ACA0_gen(void);
void eu_sub_0019ACA0(void)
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
    eu_sub_0019ACA0_gen();
}

void eu_sub_0019ACF0_gen(void);
void eu_sub_0019ACF0(void)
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
        fprintf(stderr, "[CRI] error #%d (fiber %d, frame %u): %s\n",
                s_n, xbox_fiber_current(), g_doa3_frames_presented, buf);
        fflush(stderr);
    }
    eu_sub_0019ACF0_gen();
}
