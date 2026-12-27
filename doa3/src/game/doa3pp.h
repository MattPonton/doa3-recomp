/*
 * doa3pp.h - the DEAD OR ALIVE 3++ mod as a game version (rollback.437).
 *
 * 3++ is JAPAN 3.1 with its own Default.xbe and loadfile.afs. Its authors
 * release them on a disc image whose other files are 3.1's; GAME > DEAD OR
 * ALIVE 3++ installs the two into HDD\D_3PP (xbox_path_3pp_dir), and the
 * game reads everything else from HDD\D. Known releases are listed by the
 * size and FNV-1a 64 of both files.
 */
#ifndef DOA3_DOA3PP_H
#define DOA3_DOA3PP_H

#include <windows.h>
#include "xiso_extract.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The installed release's version ("1.49"), or NULL when D_3PP holds no
 * known release (files missing, or a size no release has). Reads the 4 MB
 * Default.xbe to tell releases apart; loadfile.afs by its size. */
const char *doa3pp_installed(void);
/* Install from a 3++ disc image (blocking: a worker thread; poll prog).
 * Refuses an image whose Default.xbe is not a known 3++ release, whose
 * other disc files do not match the installed 3.1 files, or when the 3.1
 * files are missing. Returns 1 on success; err explains a failure. */
int doa3pp_install(const WCHAR *image, XisoProgress *prog, char *err, size_t errlen);
/* Delete HDD\D\PP's 3++ files and the folder. */
int doa3pp_remove(char *err, size_t errlen);

/* Multi-region base installs (HDD\D\JP and HDD\D\EU, sharing the 23 common
 * disc files in HDD\D). */
int doa3_japan_installed(void);
int doa3_europe_installed(void);
int doa3_europe_runtime_supported(void);
int doa3_version_installed(int v);
int doa3_region_install(int v, const WCHAR *image, XisoProgress *prog, char *err, size_t errlen);
int doa3_region_remove(int v, char *err, size_t errlen);

/* rollback.441: the game version to run. DOA3_VERSION_* by name: "japan"
 * (also "3.1", "jpn"), "pal" (also "europe", "eur", "3.2"), "plus" (also "3++").
 * --version=<name> on the command line overrides the GAME menu's setting
 * ([Game] Version in doa3_settings.ini) for that run. */
enum { DOA3_VERSION_JAPAN = 0, DOA3_VERSION_PAL = 1, DOA3_VERSION_PLUS = 2 };
extern int g_doa3_plus;                /* 1 while DEAD OR ALIVE 3++ runs */
int doa3_version_parse(const char *name);   /* -1: unknown */
const char *doa3_version_name(int v);       /* "japan" / "pal" / "plus" */
const char *doa3_version_title(int v);      /* "DEAD OR ALIVE 3 (JAPAN)" ... */
int doa3_version_running(void);
int doa3_version_home(void);                /* rollback.445: the version started with (--home-version) */
int doa3_version_forced(void);              /* 1: --version set it */
int doa3_version_setting(void);
void doa3_version_set_setting(int v);
/* main(), before the xbe loads: picks the version (falling back to JAPAN
 * with a message when the chosen one is not installed), points the file
 * layer at its folder and saves, and returns the xbe to load. */
const char *doa3_version_boot(void);

#ifdef __cplusplus
}
#endif

#endif
