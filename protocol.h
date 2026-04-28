#pragma once

/*
 * protocol.h — Shared IOCTL definitions between kernel driver and usermode client
 * Used by both driver/entry.cpp and client/driver_interface.cpp
 *
 * Device name is randomized GUID-style to avoid signature scanning.
 * Change this per-build to avoid static detection.
 */

#ifdef _KERNEL_MODE
#include <ntifs.h>
#else
#include <Windows.h>
#include <cstdint>
#endif

// ─── Device Identifiers ────────────────────────────────────────────
// Rotate these per-build. Any static string is a detection vector.
#define DRIVER_DEVICE_NAME    L"\\Device\\{7a4b2e91-f3d8-4c1a-b6e5-9d2f8a3c7b10}"
#define DRIVER_SYMBOLIC_LINK  L"\\DosDevices\\{7a4b2e91-f3d8-4c1a-b6e5-9d2f8a3c7b10}"
#define DRIVER_USER_PATH      L"\\\\.\\{7a4b2e91-f3d8-4c1a-b6e5-9d2f8a3c7b10}"

// ─── IOCTL Codes ────────────────────────────────────────────────────
constexpr ULONG IOCTL_READ_MEMORY      = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x800, METHOD_BUFFERED, FILE_SPECIAL_ACCESS);
constexpr ULONG IOCTL_WRITE_MEMORY     = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x801, METHOD_BUFFERED, FILE_SPECIAL_ACCESS);
constexpr ULONG IOCTL_GET_MODULE_BASE  = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x802, METHOD_BUFFERED, FILE_SPECIAL_ACCESS);
constexpr ULONG IOCTL_GET_PROCESS_ID   = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x803, METHOD_BUFFERED, FILE_SPECIAL_ACCESS);
constexpr ULONG IOCTL_HEARTBEAT        = CTL_CODE(FILE_DEVICE_UNKNOWN, 0x804, METHOD_BUFFERED, FILE_SPECIAL_ACCESS);

// ─── Request Structures ─────────────────────────────────────────────

struct MEMORY_REQUEST {
    UINT64 process_id;
    UINT64 address;        // source (read) or destination (write)
    UINT64 buffer;         // usermode buffer pointer
    UINT64 size;           // bytes to read/write
    UINT64 status_out;     // NTSTATUS result
};

struct MODULE_REQUEST {
    UINT64   process_id;
    wchar_t  module_name[256];
    UINT64   base_address;  // [out] filled by driver
    UINT64   module_size;   // [out] filled by driver
};

struct PROCESS_REQUEST {
    wchar_t  process_name[256];
    UINT64   process_id;    // [out] filled by driver
};

struct HEARTBEAT_REQUEST {
    UINT64 client_token;    // random token from client
    UINT64 driver_token;    // [out] echoed + XOR'd to prove driver is alive
};
