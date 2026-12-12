/*
 * Read-only PS5 runtime capability probe.
 *
 * Uses only libc/POSIX interfaces declared by the pinned public PayloadSDK.
 * It deliberately does not call undocumented kernel exports or alter memory.
 */
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/utsname.h>

#ifndef NFSC_PAYLOAD_SDK_COMMIT
#define NFSC_PAYLOAD_SDK_COMMIT "unknown"
#endif

#ifndef NFSC_BUILD_TARGET_FIRMWARE
#define NFSC_BUILD_TARGET_FIRMWARE "13.60"
#endif

int main(void)
{
    struct utsname system_info;
    long page_size = -1;
    int uname_status;

    puts("NFSC PS5 capability probe");
    puts("--------------------------");
    printf("build_target_firmware=%s\n", NFSC_BUILD_TARGET_FIRMWARE);
    printf("payload_sdk_commit=%s\n", NFSC_PAYLOAD_SDK_COMMIT);
    printf("pointer_size_bytes=%zu\n", sizeof(void *));
    printf("uintptr_size_bytes=%zu\n", sizeof(uintptr_t));
    printf("size_t_bytes=%zu\n", sizeof(size_t));

#ifdef _SC_PAGESIZE
    page_size = sysconf(_SC_PAGESIZE);
    printf("sysconf_page_size_bytes=%ld\n", page_size);
#else
    puts("sysconf_page_size_bytes=unavailable_at_compile_time");
#endif

    uname_status = uname(&system_info);
    printf("uname_status=%d\n", uname_status);
    if (uname_status == 0) {
        printf("os_name=%s\n", system_info.sysname);
        printf("os_release=%s\n", system_info.release);
        printf("os_version=%s\n", system_info.version);
        printf("machine=%s\n", system_info.machine);
    } else {
        puts("uname_fields=unavailable");
    }

    puts("firmware_exact_version=not_reported_by_portable_probe");
    puts("direct_memory_api=not_probed");
    puts("shared_alias_coherence=not_probed");
    puts("note=uname release is not treated as an exact PS5 firmware identifier");
    puts("status=read_only_probe_complete");
    return (page_size > 0 && uname_status == 0) ? 0 : 1;
}
