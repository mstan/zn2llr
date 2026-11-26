#ifndef SONYZN2_NVRAM_H
#define SONYZN2_NVRAM_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* UTF-8 native-save path. Missing file preserves the caller's erased bytes.
 * Malformed or unreadable existing files fail without altering those bytes. */
int zn2_nvram_load(const char *path, uint8_t *bytes, size_t size);
int zn2_nvram_save(const char *path, const uint8_t *bytes, size_t size);
#ifdef __cplusplus
}
#endif
#endif
