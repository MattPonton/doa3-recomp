/*
 * window_host.h - one game window across restarts (rollback.449).
 *
 * The first DOA3.exe a player starts becomes the host: it owns the window
 * (what Discord and OBS capture) and runs the game as a child process that
 * draws into it (--child-of=<window>). A netplay / replay / version restart
 * hands its command line to the host, which starts the next game process in
 * the same window. DOA3_SINGLE_WINDOW=0 turns the host off (each process its
 * own window, as before).
 */
#ifndef DOA3_WINDOW_HOST_H
#define DOA3_WINDOW_HOST_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* main(), first thing: 0 when this process runs the game (a child, or the
 * host turned off); else it was the host, which has ended, and *code is the
 * game's exit code (rollback.459: any exit code; a crash's is negative as an
 * int, and -1 used to mean "run the game here"). */
int doa3_host_main(int *code);
/* The host's window when this game runs inside one, else NULL. */
HWND doa3_host_window(void);
/* Start a new game process with this command line (exe path first): handed
 * to the host when there is one, else CreateProcessW. 1 when started. */
int doa3_spawn_game(wchar_t *cmdline);
/* The top-level window of h (the host's for a child window). */
HWND doa3_window_root(HWND h);
/* Whether the game window (its host) is the foreground window. */
int doa3_window_foreground(HWND h);

#define DOA3_HOST_MSG_CHILD   (WM_APP + 0x31)   /* child -> host: wParam = its window */
#define DOA3_HOST_MSG_WINMODE (WM_APP + 0x32)   /* child -> host: wParam = mode | aspect << 8, lParam = monitor */

#ifdef __cplusplus
}
#endif

#endif
