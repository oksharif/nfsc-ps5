/*
 * Consolidated read-only PS5 capability probe for firmware 13.60.
 *
 * Reports platform details and symbol visibility in one notification.
 * It deliberately does not call unverified direct-memory APIs, allocate
 * memory, reserve address ranges, alter protections, or map/unmap memory.
 */
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/utsname.h>
#include <string.h>
#include <dlfcn.h>

#ifndef NFSC_PAYLOAD_SDK_COMMIT
#define NFSC_PAYLOAD_SDK_COMMIT "unknown"
#endif
#ifndef NFSC_BUILD_TARGET_FIRMWARE
#define NFSC_BUILD_TARGET_FIRMWARE "13.60"
#endif

typedef struct nfsc_notify_request {
    char reserved[45];
    char message[3075];
} nfsc_notify_request_t;

int sceKernelSendNotificationRequest(int, nfsc_notify_request_t *, size_t, int);

static int show_notification(const char *message)
{
    nfsc_notify_request_t request;
    memset(&request, 0, sizeof(request));
    snprintf(request.message, sizeof(request.message), "%s", message);
    return sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
}

static const char *symbol_status(const char *name)
{
    return dlsym(RTLD_DEFAULT, name) ? "FOUND" : "MISSING";
}

int main(void)
{
    struct utsname u;
    long page_size = -1;
    int uname_rc;
    char report[2400];

    (void)show_notification("NFSC Combined Probe: started");
#ifdef _SC_PAGESIZE
    page_size = sysconf(_SC_PAGESIZE);
#endif
    uname_rc = uname(&u);

    if (uname_rc == 0) {
        snprintf(report, sizeof(report),
            "NFSC PS5 COMBINED PROBE\n"
            "Execution: SUCCESS\n"
            "Target FW: %s\nSDK: %.12s\n"
            "Page size: %ld bytes\nPointer: %zu bytes\n"
            "OS: %.32s / %.32s\nMachine: %.24s\n"
            "\nDIRECT-MEMORY SYMBOLS (lookup only)\n"
            "ReserveVirtualRange: %s\n"
            "AllocateDirectMemory: %s\n"
            "MapDirectMemory: %s\n"
            "Munmap: %s\n"
            "ReleaseDirectMemory: %s\n"
            "Mprotect: %s\n"
            "GetDirectMemorySize: %s\n"
            "\nNo memory API was called.\n"
            "No allocation or mapping was attempted.",
            NFSC_BUILD_TARGET_FIRMWARE, NFSC_PAYLOAD_SDK_COMMIT,
            page_size, sizeof(void *), u.sysname, u.release, u.machine,
            symbol_status("sceKernelReserveVirtualRange"),
            symbol_status("sceKernelAllocateDirectMemory"),
            symbol_status("sceKernelMapDirectMemory"),
            symbol_status("sceKernelMunmap"),
            symbol_status("sceKernelReleaseDirectMemory"),
            symbol_status("sceKernelMprotect"),
            symbol_status("sceKernelGetDirectMemorySize"));
    } else {
        snprintf(report, sizeof(report),
            "NFSC PS5 COMBINED PROBE\nExecution: SUCCESS\n"
            "uname failed: %d\nPage size: %ld\n"
            "Pointer: %zu bytes\n"
            "Reserve: %s  Allocate: %s\nMap: %s  Munmap: %s\n"
            "Release: %s  Mprotect: %s\nGetSize: %s\n"
            "Lookup only; no memory operation called.",
            uname_rc, page_size, sizeof(void *),
            symbol_status("sceKernelReserveVirtualRange"),
            symbol_status("sceKernelAllocateDirectMemory"),
            symbol_status("sceKernelMapDirectMemory"),
            symbol_status("sceKernelMunmap"),
            symbol_status("sceKernelReleaseDirectMemory"),
            symbol_status("sceKernelMprotect"),
            symbol_status("sceKernelGetDirectMemorySize"));
    }
    (void)show_notification(report);
    return (page_size > 0 && uname_rc == 0) ? 0 : 1;
}
