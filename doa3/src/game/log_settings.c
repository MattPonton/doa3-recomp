#include <string.h>
/**
 * Log settings (see log_settings.h).
 */
#include <windows.h>
#include <stdio.h>

#include "log_settings.h"
#include "video_settings.h"
#include "../kernel/kernel.h"

static int g_enabled = 0;
static int g_own_stderr = 0;   /* stderr was a console or absent, so it is ours to route */

static void route_stderr(void)
{
    if (g_own_stderr) {
        /* rollback.200: a netplay game (restarted with --netboot) logs to
         * doa3_netplay_log.txt, so a replay or an offline run afterwards does
         * not write over the session's log (Matt) */
        const char *name = strstr(GetCommandLineA(), " --netboot ") ? "doa3_netplay_log.txt" : "doa3_log.txt";
#ifdef _WIN32
        freopen(g_enabled ? name : "NUL", "w", stderr);
#else
        if (!freopen(g_enabled ? name : "/dev/null", "w", stderr)) {}
#endif
        setvbuf(stderr, NULL, _IONBF, 0);
    }
    xbox_log_set_enabled(g_enabled);
}

void doa3_log_init(void)
{
    /* GetConsoleMode only succeeds on a console handle, so a redirected or
     * piped stderr is left exactly as the caller set it. Double-clicked debug
     * builds own a real console, and unbuffered console writes starve the
     * guest badly enough that boot never completes; release builds have no
     * stderr at all. Both get routed here. */
    HANDLE herr = GetStdHandle(STD_ERROR_HANDLE);
    DWORD cmode;
    g_own_stderr = herr == NULL || herr == INVALID_HANDLE_VALUE ||
                   GetConsoleMode(herr, &cmode);
    g_enabled = GetPrivateProfileIntA("General", "Logging", 0,
                                      doa3_settings_ini_path()) != 0;
    route_stderr();
}

int doa3_log_enabled(void) { return g_enabled; }

void doa3_log_set_enabled(int on)
{
    on = on ? 1 : 0;
    if (on == g_enabled) return;
    g_enabled = on;
    route_stderr();
}

int doa3_log_save(void)
{
    /* Logging: 0 = off, 1 = write doa3_log.txt and xbox_kernel.log. */
    return WritePrivateProfileStringA("General", "Logging", g_enabled ? "1" : "0",
                                      doa3_settings_ini_path());
}
