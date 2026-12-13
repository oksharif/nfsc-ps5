# Carbon Recompiler Runtime Hookup (Pinned Runtime)

This document is the concrete integration recipe for the portable NT thunk callback. It is based on the pinned upstream runtime source:

- Repository: `antoxa2584x/nfsc-sw`
- Commit: `655ec76ccec0756a00ee017b099f89461f496f82`
- Runtime files inspected: `xboxrecomp/templates/runtime/recomp_types.h`, `xboxrecomp/src/kernel/kernel_bridge.c`, `xboxrecomp/src/kernel/xbox_memory_layout.c`, `xboxrecomp/templates/new-game/src/main.c`.

The PS5 port repository does not vendor that runtime. Apply the integration changes below in the Carbon recompiler/runtime build when that source is brought into the build; do not copy the upstream implementation into this repository.

## 1. Why the lookup fallback is the hook

The pinned `RECOMP_ICALL` resolves a target in this order:

1. `recomp_lookup_manual(xbox_va)`
2. `recomp_lookup(xbox_va)`
3. `recomp_lookup_kernel(xbox_va)`

The returned function type is `void (*)(void)`. The synthetic call has already pushed its guest return VA. The callback must pop that dword, read arguments from the resulting guest ESP, and publish the NTSTATUS through the thread-local guest EAX. This is implemented by `nfsc_xbox_nt_recomp_lookup_kernel` and its returned callback.

## 2. Capture the original thunk table before it is rewritten

The upstream startup sequence calls `xbox_MemoryLayoutInit()`, then `xbox_kernel_init()`, then `xbox_kernel_bridge_init()`. The latter rewrites ordinal entries in guest memory to synthetic addresses. Capture the ordinal map after memory layout has populated the thunk-table address/count, but before `xbox_kernel_bridge_init()` mutates the table.

Example in the title startup path:

```c
#include "nfsc_xbox_nt_recomp_adapter.h"

/* Persistent for the lifetime of the title runtime. */
static nfsc_xbox_nt_thunk_map g_nfsc_nt_thunks;

static int nfsc_capture_nt_thunks(
    const nfsc_guest_memory_access_context *guest_memory)
{
    uint32_t thunk_va = 0;
    uint32_t thunk_count = 0;

    xbox_kernel_get_thunk_address(&thunk_va, &thunk_count);
    return nfsc_xbox_nt_thunk_map_init(
        &g_nfsc_nt_thunks, guest_memory, thunk_va, thunk_count);
}

/* Required order:
 * xbox_MemoryLayoutInit();
 * xbox_kernel_init();
 * nfsc_capture_nt_thunks(&guest_memory);
 * xbox_kernel_bridge_init();
 */
```

The table must be captured from the loaded XBE's actual `KernelImageThunkAddress`, not a hard-coded address. The upstream memory-layout code parses this field and calls `xbox_kernel_set_thunk_address`; use `xbox_kernel_get_thunk_address` to retrieve the resolved values.

If the title uses a non-identity ordinal remap, the captured map must be translated with the same remap before binding. The current NFSC Carbon path is expected to use the XBE ordinal values directly; verify this against the supplied local XBE before first boot.

## 3. Add the NT dispatcher as the first kernel lookup

In the existing upstream `recomp_lookup_kernel(uint32_t xbox_va)`, add the NT adapter lookup before the existing general kernel-thunk fallback:

```c
#include "nfsc_xbox_nt_recomp_adapter.h"

recomp_func_t recomp_lookup_kernel(uint32_t xbox_va)
{
    nfsc_xbox_nt_recomp_fn nt_fn =
        nfsc_xbox_nt_recomp_lookup_kernel(xbox_va);

    if (nt_fn)
        return (recomp_func_t)nt_fn;

    /* Keep the original upstream lookup below this point. It continues
     * handling every non-file kernel export and unsupported ordinal. */
    if (xbox_va >= KERNEL_VA_BASE && xbox_va < KERNEL_VA_END) {
        int slot = (xbox_va - KERNEL_VA_BASE) / 4;
        if (slot >= 0 && slot < XBOX_KERNEL_THUNK_TABLE_SIZE) {
            g_kernel_dispatch_slot = slot;
            return kernel_thunk_dispatch;
        }
    }
    return NULL;
}
```

Do not replace the entire kernel bridge with the NT adapter. It currently implements only the listed synchronous file exports. Other kernel exports must continue through the existing lookup and dispatcher.

## 4. Bind live thread-local guest registers

The upstream runtime declares `g_esp` and `g_eax` as thread-local registers. Bind the adapter on every host thread that can execute recompiled guest code, after that thread's guest register state and memory context have been initialized, and before its first guest call:

```c
extern RECOMP_TLS uint32_t g_esp;
extern RECOMP_TLS uint32_t g_eax;

static void nfsc_bind_current_guest_thread(
    nfsc_xbox_nt_recomp_context *context,
    nfsc_xbox_fs *fs,
    const nfsc_guest_memory_access_context *guest_memory)
{
    context->fs = fs;
    context->memory = guest_memory;
    context->thunk_map = &g_nfsc_nt_thunks;
    context->guest_esp = &g_esp;
    context->guest_eax = &g_eax;

    if (!nfsc_xbox_nt_recomp_bind(context))
        abort();
}

/* Keep context storage alive until the guest thread stops. */
```

Call `nfsc_xbox_nt_recomp_unbind()` when that guest thread exits. Do not bind only the main thread if the runtime can execute guest code on worker threads. The adapter context, filesystem, memory resolver, and thunk map must outlive the binding.

## 5. Calling convention and limits

- This callback handles ordinary indirect calls that arrive through `RECOMP_ICALL`; it consumes the already-pushed guest return dword exactly once.
- Do not route `RECOMP_ITAIL` through this callback unchanged: a tail jump has no newly pushed return address. A separate tail-call adapter is required if Carbon uses a kernel thunk as an indirect tail target.
- Caller-side argument cleanup remains the generated guest code's responsibility, matching the pinned runtime's kernel bridge contract.
- The adapter writes the NTSTATUS to guest EAX; it does not return a host C status value.
- Supported NT file exports are limited to the ordinal list in `nfsc_xbox_nt_dispatch.h`. Unknown ordinals fall through to the upstream kernel bridge.
- `NtReadFile` and `NtWriteFile` with event/APC arguments remain unsupported by this synchronous bridge.
- This hookup does not solve XBE recompilation, PS5 guest memory mapping, native import resolution, SELF/FSELF packaging, or console boot.

## 6. Required integration verification

Before treating the runtime as connected:

1. Build the Carbon runtime with the adapter sources linked into the same executable.
2. Assert that the raw thunk table is captured before `xbox_kernel_bridge_init()` rewrites it.
3. Assert that a known file ordinal resolves to the NFSC callback while an unrelated ordinal resolves to the original kernel dispatcher.
4. Invoke a known file thunk through the actual `RECOMP_ICALL` macro and verify guest ESP, EAX, and handle behavior.
5. Exercise a second guest thread to verify its register binding is independent.
6. Verify that a tail-call path is either absent for kernel thunks or has its own correct adapter.

Until these checks run against the actual Carbon runtime build, this remains a documented integration recipe—not a claim that the upstream runtime is already connected.
