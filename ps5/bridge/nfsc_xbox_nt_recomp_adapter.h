#ifndef NFSC_XBOX_NT_RECOMP_ADAPTER_H
#define NFSC_XBOX_NT_RECOMP_ADAPTER_H

#include "nfsc_xbox_nt_thunk.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Matches the Carbon recompiler's recomp_func_t = void (*)(void) without
 * importing its platform-specific register header into the portable bridge. */
typedef void (*nfsc_xbox_nt_recomp_fn)(void);

typedef struct nfsc_xbox_nt_recomp_context {
    nfsc_xbox_fs *fs;
    const nfsc_guest_memory_access_context *memory;
    const nfsc_xbox_nt_thunk_map *thunk_map;
    uint32_t *guest_esp;
    uint32_t *guest_eax;
} nfsc_xbox_nt_recomp_context;

/* Bind one live recompiler thread's register state before it executes guest
 * code. The context and all pointed-to objects must outlive the binding. */
int nfsc_xbox_nt_recomp_bind(nfsc_xbox_nt_recomp_context *context);
void nfsc_xbox_nt_recomp_unbind(void);

/* Drop-in logic for recomp_lookup_kernel: returns a void(void) thunk callback
 * only for supported synthetic file exports in the active thread context. */
nfsc_xbox_nt_recomp_fn nfsc_xbox_nt_recomp_lookup_kernel(uint32_t target);

#ifdef __cplusplus
}
#endif
#endif
