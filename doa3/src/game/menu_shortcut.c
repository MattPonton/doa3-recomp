/* rollback.234: the Press Start shortcut of a netplay room.
 *
 * In a lobby room with a mode (VS Singles, VS Tag, CO-OP Time Attack,
 * CO-OP Survival, Sparring) pressing Start on the Press Start screen goes
 * straight on into that mode, as if the player had picked it on the main
 * menu, and backing out of it (B on the character select) goes back to
 * the Press Start screen. FREE PLAY (and no room) leaves the menus alone.
 *
 * It works the menus the way a player would: on the main menu's page
 * (0xD4A50 -> 0xD6300, page 0 of the menu object) it puts the cursor on
 * the room's item and presses A for the player who pressed Start, and on
 * the Singles/Tag page (0xD4B90 -> 0xD9390, page 2) it picks Singles or
 * Tag and presses A for the page's chooser. Coming back to either page
 * after that presses B, which walks back out to the Press Start screen.
 * Everything it decides comes from guest memory and the session's room
 * type, so both netplay games (and recordings, and spectators) do the
 * same thing on the same frame.
 *
 * The menu object (DOA3 3.1, from the code of 0xD6360 / 0xD6810 /
 * 0xD9390):
 *   +0x0FA, +0x0FC  page transition state (0 and 1: the page takes input)
 *   +0x1D8          the main menu item picked (0 Story, 1 Time Attack,
 *                   2 Survival, 3 Tag Battle, 4 Team Battle, 5 Versus,
 *                   6 Sparring, 8 Watch, ...)
 *   +0x1DC          the main menu cursor; item = MEM32(0x29CB20 + 12 *
 *                   MEM8(0x9B76A4 + cursor)), 0x29CB1C items
 *   +0x1E5          the Singles/Tag page's choice (nonzero: Tag)
 *   +0x228          busy (no input while set)
 *   +0x234          the Singles/Tag page's chooser (controller)
 *   page 2: +0x122 == 0 and +0x124 0 or 1 take input; 0xC590FC blocks it
 * Controllers: 0x73C8D0 + n * 0x2C the game's buttons (held), +8 the
 * buttons pressed this frame; 0xD5110 turns them into the menus' words
 * (0x100 A, 0x220 B, 0x10 Start). */
#include <stdint.h>
#include <stdio.h>
#include "recomp/recomp_types.h"
#include "menu_shortcut.h"

int netboot_room(void);            /* online/netboot.c: -1 none */
int netboot_room_players(void);    /* rollback.236: 2 or 4 */
extern unsigned g_doa3_frames_presented;

enum { RT_SINGLES = 0, RT_TAG, RT_TIMEATTACK, RT_SURVIVAL, RT_SPARRING, RT_FREEPLAY };
enum { ST_OFF = -1, ST_IDLE = 0, ST_PICKED, ST_BACKING };

static int      s_stage;               /* ST_* */
static int      s_p2_done;             /* the Singles/Tag page was answered (or left to the player) */
static unsigned s_seen0, s_seen2;      /* frame of each page's last frame */
static int      s_start_port;          /* who pressed Start last (menus only) */
static uint32_t s_prev_held[4];
static unsigned s_told;
static unsigned s_title_frames;        /* rollback.240: frames in a row in game mode 0 */
static int      s_saw_title;           /* the Press Start screen (or attract) since the main menu */
static int      s_last_gm = -1;
static unsigned s_told_gm;

#define PAD(n)  (0x73C8D0u + (uint32_t)(n) * 0x2Cu)

static void say(const char *what, int a, int b)
{
    if (s_told++ < 200) {
        fprintf(stderr, "[SHORTCUT] frame %u: %s (%d, %d)\n", g_doa3_frames_presented, what, a, b);
        fflush(stderr);
    }
}

/* each presented frame (the present, before the frame's own work): who pressed Start, in the menus
 * and on the Press Start screen only (game mode 0 / 1: lockstep there, so
 * both games see the same presses) */
void menu_shortcut_frame(void)
{
    unsigned n;
    if (netboot_room() < 0) return;
    {   /* rollback.240: game mode 0 is the Press Start screen and the attract
         * (0x52E00); the menus are 1 (0x87D00), a mode its own. Quit after a
         * match goes straight to the Press Start screen, so the next main
         * menu is a new start, not a way back (Matt and Gultigargar, rb239:
         * the battle mode tried there reads 2 either way). */
        int gm = MEM8(0x5A2858u);
        if (gm != s_last_gm) {
            if (s_told_gm < 200) { s_told_gm++; fprintf(stderr, "[SHORTCUT] frame %u: game mode %d -> %d\n", g_doa3_frames_presented, s_last_gm, gm); fflush(stderr); }
            s_last_gm = gm;
        }
        s_title_frames = gm == 0 ? s_title_frames + 1 : 0;
        if (s_title_frames >= 30u) s_saw_title = 1;
    }
    if (MEM8(0x5A2858u) > 1u) return;
    for (n = 0; n < 4; n++) {
        uint32_t held = MEM32(PAD(n));
        if ((held & 0x10u) && !(s_prev_held[n] & 0x10u)) s_start_port = (int)n;
        s_prev_held[n] = held;
    }
}

/* the main menu item for the room. VS Tag: two players take Versus's
 * Tag; Tag Battle (item 3) is for four (rollback.236, Matt: a two-player
 * Tag Battle or a Team Battle is FREE PLAY) */
static int want_item(int room)
{
    switch (room) {
    case RT_SINGLES:    return 5;   /* Versus, Singles */
    case RT_TAG:        return netboot_room_players() == 4 ? 3 : 5;
    case RT_TIMEATTACK: return 1;
    case RT_SURVIVAL:   return 2;
    case RT_SPARRING:   return 6;
    default:            return -1;
    }
}

/* A press (A or B) for controller `port` for one page frame: set before the
 * page runs (its 0xD5110 reads the words), put back after. rollback.236:
 * the directions, A, B, Back and Start of every controller are taken out
 * for that frame, so a player's own presses cannot get in the way (Matt,
 * mashing Right while the Singles/Tag page came up: Right went to the
 * Singles/Tag toggle, which 0xD9390 tests before A, and the shortcut's A
 * was lost). */
#define PAD_MENU_BITS 0x33Fu   /* 0x1-0x8 directions, 0x10 Start, 0x20 Back, 0x100 A, 0x200 B */
static void press_begin(menu_press *p, int port, uint32_t bits)
{
    unsigned n;
    p->port = port & 3;
    for (n = 0; n < 4; n++) {
        p->held[n] = MEM32(PAD(n));
        p->pressed[n] = MEM32(PAD(n) + 8u);
        MEM32(PAD(n)) = p->held[n] & ~PAD_MENU_BITS;
        MEM32(PAD(n) + 8u) = p->pressed[n] & ~PAD_MENU_BITS;
    }
    MEM32(PAD(p->port)) |= bits;
    MEM32(PAD(p->port) + 8u) |= bits;
}
static void press_end(const menu_press *p)
{
    unsigned n;
    for (n = 0; n < 4; n++) { MEM32(PAD(n)) = p->held[n]; MEM32(PAD(n) + 8u) = p->pressed[n]; }
}

/* a page's frames come every frame while it is up: a gap means a new visit */
static int fresh(unsigned *seen)
{
    unsigned now = g_doa3_frames_presented;
    int f = *seen == 0 || now - *seen > 20u;
    *seen = now;
    return f;
}

/* rollback.236: each visit has one goal (pick, or B to go back), pressed
 * again on every frame the page still takes input (a press that did not
 * take leaves the page waiting), up to 120 frames */
enum { G_NONE = 0, G_PICK, G_BACK };
static int s_goal0, s_goal2;
static unsigned s_tries0, s_tries2;

/* page 0, the main menu: returns 1 with a press to undo after the page ran */
int menu_shortcut_page0(uint32_t obj, menu_press *out)
{
    int room = netboot_room(), item;
    out->port = -1;
    if (room < 0 || room == RT_FREEPLAY) return 0;
    if (fresh(&s_seen0)) {
        s_tries0 = 0;
        /* rollback.239: the battle mode (0x596A33) is 0 when the menu comes
         * from the Press Start screen (0x52E00 clears it), the mode's when
         * it comes back from the mode. Matt and Gultigargar: Quit after a
         * VS Tag match went straight to the Press Start screen, and the
         * next Start was taken for a way back (B) since the shortcut had
         * not seen the main menu in between. */
        if (s_stage == ST_PICKED && !s_saw_title) s_goal0 = G_BACK;   /* back from the mode */
        else { s_stage = ST_IDLE; s_goal0 = G_PICK; }                  /* from the Press Start screen (rollback.240: seen in game mode 0) */
        say(s_goal0 == G_BACK ? "main menu, back from the mode (game mode, Press Start screen seen)"
                              : "main menu, from the Press Start screen (game mode, Press Start screen seen)",
            MEM8(0x5A2858u), s_saw_title);
        s_saw_title = 0;
    }
    if (s_goal0 == G_NONE) return 0;
    if (MEM16(obj + 0xFAu) != 0 || MEM16(obj + 0xFCu) != 1 || MEM8(obj + 0x228u) != 0) return 0;
    if (++s_tries0 > 120u) {
        say(s_goal0 == G_BACK ? "the main menu stayed up after B; left to the player"
                              : "the main menu did not take the room's item; left to the player", 0, 0);
        s_goal0 = G_NONE; s_stage = ST_OFF;
        return 0;
    }
    if (s_goal0 == G_BACK) {
        press_begin(out, s_start_port, 0x220u);
        s_stage = ST_BACKING;
        if (s_tries0 == 1u) say("back on the main menu: B, to the Press Start screen (controller)", s_start_port, 0);
        return 1;
    }
    item = want_item(room);
    {
        unsigned c, n = MEM8(0x29CB1Cu);
        for (c = 0; c < n && c < 32u; c++)
            if ((int)MEM32(0x29CB20u + 12u * MEM8(0x9B76A4u + c)) == item) break;
        if (c >= n || c >= 32u) { say("the room's item is not on the main menu (item, items)", item, (int)n); s_goal0 = G_NONE; s_stage = ST_OFF; return 0; }
        MEM8(obj + 0x1DCu) = (uint8_t)c;
        press_begin(out, s_start_port, 0x100u);
        s_stage = ST_PICKED; s_p2_done = 0;
        if (s_tries0 == 1u) say("main menu: the room's item, A for the controller that pressed Start (item, controller)", item, s_start_port);
        else if (s_tries0 <= 4u) say("main menu: A again (try)", (int)s_tries0, 0);
    }
    return 1;
}

/* page 2, Singles / Tag (Time Attack, Survival, Versus, Sparring) */
int menu_shortcut_page2(uint32_t obj, menu_press *out)
{
    int room = netboot_room(), port, tag;
    out->port = -1;
    if (room < 0 || room == RT_FREEPLAY) return 0;
    if (fresh(&s_seen2)) {
        s_tries2 = 0;
        s_goal2 = s_stage != ST_PICKED ? G_NONE : s_p2_done ? G_BACK : G_PICK;
        if (s_goal2 == G_PICK && room == RT_SPARRING) {
            s_p2_done = 1; s_goal2 = G_NONE;
            say("Sparring: Singles or Tag is the player's choice", 0, 0);
        }
    }
    if (s_goal2 == G_NONE) return 0;
    if (MEM16(obj + 0x122u) != 0 || MEM16(obj + 0x124u) > 1u || MEM32(0xC590FCu) != 0) return 0;
    if (++s_tries2 > 120u) { say("the Singles/Tag page did not take the press; left to the player", s_goal2, 0); s_goal2 = G_NONE; return 0; }
    port = MEM32(obj + 0x1D8u) == 5u ? s_start_port : (int)MEM8(obj + 0x234u);
    if (port < 0 || port > 3) port = s_start_port;
    if (s_goal2 == G_BACK) {
        /* back here from the mode's select: B to the main menu, which then
         * goes on to the Press Start screen */
        press_begin(out, port, 0x220u);
        if (s_tries2 == 1u) say("back on the Singles/Tag page: B (controller)", port, 0);
        return 1;
    }
    tag = room == RT_TIMEATTACK || room == RT_SURVIVAL || room == RT_TAG;
    MEM8(obj + 0x1E5u) = (uint8_t)tag;
    press_begin(out, port, 0x100u);
    s_p2_done = 1;
    if (s_tries2 == 1u) say("Singles/Tag page: picked, A (tag, controller)", tag, port);
    else if (s_tries2 <= 4u) say("Singles/Tag page: A again (try)", (int)s_tries2, 0);
    return 1;
}

void menu_shortcut_end(const menu_press *p) { if (p->port >= 0) press_end(p); }
