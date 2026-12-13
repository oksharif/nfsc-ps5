#include "nfsc_guest_memory_access.h"

#include <string.h>

static nfsc_guest_memory_access_result copy_guest(
    const nfsc_guest_memory_access_context *memory, uint32_t guest_address,
    void *host_destination, const void *host_source, size_t length,
    nfsc_guest_memory_access access)
{
    uint64_t end;
    size_t copied = 0;

    if (!memory || !memory->ops.resolve ||
        (access == NFSC_GUEST_ACCESS_READ && !host_destination && length) ||
        (access == NFSC_GUEST_ACCESS_WRITE && !host_source && length))
        return NFSC_GUEST_ACCESS_INVALID_ARGUMENT;
    if (length == 0)
        return NFSC_GUEST_ACCESS_OK;
    if ((uint64_t)length > UINT64_MAX - (uint64_t)guest_address)
        return NFSC_GUEST_ACCESS_ADDRESS_OVERFLOW;
    end = (uint64_t)guest_address + (uint64_t)length;
    if (end > (uint64_t)UINT32_MAX + 1u)
        return NFSC_GUEST_ACCESS_ADDRESS_OVERFLOW;

    while (copied < length) {
        uint64_t current64 = (uint64_t)guest_address + copied;
        size_t remaining = length - copied;
        size_t contiguous = 0;
        void *mapped = NULL;

        if (current64 > UINT32_MAX)
            return NFSC_GUEST_ACCESS_ADDRESS_OVERFLOW;
        if (!memory->ops.resolve(memory->resolver_context,
                (uint32_t)current64, remaining, access, &mapped,
                &contiguous))
            return NFSC_GUEST_ACCESS_UNMAPPED;
        if (!mapped || contiguous == 0 || contiguous > remaining)
            return NFSC_GUEST_ACCESS_BAD_RESOLVER;

        if (access == NFSC_GUEST_ACCESS_READ)
            memcpy((unsigned char *)host_destination + copied, mapped,
                   contiguous);
        else
            memcpy(mapped, (const unsigned char *)host_source + copied,
                   contiguous);
        copied += contiguous;
    }
    return NFSC_GUEST_ACCESS_OK;
}

int nfsc_guest_memory_access_init(
    nfsc_guest_memory_access_context *memory,
    const nfsc_guest_memory_access_ops *ops, void *resolver_context)
{
    if (!memory || !ops || !ops->resolve)
        return 0;
    memory->ops = *ops;
    memory->resolver_context = resolver_context;
    return 1;
}

nfsc_guest_memory_access_result nfsc_guest_memory_copy_from(
    const nfsc_guest_memory_access_context *memory, void *host_destination,
    uint32_t guest_source, size_t length)
{
    return copy_guest(memory, guest_source, host_destination, NULL, length,
                      NFSC_GUEST_ACCESS_READ);
}

nfsc_guest_memory_access_result nfsc_guest_memory_copy_to(
    const nfsc_guest_memory_access_context *memory, uint32_t guest_destination,
    const void *host_source, size_t length)
{
    return copy_guest(memory, guest_destination, NULL, host_source, length,
                      NFSC_GUEST_ACCESS_WRITE);
}
