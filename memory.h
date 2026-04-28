#pragma once

/*
 * memory.h — Kernel-mode memory operations
 * Attaches to target process via KeStackAttachProcess, reads/writes safely.
 * All operations use MmCopyVirtualMemory for clean, non-intrusive access.
 */

#include <ntifs.h>

namespace km {

    // Safely copy memory between processes (kernel-level RPM/WPM)
    NTSTATUS ReadProcessMemory(
        PEPROCESS target_process,
        PVOID     source_address,
        PVOID     destination_buffer,
        SIZE_T    size,
        PSIZE_T   bytes_read
    );

    NTSTATUS WriteProcessMemory(
        PEPROCESS target_process,
        PVOID     destination_address,
        PVOID     source_buffer,
        SIZE_T    size,
        PSIZE_T   bytes_written
    );

    // Resolve module base address within a process
    NTSTATUS GetModuleBase(
        PEPROCESS      target_process,
        PUNICODE_STRING module_name,
        PUINT64         base_address,
        PUINT64         module_size
    );

    // Find process by name, return PID
    NTSTATUS FindProcessByName(
        PUNICODE_STRING process_name,
        PUINT64         process_id
    );

} // namespace km
