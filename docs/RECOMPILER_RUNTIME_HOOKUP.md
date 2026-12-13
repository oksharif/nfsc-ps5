# Candidate Recompiler Runtime Hookup (Pinned Source Audit)

This document is the concrete integration recipe for the portable NT thunk callback. It is based on the pinned upstream runtime source:

- Repository: `antoxa2584x/nfsc-sw`
- Commit: `655ec76ccec0756a00ee017b099f89461f496f82`
- Runtime files inspected: `xboxrecomp/templates/runtime/recomp_types.h`, `xboxrecomp/src/kernel/kernel_bridge.c`, `xboxrecomp/src/kernel/xbox_memory_layout.c`, `xboxrecomp/templates/new-game/src/main.c`.

The PS5 port repository does not vendor that runtime. Apply the integration changes below in the Carbon recompiler/runtime build when that source is brought into the build; do not copy the upstream implementation into this repository.

**Source-identity warning:** the inspected pinned tree is not yet established as the Carbon game runtime. Its `src/main.c` identifies the game as **Need for Speed: Underground 2**, uses NFSU2-specific paths and entry-point constants, and the root CMake project is NFSU2-oriented. The `templates/runtime` and `templates/new-game` files may provide reusable generic recompiler contracts, but the NFSU2 title startup, game data paths, generated code, and entry point must not be treated as Carbon assets. This hookup is therefore a candidate integration recipe for shared runtime code—not proof that a Carbon-specific runtime has been found or connected.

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

If the title uses a non-identity ordinal remap, the captured map must be translated with the same remap before binding. Do not assume ordinal identity for Carbon. Verify the captured XBE table and any ordinal-remap table against the actual Carbon XBE before first boot.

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

- The callback consumes the return VA at the top of the guest stack exactly once. That works for `RECOMP_ICALL` (newly pushed return VA) and `RECOMP_ITAIL` (inherited current-frame return VA), provided the tail target's arguments retain the normal target-entry layout.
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
6. If a kernel thunk is reachable through `RECOMP_ITAIL`, verify the inherited return VA and argument layout using the actual generated Carbon call site; the same callback should consume that return VA once.

Until these checks run against the actual Carbon runtime build, this remains a documented integration recipe—not a claim that the upstream runtime is already connected.


## 7. Pinned-source audit: exact dispatcher and tail-call distinction

The pinned source confirms these implementation details:

- `recomp_func_t` is exactly `void (*)(void)` in `recomp_types.h`.
- `RECOMP_ICALL` tries manual lookup, generated lookup, then `recomp_lookup_kernel`; it calls the resolved function through `RECOMP_ABI_CALL`.
- `RECOMP_ITAIL` also tries the same three lookups and calls through `RECOMP_ABI_CALL`, but its documented guest contract is a tail jump: it does not push a new return VA and reuses the current frame's return VA.
- `g_esp` and `g_eax` are declared `RECOMP_TLS`, so the adapter must bind the live variables on each guest-execution host thread. The upstream kernel dispatcher also stores its selected slot in `RECOMP_TLS g_kernel_dispatch_slot`.
- `recomp_lookup_kernel` is implemented in `xboxrecomp/src/kernel/kernel_bridge.c`. Its existing fallback sets the thread-local dispatch slot and returns `kernel_thunk_dispatch`.
- `xbox_kernel_get_thunk_address` is implemented beside the bridge initializer in `kernel_bridge.c`; `xbox_MemoryLayoutInit` parses the XBE's `KernelImageThunkAddress` and calls `xbox_kernel_set_thunk_address`.
- The runtime's `xbox_kernel` static library is assembled from `src/kernel/CMakeLists.txt`, which includes `kernel_bridge.c`. The adapter must be linked into the final title executable (or into a library linked by it); merely adding it to this PS5 repository's independent bridge target does not make the upstream runtime call it.

### Correct interpretation of RECOMP_ITAIL

A tail jump does **not** mean the guest stack has no return address. It means there is no *new* return address: the current frame's existing return VA is already at the top of the guest stack when the tail target begins. A kernel thunk still has to implement the target's return behavior and argument contract.

The pinned macro confirms that the ordinary callback's stack action is also the correct action for a kernel tail target: the existing return VA is already at `g_esp`, and the target must consume it once before reading argument zero. Thus a separate tail callback or lookup API is not inherently required. The existing adapter increments `g_esp` by four exactly once and then dispatches arguments from the new stack top, which matches both entry shapes **provided the tail caller has preserved the normal target-entry stack layout**.

The bridge test now exercises both shapes: an ordinary call with a newly pushed return VA, and a tail-style entry with an inherited return VA. Both use the same callback and assert one four-byte ESP advance plus NTSTATUS in EAX. This is a bridge-contract test, not yet a test invoking the upstream `RECOMP_ITAIL` macro itself. The remaining runtime-level test must compile the pinned macro and confirm its generated caller frame supplies the expected inherited return VA and argument layout.

### Concrete integration locations

1. In `kernel_bridge.c::recomp_lookup_kernel`, call `nfsc_xbox_nt_recomp_lookup_kernel(xbox_va)` first; return its callback only when it recognizes a supported file ordinal. Keep the existing range/slot fallback unchanged for all other kernel exports.
2. Keep the upstream `g_kernel_dispatch_slot` logic intact. It remains required by the original kernel dispatcher and is already thread-local.
3. In the title startup file, capture the thunk map after `xbox_MemoryLayoutInit` and `xbox_kernel_init`, and before `xbox_kernel_bridge_init`. The memory-layout parser has already populated the actual table base/count at that point.
4. Bind the adapter after each guest thread's register state is initialized and before it enters recompiled code. Unbind only when that guest thread exits.
5. Link `nfsc_xbox_guest_bridge` (or its object sources) into the title executable that contains the recompiled code and `xbox_kernel`. Verify the final link map contains `nfsc_xbox_nt_recomp_lookup_kernel` and its callback implementation.

### Remaining proof before calling this connected

- A real Carbon runtime build must compile and link the hook; current PS5 CI only builds the independent bridge and native scaffold.
- Add a small runtime-level test that invokes the actual `RECOMP_ICALL` macro for a supported file thunk and an unrelated ordinal, proving adapter selection and original fallback.
- Add a runtime-level `RECOMP_ITAIL` test that starts with an existing guest return VA and checks the exact lifted tail-call stack behavior.
- Add a second guest host thread test using distinct `g_esp`/`g_eax` TLS state.
- Confirm that the XBE's thunk table has no ordinal remapping that the current immutable map does not model.

Until those tests run against the pinned runtime integrated into the Carbon title build, this remains a source-audited integration plan, not an integrated runtime.
