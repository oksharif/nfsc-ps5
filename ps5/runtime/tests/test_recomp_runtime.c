#include "nfsc_recomp_runtime.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static unsigned g_platform_calls;
static unsigned g_fallback_calls;
static uint32_t g_last_target;

static void platform_function(void) {}
static void fallback_function(void) {}

static nfsc_recomp_function platform_lookup(void *context, uint32_t target)
{
    (void)context;
    ++g_platform_calls;
    g_last_target = target;
    return target == 0xFE000010u ? platform_function : 0;
}

static nfsc_recomp_function upstream_lookup(void *context, uint32_t target)
{
    (void)context;
    ++g_fallback_calls;
    g_last_target = target;
    return target == 0xFE000014u ? fallback_function : 0;
}

static void test_thread_register_binding(void)
{
    uint32_t eax = 0x12345678u;
    uint32_t esp = 0x0012FFF0u;
    nfsc_recomp_guest_registers registers = { &eax, &esp };
    const nfsc_recomp_guest_registers *active;

    assert(nfsc_recomp_register_thread_current() == 0);
    assert(!nfsc_recomp_register_thread_bind(0));
    assert(!nfsc_recomp_register_thread_bind(
        &(nfsc_recomp_guest_registers){ &eax, 0 }));
    assert(nfsc_recomp_register_thread_bind(&registers));

    active = nfsc_recomp_register_thread_current();
    assert(active != 0);
    assert(active->eax == &eax);
    assert(active->esp == &esp);
    *active->eax = 0xAABBCCDDu;
    *active->esp += 4u;
    assert(eax == 0xAABBCCDDu);
    assert(esp == 0x0012FFF4u);

    nfsc_recomp_register_thread_unbind();
    assert(nfsc_recomp_register_thread_current() == 0);
}

static void test_platform_then_upstream_fallback(void)
{
    nfsc_recomp_kernel_dispatch dispatch = {
        platform_lookup, upstream_lookup, 0
    };

    g_platform_calls = 0;
    g_fallback_calls = 0;
    assert(nfsc_recomp_lookup_kernel(&dispatch, 0xFE000010u)
        == platform_function);
    assert(g_platform_calls == 1u);
    assert(g_fallback_calls == 0u);
    assert(g_last_target == 0xFE000010u);

    assert(nfsc_recomp_lookup_kernel(&dispatch, 0xFE000014u)
        == fallback_function);
    assert(g_platform_calls == 2u);
    assert(g_fallback_calls == 1u);
    assert(g_last_target == 0xFE000014u);

    assert(nfsc_recomp_lookup_kernel(&dispatch, 0xFE000018u) == 0);
    assert(g_platform_calls == 3u);
    assert(g_fallback_calls == 2u);
    assert(nfsc_recomp_lookup_kernel(0, 0xFE000010u) == 0);
}

int main(void)
{
    test_thread_register_binding();
    test_platform_then_upstream_fallback();
    puts("recomp runtime contract tests passed");
    return 0;
}
