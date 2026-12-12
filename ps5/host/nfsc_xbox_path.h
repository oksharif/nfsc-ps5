#ifndef NFSC_XBOX_PATH_H
#define NFSC_XBOX_PATH_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Parse an absolute Xbox DOS-style path (for example D:\\cars\\career.dat)
 * into a drive letter and a normalized relative path.
 *
 * This routine performs lexical validation only. It does not choose a PS5
 * mount point, access files, or claim that Xbox drive semantics are identical
 * to the host filesystem.
 *
 * Return values:
 *   0  success
 *  -1  invalid input/path
 *  -2  output buffer too small
 */
int nfsc_xbox_path_parse(const char *input,
                         char *drive_out,
                         char *relative_out,
                         size_t relative_capacity);

#ifdef __cplusplus
}
#endif

#endif
