#ifndef NFSC_GUEST_MEMORY_ACCESS_H
#define NFSC_GUEST_MEMORY_ACCESS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum nfsc_guest_memory_access {
    NFSC_GUEST_ACCESS_READ = 1,
    NFSC_GUEST_ACCESS_WRITE = 2
} nfsc_guest_memory_access;

/* The platform resolver validates guest mapping/protection and returns one
 * contiguous host span. It must not expose an unchecked guest pointer. */
typedef int (*nfsc_guest_memory_resolve_fn)(
    void *context, uint32_t guest_address, size_t requested,
    nfsc_guest_memory_access access, void **host_address,
    size_t *contiguous_size);

typedef struct nfsc_guest_memory_access_ops {
    nfsc_guest_memory_resolve_fn resolve;
} nfsc_guest_memory_access_ops;

typedef struct nfsc_guest_memory_access_context {
    nfsc_guest_memory_access_ops ops;
    void *resolver_context;
} nfsc_guest_memory_access_context;

typedef enum nfsc_guest_memory_access_result {
    NFSC_GUEST_ACCESS_OK = 0,
    NFSC_GUEST_ACCESS_INVALID_ARGUMENT,
    NFSC_GUEST_ACCESS_ADDRESS_OVERFLOW,
    NFSC_GUEST_ACCESS_UNMAPPED,
    NFSC_GUEST_ACCESS_BAD_RESOLVER
} nfsc_guest_memory_access_result;

int nfsc_guest_memory_access_init(
    nfsc_guest_memory_access_context *memory,
    const nfsc_guest_memory_access_ops *ops, void *resolver_context);

/* Copies are split at resolver-provided mapping boundaries. Address arithmetic
 * is checked in 64 bits; the resolver validates permissions on every span. */
nfsc_guest_memory_access_result nfsc_guest_memory_copy_from(
    const nfsc_guest_memory_access_context *memory, void *host_destination,
    uint32_t guest_source, size_t length);
nfsc_guest_memory_access_result nfsc_guest_memory_copy_to(
    const nfsc_guest_memory_access_context *memory, uint32_t guest_destination,
    const void *host_source, size_t length);

#ifdef __cplusplus
}
#endif
#endif
