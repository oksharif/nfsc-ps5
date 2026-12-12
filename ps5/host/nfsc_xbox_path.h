#ifndef NFSC_XBOX_PATH_H
#define NFSC_XBOX_PATH_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Parse D:\\path or \\??\\D:\\path into drive + normalized relative path.
 * Return: 0 success, -1 invalid, -2 output too small. */
int nfsc_xbox_path_parse(const char *input, char *drive_out,
                         char *relative_out, size_t relative_capacity);
/* Audited retail mapping: C/D/Y -> game; T -> save/TitleData;
 * U -> save/UserData; Z -> save/Cache.
 * Device objects, partition images and dynamic symbolic links are not covered.
 * Return: 0 success, -1 invalid, -2 output too small, -3 unsupported drive. */
int nfsc_xbox_path_map(char drive, const char *relative,
                       const char *game_root, const char *save_root,
                       char *host_out, size_t host_capacity);
/* Map audited \\Device\\CdRom0 and Harddisk0 partition paths. */
int nfsc_xbox_device_path_map(const char *input,
                             const char *game_root, const char *save_root,
                             char *host_out, size_t host_capacity);
#ifdef __cplusplus
}
#endif
#endif
