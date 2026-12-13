#include "nfsc_xbox_nt_recomp_adapter.h"

#include <stdint.h>

static _Thread_local nfsc_xbox_nt_recomp_context *g_active_context;
static _Thread_local uint32_t g_pending_target;

static void nfsc_xbox_nt_recomp_thunk_call(void)
{
    nfsc_xbox_nt_recomp_context *context = g_active_context;
    nfsc_ntstatus status;

    if (!context || !context->guest_esp || !context->guest_eax)
        return;

    /* At either ordinary-call or tail-jump target entry, the guest return
     * VA is at [ESP]: CALL pushed it, while ITAIL reuses the current frame's
     * return VA. Consume that one dword exactly once before reading arg zero.
     * Caller-side argument cleanup remains the generated code's responsibility. */
    if (*context->guest_esp > UINT32_MAX - sizeof(uint32_t)) {
        *context->guest_eax = (uint32_t)NFSC_STATUS_INVALID_PARAMETER;
        return;
    }
    *context->guest_esp += (uint32_t)sizeof(uint32_t);

    status = nfsc_xbox_nt_dispatch_synthetic_thunk_auto(
        context->fs, context->memory, context->thunk_map,
        g_pending_target, *context->guest_esp);
    *context->guest_eax = (uint32_t)status;
}

int nfsc_xbox_nt_recomp_bind(nfsc_xbox_nt_recomp_context *context)
{
    if (!context || !context->fs || !context->memory ||
        !context->thunk_map || !context->guest_esp || !context->guest_eax)
        return 0;
    g_active_context = context;
    g_pending_target = 0;
    return 1;
}

void nfsc_xbox_nt_recomp_unbind(void)
{
    g_active_context = 0;
    g_pending_target = 0;
}

nfsc_xbox_nt_recomp_fn nfsc_xbox_nt_recomp_lookup_kernel(uint32_t target)
{
    size_t arg_count;

    if (!g_active_context ||
        !nfsc_xbox_nt_thunk_argument_count(g_active_context->thunk_map,
            target, &arg_count))
        return 0;

    (void)arg_count;
    g_pending_target = target;
    return nfsc_xbox_nt_recomp_thunk_call;
}
