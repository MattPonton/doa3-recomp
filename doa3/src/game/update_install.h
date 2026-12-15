/**
 * In-game updater (2.1.0.86). When the update check (update_check.h) finds a
 * newer release, the player can download and install it from the Escape
 * menu's Game tab:
 *
 *  1. The release's archive for this platform is downloaded into the Update
 *     folder next to the exe (in the background, with progress; cancelable).
 *  2. It must match the SHA-256 digest GitHub publishes for it. On Windows
 *     the new DOA3.exe must also carry a valid code signature, and when this
 *     exe is signed, by the same publisher.
 *  3. The files are unpacked into Update\new and Update\ready.txt records
 *     them. They replace the running files when the game is closed (the
 *     Quit row, the window's close button), or at once with "Restart and
 *     update", which then starts the new version. The replaced files are
 *     kept as <name>.old until the next start deletes them.
 *
 * Never during an online session; not when the exe's folder is not writable.
 */
#ifndef DOA3_UPDATE_INSTALL_H
#define DOA3_UPDATE_INSTALL_H
#ifdef __cplusplus
extern "C" {
#endif

enum {
    UPDATE_INSTALL_IDLE = 0,
    UPDATE_INSTALL_DOWNLOADING = 1,
    UPDATE_INSTALL_VERIFYING = 2,   /* checking, unpacking */
    UPDATE_INSTALL_READY = 3,       /* installs at quit, or "Restart and update" */
    UPDATE_INSTALL_FAILED = 4       /* update_install_message() says why */
};

/* main(), first thing: after a restart into a new version, waits for the old
 * processes to end; then deletes the files an update replaced (*.old). */
void update_install_boot(void);
/* main(): an update downloaded earlier and not yet installed is READY again */
void update_install_init(void);

int  update_install_state(void);
const char *update_install_message(void);   /* why it failed, or "" */
const char *update_install_version(void);   /* tag of the update being installed */
void update_install_progress(unsigned long long *done, unsigned long long *total);
/* Non-zero when "Download and install" can start; else *why says why not */
int  update_install_can_start(const char **why);
void update_install_start(void);
void update_install_cancel(void);
/* "Restart and update": the quit that follows also starts the new version
 * (the caller closes the window) */
void update_install_request_restart(void);
/* The quit paths, after netplay_shutdown and before ExitProcess: installs a
 * READY update (and starts it if asked). */
void update_install_on_quit(void);

#ifdef __cplusplus
}
#endif
#endif
