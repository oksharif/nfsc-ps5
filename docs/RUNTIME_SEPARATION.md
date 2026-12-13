# Recompiler Runtime Separation

Review date: 2026-12-13

## Purpose

This repository must not treat the NFSU2 PS5 port as a drop-in Carbon runtime.
The pinned Carbon source tree contains inherited NFSU2 build identifiers and
host assumptions; the PS5 reference contains title-specific boot, paths, input,
and package code. Only the architectural pattern is reusable.

This change introduces a small, title-neutral runtime boundary in
`ps5/runtime/`. It is not a vendored copy of either upstream runtime and does
not claim that the Carbon runtime has been linked or executed.

## Layer ownership

| Layer | Owns | Must not own |
|---|---|---|
| Recompiler runtime contract | Per-host-thread guest register binding; generic kernel lookup precedence and fallback | Game title IDs, XBE paths, save roots, renderer, controller mappings |
| Carbon compatibility | Carbon XBE/generated-code identity, Xbox NT file semantics, Carbon manual overrides and import map | PS5 SDK calls and NFSU2 paths/constants |
| PS5 host | Guest-memory mapping, filesystem backend, input/audio/presentation device services | Carbon game globals or generated function tables |
| Native app/package | PS5 entry point, native linking and eventual package staging | Xbox kernel semantics or title-specific filesystem policy |

## Implemented portable contract

- `nfsc_recomp_guest_registers` carries pointers to the active thread's guest
  EAX and ESP values. Binding is thread-local; unbind clears the active view.
- `nfsc_recomp_kernel_dispatch` gives a platform adapter first refusal and
  calls the original/upstream resolver when the adapter returns null.
- The callback ABI remains `void (*)(void)`, matching the inspected
  `recomp_func_t` contract without importing upstream runtime headers.
- Host tests cover binding validation, register pointer identity, mutation
  through the bound view, platform-hook precedence and fallback behavior.

## Carbon integration seam

At the pinned Carbon revision
`655ec76ccec0756a00ee017b099f89461f496f82`, the upstream runtime declares
thread-local guest registers and a `void (*)(void)` kernel callback. Its
runtime initialization currently combines XBE layout setup, kernel setup,
game-directory initialization, kernel bridge setup, guest stack setup and
entry-point dispatch in the template main. The PS5 port must split these
responsibilities rather than importing that template main.

The intended Carbon-side composition is:

1. Initialize the platform guest-memory backend and map the Carbon XBE layout.
2. Initialize title-neutral Xbox runtime services.
3. Capture the original Xbox kernel thunk table before the upstream bridge
   rewrites its guest entries to synthetic thunk VAs.
4. Bind the current host thread's actual Carbon EAX/ESP TLS addresses through
   `nfsc_recomp_register_thread_bind`.
5. Resolve kernel calls with `nfsc_recomp_lookup_kernel`: the Carbon/PS5
   adapter first, original Carbon runtime resolver second.
6. Unbind at guest-thread exit and release the context only after all guest
   workers have stopped.

The actual hook point and source overlay still need to be applied to the pinned
Carbon runtime checkout. This repository currently contains only the contract
and its host tests.

## Explicit non-goals / open work

- No NFSU2 game code, title IDs, game data, save-path constants or generated
  C is imported by this module.
- No Carbon generated C or local XBE is included.
- No `RECOMP_ITAIL` adapter is implemented here. Tail calls must be audited
  separately because their return-address/stack contract differs from ordinary
  indirect calls; do not assume the normal thunk callback is valid for both.
- No full runtime connection, game boot, PS5 native executable, SELF/FSELF or
  PKG is produced by this change.
- GPU, audio, input, USB, threading, timers and object-manager services remain
  separate porting tasks.
