#include "nfsc_runtime_platform.h"

#include <string.h>

static int has_memory(const nfsc_runtime_memory_ops *ops)
{
    return ops->read && ops->write && ops->validate;
}
static int has_threads(const nfsc_runtime_thread_ops *ops)
{
    return ops->create && ops->join && ops->current_id && ops->yield;
}
static int has_clock(const nfsc_runtime_clock_ops *ops)
{
    return ops->monotonic_ns && ops->sleep_ns;
}
static int has_waits(const nfsc_runtime_wait_ops *ops)
{
    return ops->create_event && ops->set_event && ops->reset_event &&
           ops->wait && ops->close;
}

int nfsc_runtime_platform_validate(const nfsc_runtime_platform *platform,
                                   uint64_t required)
{
    uint64_t available = 0;

    if (!platform ||
        platform->abi_version != NFSC_RUNTIME_PLATFORM_ABI_VERSION ||
        platform->struct_size < sizeof(*platform))
        return 0;

    if (has_memory(&platform->memory))
        available |= NFSC_RUNTIME_CAP_GUEST_MEMORY;
    if (has_threads(&platform->threads))
        available |= NFSC_RUNTIME_CAP_THREADS;
    if (has_clock(&platform->clock))
        available |= NFSC_RUNTIME_CAP_CLOCK;
    if (has_waits(&platform->waits))
        available |= NFSC_RUNTIME_CAP_WAIT_OBJECTS;

    /* Do not trust advertised bits unless the corresponding vtable is whole. */
    if ((platform->capabilities & available) != platform->capabilities)
        return 0;
    return (available & required) == required;
}

int nfsc_runtime_instance_init(nfsc_runtime_instance *instance,
                               const nfsc_runtime_platform *platform,
                               uint64_t required)
{
    if (!instance || !nfsc_runtime_platform_validate(platform, required))
        return 0;

    memset(instance, 0, sizeof(*instance));
    instance->platform = platform;
    instance->validated_capabilities = platform->capabilities;
    instance->initialized = 1;
    return 1;
}

void nfsc_runtime_instance_shutdown(nfsc_runtime_instance *instance)
{
    if (!instance)
        return;
    instance->platform = 0;
    instance->validated_capabilities = 0;
    instance->initialized = 0;
}
