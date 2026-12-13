#ifndef NFSC_RECOMP_RUNTIME_H
#define NFSC_RECOMP_RUNTIME_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Game-agnostic view of the two guest registers needed by kernel thunk
 * dispatch. The generated Carbon register globals are bound at the game
 * boundary; this module deliberately does not include Carbon or NFSU2 headers. */
typedef struct nfsc_recomp_guest_registers {
    uint32_t *eax;
    uint32_t *esp;
} nfsc_recomp_guest_registers;

int nfsc_recomp_register_thread_bind(
    const nfsc_recomp_guest_registers *registers);
void nfsc_recomp_register_thread_unbind(void);
const nfsc_recomp_guest_registers *nfsc_recomp_register_thread_current(void);

/* Matches the generic static-recompiler callback ABI: void (*)(void). */
typedef void (*nfsc_recomp_function)(void);
typedef nfsc_recomp_function (*nfsc_recomp_kernel_lookup_fn)(
    void *context, uint32_t guest_target);

typedef struct nfsc_recomp_kernel_dispatch {
    nfsc_recomp_kernel_lookup_fn platform_lookup;
    nfsc_recomp_kernel_lookup_fn upstream_fallback;
    void *context;
} nfsc_recomp_kernel_dispatch;

/* Platform hooks get first refusal. The original runtime resolver remains the
 * fallback for exports not implemented by a platform adapter. */
nfsc_recomp_function nfsc_recomp_lookup_kernel(
    const nfsc_recomp_kernel_dispatch *dispatch, uint32_t guest_target);

#ifdef __cplusplus
}
#endif
#endif
