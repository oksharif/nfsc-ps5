#include "nfsc_runtime_platform.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int mem_read(void *c, uint32_t a, void *d, size_t n)
{ (void)c; (void)a; (void)d; (void)n; return 0; }
static int mem_write(void *c, uint32_t a, const void *s, size_t n)
{ (void)c; (void)a; (void)s; (void)n; return 0; }
static int mem_validate(void *c, uint32_t a, size_t n, uint32_t p)
{ (void)c; (void)a; (void)n; (void)p; return 1; }
static int thread_create(void *c, void *(*e)(void *), void *a, uint64_t *id)
{ (void)c; (void)e; (void)a; *id=1; return 0; }
static int thread_join(void *c, uint64_t id, void **r)
{ (void)c; (void)id; (void)r; return 0; }
static uint64_t thread_id(void *c) { (void)c; return 1; }
static void thread_yield(void *c) { (void)c; }
static uint64_t clock_now(void *c) { (void)c; return 1; }
static int clock_sleep(void *c, uint64_t n) { (void)c; (void)n; return 0; }

static nfsc_runtime_platform valid_platform(void)
{
    nfsc_runtime_platform p;
    memset(&p, 0, sizeof(p));
    p.abi_version = NFSC_RUNTIME_PLATFORM_ABI_VERSION;
    p.struct_size = sizeof(p);
    p.capabilities = NFSC_RUNTIME_CAP_GUEST_MEMORY |
                     NFSC_RUNTIME_CAP_THREADS |
                     NFSC_RUNTIME_CAP_CLOCK;
    p.memory.read=mem_read; p.memory.write=mem_write;
    p.memory.validate=mem_validate;
    p.threads.create=thread_create; p.threads.join=thread_join;
    p.threads.current_id=thread_id; p.threads.yield=thread_yield;
    p.clock.monotonic_ns=clock_now; p.clock.sleep_ns=clock_sleep;
    return p;
}

int main(void)
{
    nfsc_runtime_platform p=valid_platform();
    nfsc_runtime_instance instance;
    const uint64_t required=NFSC_RUNTIME_CAP_GUEST_MEMORY |
                            NFSC_RUNTIME_CAP_THREADS |
                            NFSC_RUNTIME_CAP_CLOCK;

    memset(&instance, 0xA5, sizeof(instance));
    assert(nfsc_runtime_platform_validate(&p, required));
    assert(!nfsc_runtime_platform_validate(&p,
        required | NFSC_RUNTIME_CAP_WAIT_OBJECTS));
    assert(nfsc_runtime_instance_init(&instance, &p, required));
    assert(instance.initialized);
    assert(instance.platform == &p);
    assert((instance.validated_capabilities & required) == required);

    p.abi_version++;
    assert(!nfsc_runtime_platform_validate(&p, required));
    assert(!nfsc_runtime_instance_init(&instance, &p, required));
    p.abi_version=NFSC_RUNTIME_PLATFORM_ABI_VERSION;
    p.capabilities |= NFSC_RUNTIME_CAP_WAIT_OBJECTS;
    assert(!nfsc_runtime_platform_validate(&p, required));

    nfsc_runtime_instance_shutdown(&instance);
    assert(!instance.initialized);
    assert(instance.platform == 0);
    assert(instance.validated_capabilities == 0);
    puts("runtime platform contract tests passed");
    return 0;
}
