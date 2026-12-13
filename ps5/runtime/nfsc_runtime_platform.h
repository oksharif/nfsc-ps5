#ifndef NFSC_RUNTIME_PLATFORM_H
#define NFSC_RUNTIME_PLATFORM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NFSC_RUNTIME_PLATFORM_ABI_VERSION 1u

typedef enum nfsc_runtime_capability {
    NFSC_RUNTIME_CAP_GUEST_MEMORY = UINT64_C(1) << 0,
    NFSC_RUNTIME_CAP_THREADS      = UINT64_C(1) << 1,
    NFSC_RUNTIME_CAP_CLOCK        = UINT64_C(1) << 2,
    NFSC_RUNTIME_CAP_WAIT_OBJECTS = UINT64_C(1) << 3
} nfsc_runtime_capability;

typedef struct nfsc_runtime_memory_ops {
    int (*read)(void *context, uint32_t guest_address, void *dst, size_t size);
    int (*write)(void *context, uint32_t guest_address,
                 const void *src, size_t size);
    int (*validate)(void *context, uint32_t guest_address, size_t size,
                    uint32_t access);
} nfsc_runtime_memory_ops;

typedef struct nfsc_runtime_thread_ops {
    int (*create)(void *context, void *(*entry)(void *), void *argument,
                  uint64_t *thread_id);
    int (*join)(void *context, uint64_t thread_id, void **result);
    uint64_t (*current_id)(void *context);
    void (*yield)(void *context);
} nfsc_runtime_thread_ops;

typedef struct nfsc_runtime_clock_ops {
    uint64_t (*monotonic_ns)(void *context);
    int (*sleep_ns)(void *context, uint64_t duration_ns);
} nfsc_runtime_clock_ops;

typedef struct nfsc_runtime_wait_ops {
    int (*create_event)(void *context, int manual_reset, int initial_state,
                        uint64_t *object_id);
    int (*set_event)(void *context, uint64_t object_id);
    int (*reset_event)(void *context, uint64_t object_id);
    int (*wait)(void *context, uint64_t object_id, uint64_t timeout_ns);
    int (*close)(void *context, uint64_t object_id);
} nfsc_runtime_wait_ops;

/* Versioned host boundary. The runtime owns no platform handles; their
 * lifetime remains with the provider until runtime shutdown completes. */
typedef struct nfsc_runtime_platform {
    uint32_t abi_version;
    uint32_t struct_size;
    uint64_t capabilities;
    void *context;
    nfsc_runtime_memory_ops memory;
    nfsc_runtime_thread_ops threads;
    nfsc_runtime_clock_ops clock;
    nfsc_runtime_wait_ops waits;
} nfsc_runtime_platform;

typedef struct nfsc_runtime_instance {
    const nfsc_runtime_platform *platform;
    uint64_t validated_capabilities;
    int initialized;
} nfsc_runtime_instance;

/* Required for any guest execution: guest memory, threads and monotonic time.
 * Wait objects are optional until the Carbon import audit proves they are used. */
int nfsc_runtime_platform_validate(const nfsc_runtime_platform *platform,
                                   uint64_t required_capabilities);
int nfsc_runtime_instance_init(nfsc_runtime_instance *instance,
                               const nfsc_runtime_platform *platform,
                               uint64_t required_capabilities);
void nfsc_runtime_instance_shutdown(nfsc_runtime_instance *instance);

#ifdef __cplusplus
}
#endif
#endif
