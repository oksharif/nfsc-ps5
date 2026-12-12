# PS5 Xbox RAM Mapping Design

## Scope

This document defines the next native-memory implementation boundary. It is based on the Carbon recompilation runtime's documented Xbox layout and a source audit of the public reUndr2 PS5 memory bridge. It is a design note, not evidence that the mapping has been implemented or run on a console.

## Xbox guest requirements

- Retail Xbox RAM is 64 MiB; the Carbon runtime models 28 additional mirror views.
- The primary view and every mirror must refer to the same backing bytes. A write through one view must be immediately visible through every other view at the same RAM offset.
- The guest-visible mirrored span is therefore 29 × RAM size. A RAM access crossing the end of one view must wrap to offset zero in the next view.
- Addresses in the mirror span are not free extended virtual memory. The guest VM query path must describe that interval as reserved, or an allocator that scans for free ranges can repeatedly select an unusable alias.
- Extended guest virtual memory above the mirrored span is a different allocator and must preserve explicit requested addresses.

## PS5 host constraints observed in public references

- The inspected reUndr2 PS5 memory bridge uses a 16 KiB host page and a shared backing object mapped at multiple views.
- Its mapping path requires fixed views to lie inside a reservation owned by the bridge; an unexpected placement is unmapped and rejected.
- The same source separates the MIT-licensed bridge from its PS5 Platform direct-memory dependency, which is GPL-3.0+. The dependency's shared-memory API must not be copied into this repository without a deliberate licensing decision.
- Public PayloadSDK documentation describes the SDK as work in progress and does not provide a stable, complete set of Sony-specific declarations. The observed libkernel mmap wrappers therefore need a firmware/runtime capability check before they become a required build dependency.

## Proposed implementation sequence

1. Keep the current portable resolver as the source of truth for guest address-to-RAM-offset calculations.
2. Add a host mapping lifecycle interface with these operations: reserve one contiguous span, create one RAM backing object, map a view of backing offset zero at each exact view address, unmap individual views while retaining the reservation, release the span, and destroy the backing object.
3. Build the full 29-view mapping transactionally. Do not publish the RAM base pointer until every required view is mapped. If any view fails, unmap the successful views in reverse order, release the reservation, and destroy the backing object.
4. Test write/read coherence between the primary view and first/last mirrors, wraparound at a view boundary, partial initialization rollback, repeated init/shutdown, and occupied-address refusal.
5. Only then add the PS5 backend. Prefer a documented or explicitly probed shared-backing facility; never replace failed aliases with independent allocations.
6. Resolve the 4 KiB guest versus 16 KiB host protection mismatch separately. Four guest pages share one host protection page. If guest protection differs within that group, direct host mprotect cannot represent it. The backend must either provide a proven enforcement mechanism or report the limitation; silently broadening permissions is not acceptable.

## Current implementation status

Implemented and host-tested:
- 4 KiB guest page-state tracking for extended reservations, commit, decommit, release, and query.
- A RAM mirror address resolver that reports physical offset, mirror index, and the contiguous segment before wraparound.

Not implemented:
- A shared backing object for RAM.
- Exact-address host reservation and 29 shared host views.
- PS5-specific memory calls, runtime capability probing, or console tests.
- Full Xbox query integration that reports mirror ranges as reserved.

The reUndr2 source is used only as a technical reference here. No source code from its PS5 bridge or GPL platform layer has been copied into this project.


## Portable mapping lifecycle contract

The repository now has nfsc_guest_ram_map.[ch], a host-neutral lifecycle manager. Its backend must reserve one contiguous span, create one backing object, map offset zero of that same object at every exact view address, unmap views while retaining the reservation, release the span, and destroy the backing object. Initialization is transactional: if a view fails, already-created views are removed in reverse order. If cleanup itself fails, ownership state is retained so shutdown can be retried.

The manager accepts the host page size as an explicit input and rejects RAM sizes that are not a multiple of it. This keeps host geometry out of the Xbox address resolver. The current test backend is deliberately fake: it validates call ordering, exact requested addresses, mirror count, rollback, and retryable cleanup. It does not create actual virtual aliases or prove PS5 kernel behavior.


## Follow-up: PS5 direct-memory backend research

A separate research note now records the measured PS5 direct-memory approach, candidate libkernel operations, licensing boundary, and required console verification: [PS5 Direct-Memory Backend Research](PS5_DIRECT_MEMORY_BACKEND.md). The evidence points toward one direct-memory backing allocation mapped at multiple fixed virtual addresses inside a reserved span. This remains a backend candidate only; no PS5 memory calls or console-tested aliases have been implemented in this repository.
