/**
 * Dip switches: quality-of-life toggles for the game itself (fixes for
 * original-game limitations and bugs). Every switch defaults to off, so with
 * none set the game behaves exactly as it does on hardware; only the DOA2U
 * stages' bloom, DOA2U's own effect, defaults to on (dip_default). Persisted in the
 * [DipSwitches] section of doa3_settings.ini.
 */
#ifndef DOA3_DIP_SWITCHES_H
#define DOA3_DIP_SWITCHES_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {             /* in Game screen display order */
    /* Quality of Life */
    DIP_UNLOCK_ALL = 0,         /* menus show everything unlocked; the save is unchanged (1.0.2) */
    DIP_RANDOM_STAGE_DEFAULT,   /* stage select opens on Random */
    DIP_RANDOM_ALT_COSTUMES,    /* random picks include alternate costume colors */
    DIP_RANDOM_HDD_COSTUMES,    /* random picks include costumes from storage (TDATA) */
    DIP_SHARED_COSTUMES,        /* both players may pick a costume, in different options */
    DIP_LSTICK_MENUS,           /* left stick also navigates the menus */
    DIP_WORLD_MAP_LOCATIONS,    /* Beach and Aqua Palace in their right world map places */
    DIP_REPLAY_FINAL_ONLY,      /* the KO replay only after the match's last round */
    DIP_WINNER_FINAL_ONLY,      /* the winner's pose only after the match's last round */
    DIP_SKIP_BOOT,              /* rollback.155: straight to PRESS START at boot (the legal
                                 * text, TECMO logo, Team NINJA and first opening movie;
                                 * rb149-154 had a switch for each); always on in netplay */
    /* Game Balance */
    DIP_LEDGE_THROW_DAMAGE,     /* Lorelei two-ledge fall damage */
    DIP_INVERTED_TAG_ATTACKS,   /* inactive tag partner 6/4F+P+K inverted when active is back-facing */
    DIP_BUFFERED_BACKDASH_FREESTEP, /* buffered 44_ out of recovery drops into walk back instead of Free Step 4 */
    /* Additional Content (drawn in its own section) */
    DIP_2U_STAGES,              /* rollback.489: every DOA2U stage in the stage lists (DOA2U's
                                 * spans; finished or not), one switch for all (it replaces
                                 * the per-stage switches of rollback.480-488); needs
                                 * datahdd.afs imported; always off in netplay */
    DIP_2U_BLOOM,               /* 2026-12-23: the DOA2U stages' bloom (d3d8_post_glow.c):
                                 * 0 = OFF, 1 = ON (stage + fighters), 2 = STAGE ONLY (default) */
    DIP_COUNT
} dip_switch;

typedef enum {
    DIP_GROUP_QOL = 0,
    DIP_GROUP_BALANCE,
    DIP_GROUP_OTHER
} dip_group;

enum {
    DIP_2U_BLOOM_OFF   = 0,
    DIP_2U_BLOOM_ON    = 1,
    DIP_2U_BLOOM_STAGE = 2
};

/* rollback.67: 1 in the netplay profile, where dip_get returns the profile's
 * fixed values (dip_set still changes the player's own, for later). */
int dip_netplay_fixed(void);
/* ini key, UI label, tooltip and group for a switch. */
const char *dip_key(dip_switch d);
const char *dip_label(dip_switch d);
const char *dip_help(dip_switch d);
dip_group   dip_get_group(dip_switch d);
const char *dip_group_label(dip_group g);

int  dip_get(dip_switch d);           /* loads the ini on first use */
int  dip_get_own(dip_switch d);       /* rollback.149: the player's own setting, also in netplay */
int  dip_hidden(dip_switch d);        /* always-on fix: not listed, not saved (1.0.0) */
void dip_set(dip_switch d, int on);   /* takes effect immediately */
void dip_reset(void);                 /* the defaults */
int  dip_save(void);                  /* non-zero on success */

#ifdef __cplusplus
}
#endif

#endif /* DOA3_DIP_SWITCHES_H */
