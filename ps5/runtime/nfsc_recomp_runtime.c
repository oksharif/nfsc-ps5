#include "nfsc_recomp_runtime.h"

static _Thread_local nfsc_recomp_guest_registers g_guest_registers;
static _Thread_local int g_guest_registers_bound;

int nfsc_recomp_register_thread_bind(
    const nfsc_recomp_guest_registers *registers)
{
    if (!registers || !registers->eax || !registers->esp)
        return 0;

    g_guest_registers = *registers;
    g_guest_registers_bound = 1;
    return 1;
}

void nfsc_recomp_register_thread_unbind(void)
{
    g_guest_registers.eax = 0;
    g_guest_registers.esp = 0;
    g_guest_registers_bound = 0;
}

const nfsc_recomp_guest_registers *nfsc_recomp_register_thread_current(void)
{
    return g_guest_registers_bound ? &g_guest_registers : 0;
}

nfsc_recomp_function nfsc_recomp_lookup_kernel(
    const nfsc_recomp_kernel_dispatch *dispatch, uint32_t guest_target)
{
    nfsc_recomp_function function;

    if (!dispatch)
        return 0;

    if (dispatch->platform_lookup) {
        function = dispatch->platform_lookup(dispatch->context, guest_target);
        if (function)
            return function;
    }

    if (dispatch->upstream_fallback)
        return dispatch->upstream_fallback(dispatch->context, guest_target);

    return 0;
}
