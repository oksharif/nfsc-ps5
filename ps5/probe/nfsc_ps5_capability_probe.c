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

int main(void)
{
    struct utsname system_info;
    long page_size = -1;
    int uname_status;
    char report[2400];

    /* Immediate visual proof that the payload entered main(). */
    (void)show_notification("NFSC Probe: started on PS5");

#ifdef _SC_PAGESIZE
    page_size = sysconf(_SC_PAGESIZE);
#endif
    uname_status = uname(&system_info);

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
            "Direct memory: NOT TESTED",
            NFSC_BUILD_TARGET_FIRMWARE,
            NFSC_PAYLOAD_SDK_COMMIT,
            page_size,
            sizeof(void *),
            system_info.sysname,
            system_info.release,
            system_info.machine);
    } else {
        snprintf(report, sizeof(report),
            "NFSC PS5 Capability Probe\n"
            "Execution: SUCCESS\n"
            "uname: FAILED (%d)\n"
            "Page size: %ld bytes\n"
            "Direct memory: NOT TESTED",
            uname_status, page_size);
    }

    /* The final system toast carries the measured values. */
    (void)show_notification(report);
    return (page_size > 0 && uname_status == 0) ? 0 : 1;
}
