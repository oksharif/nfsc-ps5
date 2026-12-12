/*
 * Read-only PS5 runtime capability probe with on-screen system notification.
 *
 * The notification entry point follows the public PayloadSDK hello_world
 * sample. This payload does not allocate direct memory or alter system state.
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

/* Exported by libkernel; used by the PayloadSDK hello_world sample. */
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
    struct utsname system_info;
    long page_size = -1;
    int uname_status;
    size_t direct_memory_size = 0;
    size_t (*get_direct_memory_size)(void) = NULL;
    char report[3000];

    /* Immediate visual proof that the payload entered main(). */
    (void)show_notification("NFSC Probe: started on PS5");

#ifdef _SC_PAGESIZE
    page_size = sysconf(_SC_PAGESIZE);
#endif
    uname_status = uname(&system_info);

    /* Query-only API: no allocation, mapping, or memory modification. */
    get_direct_memory_size = (size_t (*)(void))dlsym(
        RTLD_DEFAULT, "sceKernelGetDirectMemorySize");
    if (get_direct_memory_size != NULL)
        direct_memory_size = get_direct_memory_size();

    if (uname_status == 0) {
        snprintf(report, sizeof(report),
            "NFSC PS5 Capability Probe\n"
            "Execution: SUCCESS\n"
            "Build target: FW %s\n"
            "SDK: %.12s\n"
            "Page size: %ld bytes\n"
            "Pointer: %zu bytes\n"
            "OS: %.48s\n"
            "Release: %.48s\n"
            "Machine: %.32s\n"
            "Direct memory pool: %s%zu bytes\n"
            "\nlibkernel symbol lookup (read-only):\n"
            "ReserveVirtualRange: %s\n"
            "AllocateDirectMemory: %s\n"
            "MapDirectMemory: %s\n"
            "Munmap: %s\n"
            "ReleaseDirectMemory: %s\n"
            "Mprotect: %s\n"
            "No memory operations invoked.",
            NFSC_BUILD_TARGET_FIRMWARE,
            NFSC_PAYLOAD_SDK_COMMIT,
            page_size,
            sizeof(void *),
            system_info.sysname,
            system_info.release,
            system_info.machine,
            get_direct_memory_size ? "" : "UNAVAILABLE / ",
            direct_memory_size,
            symbol_status("sceKernelReserveVirtualRange"),
            symbol_status("sceKernelAllocateDirectMemory"),
            symbol_status("sceKernelMapDirectMemory"),
            symbol_status("sceKernelMunmap"),
            symbol_status("sceKernelReleaseDirectMemory"),
            symbol_status("sceKernelMprotect"));
    } else {
        snprintf(report, sizeof(report),
            "NFSC PS5 Capability Probe\n"
            "Execution: SUCCESS\n"
            "uname: FAILED (%d)\n"
            "Page size: %ld bytes\n"
            "Direct memory pool: %s%zu bytes\n"
            "Direct memory API symbol lookup (read-only):\n"
            "ReserveVirtualRange: %s\n"
            "AllocateDirectMemory: %s\n"
            "MapDirectMemory: %s\n"
            "Munmap: %s\n"
            "ReleaseDirectMemory: %s\n"
            "Mprotect: %s\n"
            "No memory operations invoked.",
            uname_status, page_size,
            get_direct_memory_size ? "" : "UNAVAILABLE / ",
            direct_memory_size,
            symbol_status("sceKernelReserveVirtualRange"),
            symbol_status("sceKernelAllocateDirectMemory"),
            symbol_status("sceKernelMapDirectMemory"),
            symbol_status("sceKernelMunmap"),
            symbol_status("sceKernelReleaseDirectMemory"),
            symbol_status("sceKernelMprotect"));
    }

    /* The final system toast carries the measured values. */
    (void)show_notification(report);
    return (page_size > 0 && uname_status == 0) ? 0 : 1;
}
