/*
 * memory.cpp — Kernel memory operations implementation
 *
 * Uses MmCopyVirtualMemory (undocumented but stable since XP) for cross-process reads.
 * Falls back to KeStackAttachProcess + manual probe for edge cases.
 *
 * Module enumeration walks the target process PEB → LDR → InLoadOrderModuleList.
 * Process lookup iterates active process list via PsGetNextProcess.
 */

#include "memory.h"
#include <ntdef.h>

// Undocumented but stable kernel export
extern "C" NTSTATUS NTAPI MmCopyVirtualMemory(
    PEPROCESS SourceProcess,
    PVOID     SourceAddress,
    PEPROCESS TargetProcess,
    PVOID     TargetAddress,
    SIZE_T    BufferSize,
    KPROCESSOR_MODE PreviousMode,
    PSIZE_T   ReturnSize
);

// PEB structures for module enumeration (partial, what we need)
typedef struct _PEB_LDR_DATA {
    ULONG      Length;
    BOOLEAN    Initialized;
    HANDLE     SsHandle;
    LIST_ENTRY InLoadOrderModuleList;
    LIST_ENTRY InMemoryOrderModuleList;
    LIST_ENTRY InInitializationOrderModuleList;
} PEB_LDR_DATA, *PPEB_LDR_DATA;

typedef struct _LDR_DATA_TABLE_ENTRY {
    LIST_ENTRY     InLoadOrderLinks;
    LIST_ENTRY     InMemoryOrderLinks;
    LIST_ENTRY     InInitializationOrderLinks;
    PVOID          DllBase;
    PVOID          EntryPoint;
    ULONG          SizeOfImage;
    UNICODE_STRING FullDllName;
    UNICODE_STRING BaseDllName;
} LDR_DATA_TABLE_ENTRY, *PLDR_DATA_TABLE_ENTRY;

typedef struct _PEB {
    UCHAR          Reserved1[2];
    UCHAR          BeingDebugged;
    UCHAR          Reserved2[1];
    PVOID          Reserved3[2];
    PPEB_LDR_DATA  Ldr;
} PEB, *PPEB;


namespace km {

    NTSTATUS ReadProcessMemory(
        PEPROCESS target_process,
        PVOID     source_address,
        PVOID     destination_buffer,
        SIZE_T    size,
        PSIZE_T   bytes_read)
    {
        if (!target_process || !source_address || !destination_buffer || size == 0)
            return STATUS_INVALID_PARAMETER;

        SIZE_T copied = 0;
        NTSTATUS status = MmCopyVirtualMemory(
            target_process,        // source process
            source_address,        // source address
            PsGetCurrentProcess(), // target = our driver context
            destination_buffer,    // destination
            size,
            KernelMode,
            &copied
        );

        if (bytes_read)
            *bytes_read = copied;

        return status;
    }

    NTSTATUS WriteProcessMemory(
        PEPROCESS target_process,
        PVOID     destination_address,
        PVOID     source_buffer,
        SIZE_T    size,
        PSIZE_T   bytes_written)
    {
        if (!target_process || !destination_address || !source_buffer || size == 0)
            return STATUS_INVALID_PARAMETER;

        SIZE_T copied = 0;
        NTSTATUS status = MmCopyVirtualMemory(
            PsGetCurrentProcess(), // source = our driver context
            source_buffer,
            target_process,        // target process
            destination_address,
            size,
            KernelMode,
            &copied
        );

        if (bytes_written)
            *bytes_written = copied;

        return status;
    }

    NTSTATUS GetModuleBase(
        PEPROCESS       target_process,
        PUNICODE_STRING module_name,
        PUINT64         base_address,
        PUINT64         module_size)
    {
        if (!target_process || !module_name || !base_address)
            return STATUS_INVALID_PARAMETER;

        *base_address = 0;
        if (module_size) *module_size = 0;

        // Get PEB of target process
        PPEB peb = PsGetProcessPeb(target_process);
        if (!peb)
            return STATUS_NOT_FOUND;

        // Attach to target process address space to read its PEB
        KAPC_STATE apc_state;
        KeStackAttachProcess(target_process, &apc_state);

        __try {
            PPEB_LDR_DATA ldr = peb->Ldr;
            if (!ldr) {
                KeUnstackDetachProcess(&apc_state);
                return STATUS_NOT_FOUND;
            }

            // Walk InLoadOrderModuleList
            PLIST_ENTRY list_head = &ldr->InLoadOrderModuleList;
            PLIST_ENTRY list_entry = list_head->Flink;

            while (list_entry != list_head) {
                PLDR_DATA_TABLE_ENTRY entry = CONTAINING_RECORD(
                    list_entry, LDR_DATA_TABLE_ENTRY, InLoadOrderLinks
                );

                if (entry->BaseDllName.Buffer && entry->BaseDllName.Length > 0) {
                    if (RtlCompareUnicodeString(&entry->BaseDllName, module_name, TRUE) == 0) {
                        *base_address = (UINT64)entry->DllBase;
                        if (module_size)
                            *module_size = (UINT64)entry->SizeOfImage;
                        KeUnstackDetachProcess(&apc_state);
                        return STATUS_SUCCESS;
                    }
                }

                list_entry = list_entry->Flink;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            KeUnstackDetachProcess(&apc_state);
            return STATUS_ACCESS_VIOLATION;
        }

        KeUnstackDetachProcess(&apc_state);
        return STATUS_NOT_FOUND;
    }

    NTSTATUS FindProcessByName(
        PUNICODE_STRING process_name,
        PUINT64         process_id)
    {
        if (!process_name || !process_id)
            return STATUS_INVALID_PARAMETER;

        *process_id = 0;

        // Walk active process list
        PEPROCESS current_process = PsInitialSystemProcess;
        if (!current_process)
            return STATUS_UNSUCCESSFUL;

        do {
            // Get image file name
            PUNICODE_STRING image_name = nullptr;
            NTSTATUS status = SeLocateProcessImageName(current_process, &image_name);

            if (NT_SUCCESS(status) && image_name) {
                // Compare just the filename portion (after last backslash)
                UNICODE_STRING file_part;
                USHORT last_slash = 0;

                for (USHORT i = 0; i < image_name->Length / sizeof(WCHAR); i++) {
                    if (image_name->Buffer[i] == L'\\')
                        last_slash = i + 1;
                }

                file_part.Buffer = &image_name->Buffer[last_slash];
                file_part.Length = image_name->Length - (last_slash * sizeof(WCHAR));
                file_part.MaximumLength = file_part.Length;

                if (RtlCompareUnicodeString(&file_part, process_name, TRUE) == 0) {
                    *process_id = (UINT64)PsGetProcessId(current_process);
                    ExFreePool(image_name);
                    return STATUS_SUCCESS;
                }

                ExFreePool(image_name);
            }

            PEPROCESS next = PsGetNextProcess(current_process);
            if (current_process != PsInitialSystemProcess)
                ObDereferenceObject(current_process);
            current_process = next;

        } while (current_process && current_process != PsInitialSystemProcess);

        return STATUS_NOT_FOUND;
    }

} // namespace km
