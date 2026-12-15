#ifndef DOA3_SAVE_COMPAT_H
#define DOA3_SAVE_COMPAT_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
int doa3_save_keys_init(const void *xbe_header, size_t size);
int doa3_save_accept_compatible(const void *save, size_t size);
int doa3_save_sync_enabled(void);
void doa3_save_sync_set_enabled(int on);
void doa3_save_sync_on_boot(void);
#ifdef __cplusplus
}
#endif
#endif
