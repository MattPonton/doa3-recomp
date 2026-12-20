/*
 * window_host.h - one game window across restarts (rollback.449).
 *
 * The first DOA3.exe a player starts becomes the host: it owns the window
 * (what Discord and OBS capture) and runs the game as a child process
 * (--child-of=<window>). When the host's D3D11 presenter is active, the host
 * owns the DXGI swap chain on the top-level window (so OBS Game Capture hooks
 * it directly and stays live across restarts) and the child renders into a
 * shared D3D11 texture on the same GPU adapter. A netplay / replay / version
 * restart hands its command line to the host, which starts the next game
 * process in the same window. DOA3_SINGLE_WINDOW=0 turns the host off (each
 * process its own window, as before).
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
/* Non-zero when the host owns the DXGI swap chain and presents the child's
 * shared D3D11 texture onto the top-level window (OBS Game Capture path). */
int doa3_host_presents(void);
/* Adapter LUID of the host's D3D11 device so the child creates its device on
 * the same GPU (required for cross-process shared textures on hybrid laptops). */
int doa3_host_adapter_luid(LUID *out_luid);
/* Hand a child-owned shared NT texture handle to the host for presentation.
 * The host duplicates and opens it; caller may close its local handle after. */
int doa3_host_register_surface(HANDLE shared_nt_handle, UINT width, UINT height);
/* Release the host's reference to the current shared texture (before resize
 * or teardown). */
void doa3_host_unregister_surface(void);
/* Signal the host presenter to copy & present the current shared texture and
 * wait until Present() is submitted (same-frame pacing, no extra buffered frame). */
int doa3_host_present_frame(void);
/* Show (1) or hide (0) the cursor on the host's top-level window thread. */
void doa3_host_set_cursor(int visible);
/* Enable (1) or disable (0) DragAcceptFiles on the host window (setup screen). */
void doa3_host_accept_files(int enable);
/* Start a new game process with this command line (exe path first): handed
 * to the host when there is one, else CreateProcessW. 1 when started. */
int doa3_spawn_game(wchar_t *cmdline);
/* 2.0.1.29 (Matt: a second file dialog opened behind the game window):
 * around a dialog the game opens (file pickers). The host's process owns
 * the foreground; Windows let the game take it once, at its start, so
 * begin asks the host to allow it again, and end gives it back to the
 * host's window. No-ops without a host. */
void doa3_host_dialog_begin(void);
void doa3_host_dialog_end(void);
/* The top-level window of h (the host's for a child window). */
HWND doa3_window_root(HWND h);
/* Whether the game window (its host) is the foreground window. */
int doa3_window_foreground(HWND h);

#define DOA3_HOST_MSG_CHILD     (WM_APP + 0x31) /* child -> host: wParam = its window */
#define DOA3_HOST_MSG_WINMODE   (WM_APP + 0x32) /* child -> host: wParam = mode | aspect << 8, lParam = monitor */
#define DOA3_HOST_MSG_CURSOR    (WM_APP + 0x33) /* child -> host: wParam = 1 show / 0 hide */
#define DOA3_HOST_MSG_DROPFILES (WM_APP + 0x34) /* child -> host: wParam = 1 accept / 0 ignore */
#define DOA3_HOST_MSG_ALLOWFG   (WM_APP + 0x35) /* child -> host: let the child take the foreground (sent) */

#define DOA3_HOST_COPYDATA_DROPFILE 0xD03A0003u /* host -> child: NUL-terminated wchar_t path */

#ifdef __cplusplus
}
#endif

#endif
