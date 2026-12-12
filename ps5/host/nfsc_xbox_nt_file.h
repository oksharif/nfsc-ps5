#ifndef NFSC_XBOX_NT_FILE_H
#define NFSC_XBOX_NT_FILE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef uint32_t nfsc_ntstatus;
#define NFSC_STATUS_SUCCESS                 UINT32_C(0x00000000)
#define NFSC_STATUS_UNSUCCESSFUL            UINT32_C(0xC0000001)
#define NFSC_STATUS_NOT_IMPLEMENTED         UINT32_C(0xC0000002)
#define NFSC_STATUS_INVALID_HANDLE          UINT32_C(0xC0000008)
#define NFSC_STATUS_INVALID_PARAMETER       UINT32_C(0xC000000D)
#define NFSC_STATUS_END_OF_FILE             UINT32_C(0xC0000011)
#define NFSC_STATUS_ACCESS_DENIED           UINT32_C(0xC0000022)
#define NFSC_STATUS_OBJECT_NAME_NOT_FOUND   UINT32_C(0xC0000034)
#define NFSC_STATUS_OBJECT_NAME_COLLISION   UINT32_C(0xC0000035)
#define NFSC_STATUS_OBJECT_PATH_NOT_FOUND   UINT32_C(0xC000003A)
#define NFSC_STATUS_DISK_FULL               UINT32_C(0xC000007F)
#define NFSC_STATUS_INSUFFICIENT_RESOURCES  UINT32_C(0xC000009A)
enum { NFSC_FILE_SUPERSEDE=0, NFSC_FILE_OPEN=1, NFSC_FILE_CREATE=2,
       NFSC_FILE_OPEN_IF=3, NFSC_FILE_OVERWRITE=4, NFSC_FILE_OVERWRITE_IF=5 };
#define NFSC_GENERIC_READ       UINT32_C(0x80000000)
#define NFSC_GENERIC_WRITE      UINT32_C(0x40000000)
#define NFSC_GENERIC_ALL        UINT32_C(0x10000000)
#define NFSC_FILE_READ_DATA     UINT32_C(0x00000001)
#define NFSC_FILE_WRITE_DATA    UINT32_C(0x00000002)
#define NFSC_FILE_APPEND_DATA   UINT32_C(0x00000004)
struct nfsc_xbox_create_plan { int host_flags; int host_mode; };
/* Synchronous regular-file subset only; returns 0 or negative errno. */
int nfsc_xbox_create_plan(uint32_t desired_access, uint32_t disposition,
                          uint32_t host_mode, struct nfsc_xbox_create_plan *plan);
nfsc_ntstatus nfsc_ntstatus_from_errno(int error_number);
#ifdef __cplusplus
}
#endif
#endif
