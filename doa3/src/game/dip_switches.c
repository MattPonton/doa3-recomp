/**
 * Dip switches (see dip_switches.h).
 */
#include <windows.h>

#include "dip_switches.h"
#include "video_settings.h"

static const struct { const char *key, *label, *help; dip_group group; } k_dip[DIP_COUNT] = {
    [DIP_UNLOCK_ALL] = {
      "UnlockAll", "Unlock all characters, costumes, and movies",
      "Makes every character, costume and Theater movie available in the menus. Your save "
      "is not changed: turn this off to go back to what you have unlocked yourself. Re-enter "
      "Character Select or Theater to refresh the list. The credits movie is not unlocked by "
      "this; it still depends on your own save.",
      DIP_GROUP_QOL },
    [DIP_RANDOM_STAGE_DEFAULT] = {
      "RandomStageDefault", "Random is default stage option",
      "Sets the default cursor position to Random when selecting stages.",
      DIP_GROUP_QOL },
    [DIP_RANDOM_ALT_COSTUMES] = {
      "RandomAltCostumes", "Random includes alternate costume colors from disc",
      "Enables alternate colors and hairstyles as picks when selecting a random character. "
      "Also allows opponents in Time Attack and Survival to get alternate colors and hairstyles.",
      DIP_GROUP_QOL },
    [DIP_RANDOM_HDD_COSTUMES] = {
      "RandomStorageCostumes", "Random includes costumes from storage",
      "Enables custom costumes from the TDATA folder as picks when selecting a random character. "
      "Also allows opponents in Time Attack and Survival to get custom costumes.",
      DIP_GROUP_QOL },
    [DIP_SHARED_COSTUMES] = {
      "SharedCostumes", "Players can select the alternate colors of the same costume",
      "Allows both players to highlight the same costume as long as an alternate version is available "
      "and is unique enough.",
      DIP_GROUP_QOL },
    [DIP_LSTICK_MENUS] = {
      "LeftStickMenus", "Left Stick enabled for menu navigation",
      "Enables left stick for menu movement.",
      DIP_GROUP_QOL },
    [DIP_WORLD_MAP_LOCATIONS] = {
      "WorldMapLocations", "Accurate Locations on Stage Select's World Map",
      "Beach's location is incorrectly set to the Aqua Palace location on the world map. "
      "On: Beach's location is switched with Aqua Palace's location.",
      DIP_GROUP_QOL },
    [DIP_REPLAY_FINAL_ONLY] = {
      "ReplayFinalRoundOnly", "Only show replay on final round",
      "Only the round that decides a match shows the replay after the round ends.",
      DIP_GROUP_QOL },
    [DIP_WINNER_FINAL_ONLY] = {
      "WinnerFinalRoundOnly", "Only show winner on final round",
      "Only the round that decides a match shows the win pose after the round ends.",
      DIP_GROUP_QOL },
    [DIP_SKIP_BOOT] = {
      "SkipToPressStart", "Skip to Press Start screen at boot",
      "Goes straight to the PRESS START screen at boot: NOW LOADING shows briefly in place of "
      "the legal text, and the TECMO logo, the Team NINJA movie and the opening movie are "
      "skipped (the opening silently, and only the first time; it still plays in the attract "
      "loop later). Always on in netplay.",
      DIP_GROUP_QOL },
    [DIP_LEDGE_THROW_DAMAGE] = {
      "LedgeThrowDamage", "Fix Lorelei's Cliff damage",
      "In the original game, on the Lorelei stage, a fighter could be knocked off a ledge by "
      "a throw or hold and take an incorrect amount of damage from the fall. Enabling this "
      "makes it so throws and holds do the intended amount of damage.",
      DIP_GROUP_BALANCE },
    [DIP_INVERTED_TAG_ATTACKS] = {
      "InvertedTagAttacks", "Fix Inverted Tag Attacks",
      "In the original game, during co-op Tag play, when the active fighter is back-facing and the "
      "inactive partner presses 6F+P+K or 4F+P+K to tag in with an attack, the two attacks are "
      "swapped. Enabling this makes the inactive partner's 6F+P+K and 4F+P+K match the active "
      "player's input.",
      DIP_GROUP_BALANCE },
    [DIP_BUFFERED_BACKDASH_FREESTEP] = {
      "BufferedBackdashFreestep", "Fix Guarding after a buffered Back Dash",
      "In the original game, buffering a Back Dash (44) out of recovery while continuing to hold back "
      "can fail to enter backwards Free Step and instead walk backwards. Enabling this prevents "
      "duplicate directional entries from blocking the transition.",
      DIP_GROUP_BALANCE },
    [DIP_2U_STAGES] = {
      "Stages2U", "Add DOA2U's stages to the stage lists",
      "Adds the stages of DEAD OR ALIVE 2 ULTIMATE to the stage lists (Versus, Time Attack, Sparring, Watch, "
      "and Tag Battles where DOA2U has them), finished ports and unfinished ones alike. Needs the stages imported "
      "from the DOA2 Ultimate disc (DEAD OR ALIVE 2 ULTIMATE, below). Takes effect at the next launch. Offline only: always off in netplay.",
      DIP_GROUP_OTHER },
    [DIP_2U_BLOOM] = {
      "Bloom2U", "Bloom on DOA2U's stages",
      "The soft glow around bright areas that DEAD OR ALIVE 2 ULTIMATE draws on some of its stages, such as "
      "Yozakura and Ray House. STAGE ONLY (default) keeps the stage bloom while preventing fighters from blowing out; "
      "ON matches DOA2U's full-screen bloom; OFF disables bloom entirely. DOA3's own stages have none.",
      DIP_GROUP_OTHER },
};

/* 1.0.0: the ledge throw damage fix is to ship always on and out of the
 * menu (dip_hidden returning 1 for it). 0.2.25: listed again, on by default;
 * 0.2.28: kept listed for 1.0.0 (Matt: players may want the original). */
int dip_hidden(dip_switch d) { (void)d; return 0; }
static int dip_default(int i) { return i == DIP_2U_BLOOM ? DIP_2U_BLOOM_STAGE : 0; }

static volatile LONG g_loaded;
static volatile LONG g_on[DIP_COUNT];

static void dip_load(void)
{
    int i;
    if (g_loaded) return;
    for (i = 0; i < DIP_COUNT; i++) {
        int v = (int)GetPrivateProfileIntA("DipSwitches", k_dip[i].key, dip_default(i),
                                           doa3_settings_ini_path());
        if (i == DIP_2U_BLOOM) g_on[i] = (v < 0 || v > DIP_2U_BLOOM_STAGE) ? DIP_2U_BLOOM_STAGE : v;
        else g_on[i] = v != 0;
    }
    /* 1.0.2: Unlock all moved here from the Debug tab ([Debug] UnlockAll);
     * an ini saved before keeps its setting until the switch is saved. */
    if (GetPrivateProfileIntA("DipSwitches", "UnlockAll", -1, doa3_settings_ini_path()) == -1)
        g_on[DIP_UNLOCK_ALL] = GetPrivateProfileIntA("Debug", "UnlockAll", 0,
                                                      doa3_settings_ini_path()) != 0;
    /* rollback.489: an ini saved with the per-stage switches: Stages2U on
     * when any of them was, until the switch is saved */
    if (GetPrivateProfileIntA("DipSwitches", "Stages2U", -1, doa3_settings_ini_path()) == -1) {
        static const char *const k_old[] = { "Yozakura2U", "KokuAn2U", "Aquarium2U", "Biolab2U", "BuraiZenin2U", "Cyclotron2U", "DangerZone2U", "Downtown2U", "Island2U", "Miyama2U", "RayHouse2U", "Shrine2U", "Safari2U", "Prairie2U", "GreatWall2U", "SuspensionBridge2U", "Crimson2U", "DemonsChurch2U", "DragonHill2U", "WhiteStorm2U", "Opera2U", "AerialGardens2U" };
        unsigned k;
        for (k = 0; k < sizeof k_old / sizeof k_old[0]; k++)
            if (GetPrivateProfileIntA("DipSwitches", k_old[k], 0, doa3_settings_ini_path())) g_on[DIP_2U_STAGES] = 1;
    }
    g_loaded = 1;
}

const char *dip_key(dip_switch d)   { return (unsigned)d < DIP_COUNT ? k_dip[d].key : ""; }
const char *dip_label(dip_switch d) { return (unsigned)d < DIP_COUNT ? k_dip[d].label : ""; }
const char *dip_help(dip_switch d)  { return (unsigned)d < DIP_COUNT ? k_dip[d].help : ""; }
dip_group   dip_get_group(dip_switch d) { return (unsigned)d < DIP_COUNT ? k_dip[d].group : DIP_GROUP_OTHER; }
const char *dip_group_label(dip_group g)
{
    switch (g) {
    case DIP_GROUP_QOL:     return "Quality of Life";
    case DIP_GROUP_BALANCE: return "Game Balance";
    default:                return "";
    }
}


/* rollback.67: the netplay profile's switches, the same on both players
 * whatever their own settings say: every switch changes what the game does
 * (and holds in its memory), so all of them are fixed. rollback.102 (Matt):
 * random picks among the disc's alternate costumes are on; they draw from
 * the game's own random pool (0x404998) and counters that run the same on
 * both games. Storage costumes stay off: they would need each player's E:,
 * and HDD\NETPLAY starts empty anyway. */
static const unsigned char k_netplay[DIP_COUNT] = {
    [DIP_UNLOCK_ALL]           = 1,
    [DIP_RANDOM_STAGE_DEFAULT] = 1,
    [DIP_RANDOM_ALT_COSTUMES]  = 1,
    [DIP_RANDOM_HDD_COSTUMES]  = 0,
    [DIP_SHARED_COSTUMES]      = 1,
    [DIP_LSTICK_MENUS]         = 1,
    [DIP_WORLD_MAP_LOCATIONS]  = 1,
    [DIP_REPLAY_FINAL_ONLY]    = 0,
    [DIP_WINNER_FINAL_ONLY]    = 0,
    /* rollback.150 (Matt): the boot skips are always on in netplay */
    [DIP_SKIP_BOOT]            = 1,
    [DIP_LEDGE_THROW_DAMAGE]   = 1,
    [DIP_INVERTED_TAG_ATTACKS] = 1,
    [DIP_BUFFERED_BACKDASH_FREESTEP] = 1,
    /* rollback.480: offline only for now */
    [DIP_2U_STAGES]            = 0,
    [DIP_2U_BLOOM]             = DIP_2U_BLOOM_STAGE,
};

int dip_netplay_fixed(void)
{
    extern int xbox_path_netplay_profile(void);
    static int s_on = -1;
    if (s_on < 0) s_on = xbox_path_netplay_profile() ? 1 : 0;
    return s_on;
}

int dip_get(dip_switch d)
{
    if ((unsigned)d >= DIP_COUNT) return 0;
    if (dip_netplay_fixed()) return k_netplay[d];
    if (dip_hidden(d)) return 1;
    dip_load();
    return (int)g_on[d];
}

int dip_get_own(dip_switch d)
{
    if ((unsigned)d >= DIP_COUNT) return 0;
    dip_load();
    return (int)g_on[d];
}

void dip_set(dip_switch d, int on)
{
    if ((unsigned)d >= DIP_COUNT) return;
    dip_load();
    if (d == DIP_2U_BLOOM) g_on[d] = (on < 0) ? 0 : (on > DIP_2U_BLOOM_STAGE ? DIP_2U_BLOOM_STAGE : on);
    else g_on[d] = on ? 1 : 0;
}

void dip_reset(void)
{
    int i;
    dip_load();
    for (i = 0; i < DIP_COUNT; i++) g_on[i] = dip_default(i);
}

int dip_save(void)
{
    int i, ok = 1;
    dip_load();
    for (i = 0; i < DIP_COUNT; i++)
        if (!dip_hidden((dip_switch)i)) {
            const char *val = g_on[i] == 2 ? "2" : (g_on[i] ? "1" : "0");
            ok &= WritePrivateProfileStringA("DipSwitches", k_dip[i].key, val,
                                             doa3_settings_ini_path()) != 0;
        }
    return ok;
}
