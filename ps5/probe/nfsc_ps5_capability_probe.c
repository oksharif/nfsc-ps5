/*
 * NFSC PS5 direct-memory smoke probe for firmware 13.60.
 *
 * Performs one bounded 64 KiB direct-memory allocation, maps it read/write,
 * verifies a small pattern, then unmaps and releases it. All operations are
 * reported individually. No fixed guest address, executable protection,
 * game memory, or persistent mapping is used.
 *
 * Function signatures follow the public PS4/PS5 libkernel declarations:
 *   GetDirectMemorySize(void)
 *   AllocateDirectMemory(off_t, off_t, size_t, size_t, int, off_t *)
 *   MapDirectMemory(void **, size_t, int, int, off_t, size_t)
 *   Munmap(void *, size_t)
 *   ReleaseDirectMemory(off_t, size_t)
 */
#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <dlfcn.h>
#include <string.h>

#ifndef NFSC_PAYLOAD_SDK_COMMIT
#define NFSC_PAYLOAD_SDK_COMMIT "unknown"
#endif
#ifndef NFSC_BUILD_TARGET_FIRMWARE
#define NFSC_BUILD_TARGET_FIRMWARE "13.60"
#endif

#define NFSC_TEST_BYTES ((size_t)0x10000)
#define NFSC_TEST_ALIGNMENT ((size_t)0x10000)
#define NFSC_TEST_PATTERN UINT64_C(0x4E46534350533531)

typedef struct nfsc_notify_request {
    char reserved[45];
    char message[3075];
} nfsc_notify_request_t;

int sceKernelSendNotificationRequest(int, nfsc_notify_request_t *, size_t, int);

typedef size_t (*get_direct_memory_size_fn)(void);
typedef int (*allocate_direct_memory_fn)(off_t, off_t, size_t, size_t, int, off_t *);
typedef int (*map_direct_memory_fn)(void **, size_t, int, int, off_t, size_t);
typedef int (*munmap_fn)(void *, size_t);
typedef int (*release_direct_memory_fn)(off_t, size_t);

static int show_notification(const char *message)
{
    nfsc_notify_request_t request;
    memset(&request, 0, sizeof(request));
    snprintf(request.message, sizeof(request.message), "%s", message);
    return sceKernelSendNotificationRequest(0, &request, sizeof(request), 0);
}

static void *resolve(const char *name)
{
    return dlsym(RTLD_DEFAULT, name);
}

int main(void)
{
    struct utsname u;
    get_direct_memory_size_fn get_size;
    allocate_direct_memory_fn allocate;
    map_direct_memory_fn map;
    munmap_fn unmap;
    release_direct_memory_fn release;
    size_t direct_size = 0;
    off_t physical = 0;
    void *mapped = NULL;
    int alloc_rc = -9999, map_rc = -9999, unmap_rc = -9999, release_rc = -9999;
    int pattern_ok = 0;
    int map_ok = 0;
    int cleanup_ok = 0;
    char report[2600];

    (void)show_notification("NFSC Direct Memory Probe: started");

    get_size = (get_direct_memory_size_fn)resolve("sceKernelGetDirectMemorySize");
    allocate = (allocate_direct_memory_fn)resolve("sceKernelAllocateDirectMemory");
    map = (map_direct_memory_fn)resolve("sceKernelMapDirectMemory");
    unmap = (munmap_fn)resolve("sceKernelMunmap");
    release = (release_direct_memory_fn)resolve("sceKernelReleaseDirectMemory");

    if (!get_size || !allocate || !map || !unmap || !release) {
        snprintf(report, sizeof(report),
            "NFSC DIRECT MEMORY PROBE\n"
            "Execution: PARTIAL\nMissing required function pointer(s).\n"
            "GetSize:%s Allocate:%s Map:%s Munmap:%s Release:%s\n"
            "No allocation attempted.",
            get_size ? "OK" : "MISSING", allocate ? "OK" : "MISSING",
            map ? "OK" : "MISSING", unmap ? "OK" : "MISSING",
            release ? "OK" : "MISSING");
        (void)show_notification(report);
        return 2;
    }

    direct_size = get_size();
    if (direct_size < NFSC_TEST_BYTES) {
        snprintf(report, sizeof(report),
            "NFSC DIRECT MEMORY PROBE\n"
            "Direct memory size: %llu bytes\n"
            "Insufficient reported capacity; allocation skipped.",
            (unsigned long long)direct_size);
        (void)show_notification(report);
        return 3;
    }

    /* Memory type 0, 64 KiB only, with the kernel choosing the physical range. */
    alloc_rc = allocate((off_t)0, (off_t)direct_size,
                        NFSC_TEST_BYTES, NFSC_TEST_ALIGNMENT, 0, &physical);
    if (alloc_rc != 0) {
        snprintf(report, sizeof(report),
            "NFSC DIRECT MEMORY PROBE\n"
            "GetSize: %llu bytes\n"
            "AllocateDirectMemory: FAIL (%d / 0x%x)\n"
            "No mapping attempted.",
            (unsigned long long)direct_size, alloc_rc, (unsigned)alloc_rc);
        (void)show_notification(report);
        return 4;
    }

    /* PROT_READ | PROT_WRITE; flags 0 lets the kernel choose the VA. */
    map_rc = map(&mapped, NFSC_TEST_BYTES, 3, 0, physical, NFSC_TEST_ALIGNMENT);
    if (map_rc == 0 && mapped != NULL) {
        map_ok = 1;
        volatile uint64_t *words = (volatile uint64_t *)mapped;
        words[0] = NFSC_TEST_PATTERN;
        words[1] = ~NFSC_TEST_PATTERN;
        pattern_ok = (words[0] == NFSC_TEST_PATTERN &&
                      words[1] == ~NFSC_TEST_PATTERN);
        unmap_rc = unmap(mapped, NFSC_TEST_BYTES);
        if (unmap_rc == 0) {
            mapped = NULL;
            release_rc = release(physical, NFSC_TEST_BYTES);
            cleanup_ok = (release_rc == 0);
        }
    } else {
        /* Mapping failed; the allocated physical range can still be released. */
        release_rc = release(physical, NFSC_TEST_BYTES);
        cleanup_ok = (release_rc == 0);
    }

    (void)uname(&u);
    snprintf(report, sizeof(report),
        "NFSC PS5 DIRECT-MEMORY TEST\n"
        "Target FW: %s | SDK: %.12s\n"
        "OS: %.20s | Machine: %.12s\n"
        "Page size: %ld | Pointer: %zu\n"
        "Direct memory size: %llu bytes\n"
        "Test block: 65536 bytes / 64 KiB alignment\n"
        "Allocate: %s (%d / 0x%x)\n"
        "Map: %s (%d / 0x%x)\n"
        "Read/write pattern: %s\n"
        "Unmap: %s (%d / 0x%x)\n"
        "Release: %s (%d / 0x%x)\n"
        "Cleanup: %s\n"
        "No fixed address or executable permissions used.",
        NFSC_BUILD_TARGET_FIRMWARE, NFSC_PAYLOAD_SDK_COMMIT,
        u.sysname, u.machine, sysconf(_SC_PAGESIZE), sizeof(void *),
        (unsigned long long)direct_size,
        alloc_rc == 0 ? "OK" : "FAIL", alloc_rc, (unsigned)alloc_rc,
        map_ok ? "OK" : (map_rc == 0 ? "NULL" : "FAIL"),
        map_rc, (unsigned)map_rc,
        pattern_ok ? "PASS" : "NOT VERIFIED",
        unmap_rc == 0 ? "OK" : (map_rc == 0 ? "FAIL/NOT RUN" : "NOT RUN"),
        unmap_rc, (unsigned)unmap_rc,
        release_rc == 0 ? "OK" : "FAIL/NOT RUN",
        release_rc, (unsigned)release_rc,
        cleanup_ok ? "COMPLETE" : "CHECK RESULT");

    (void)show_notification(report);
    return (pattern_ok && unmap_rc == 0 && release_rc == 0) ? 0 : 5;
}
