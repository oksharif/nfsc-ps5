/*
 * NFSC native PS5 process entry shim.
 *
 * The startup sequence is based on the documented SysV-style PS5 homebrew
 * loader convention used by the MIT-licensed reUndr2-ps5 reference. This file
 * is an independently written minimal bootstrap; it contains no game code.
 *
 * It is currently compiled as an object only. The final ELF/SELF link recipe
 * is intentionally not enabled until the matching native runtime, import
 * stubs, SDK modules and signing toolchain have been validated.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <xmmintrin.h>

typedef void (*nfsc_init_fn)(void);
typedef int (*nfsc_main_fn)(int, char **);

extern void _init_env(void *);
extern nfsc_init_fn __init_array_start[];
extern nfsc_init_fn __init_array_end[];
extern nfsc_init_fn __fini_array_start[];
extern nfsc_init_fn __fini_array_end[];
extern int main(int, char **);

void _init(void)
{
    for (nfsc_init_fn *p = __init_array_start; p < __init_array_end; ++p)
        (*p)();
}

void _fini(void)
{
    for (nfsc_init_fn *p = __fini_array_end; p > __init_array_start;)
        (*--p)();
}

__attribute__((noreturn))
void _start(void *arguments, nfsc_init_fn teardown)
{
    _mm_setcsr(0x1f80);
    __asm__ volatile("fninit");
    _init_env(arguments);
    if (teardown)
        atexit(teardown);
    atexit(_fini);
    _init();
    exit(main(*(int *)arguments, (char **)((uint8_t *)arguments + 8)));
}
