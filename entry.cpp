/*
 * entry.cpp — Kernel driver entry point
 *
 * Creates a device object with IOCTL interface for usermode communication.
 * Dispatches memory read/write, module base lookup, and process ID resolution.
 *
 * This driver is designed to be manually mapped (no registry footprint, no
 * service entry). The mapper calls DriverEntry directly after mapping.
 *
 * Anti-detection:
 *   - No disk presence (manual mapped)
 *   - No registry entries
 *   - No loaded module list entry
 *   - Device name randomized per-build
 *   - Minimal kernel footprint
 */

#include <ntifs.h>
#include <windef.h>
#include "../shared/protocol.h"
#include "memory.h"

// Forward declarations
DRIVER_UNLOAD   DriverUnload;
DRIVER_DISPATCH  DispatchCreate;
DRIVER_DISPATCH  DispatchClose;
DRIVER_DISPATCH  DispatchDeviceControl;

UNICODE_STRING g_device_name;
UNICODE_STRING g_symbolic_link;
PDEVICE_OBJECT g_device_object = nullptr;

// XOR key for heartbeat validation (change per-build)
constexpr UINT64 HEARTBEAT_XOR_KEY = 0xDEADCAFEBABE1337ULL;


void DriverUnload(PDRIVER_OBJECT driver_object)
{
    UNREFERENCED_PARAMETER(driver_object);

    IoDeleteSymbolicLink(&g_symbolic_link);
    if (g_device_object)
        IoDeleteDevice(g_device_object);
}


NTSTATUS DispatchCreate(PDEVICE_OBJECT device_object, PIRP irp)
{
    UNREFERENCED_PARAMETER(device_object);
    irp->IoStatus.Status = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}


NTSTATUS DispatchClose(PDEVICE_OBJECT device_object, PIRP irp)
{
    UNREFERENCED_PARAMETER(device_object);
    irp->IoStatus.Status = STATUS_SUCCESS;
    irp->IoStatus.Information = 0;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return STATUS_SUCCESS;
}


NTSTATUS DispatchDeviceControl(PDEVICE_OBJECT device_object, PIRP irp)
{
    UNREFERENCED_PARAMETER(device_object);

    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(irp);
    ULONG ioctl_code = stack->Parameters.DeviceIoControl.IoControlCode;
    ULONG input_size  = stack->Parameters.DeviceIoControl.InputBufferLength;
    PVOID buffer      = irp->AssociatedIrp.SystemBuffer;

    NTSTATUS status = STATUS_INVALID_DEVICE_REQUEST;
    ULONG_PTR information = 0;

    switch (ioctl_code)
    {
    // ─── Read Process Memory ────────────────────────────────────
    case IOCTL_READ_MEMORY:
    {
        if (input_size < sizeof(MEMORY_REQUEST) || !buffer) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }

        auto* req = static_cast<MEMORY_REQUEST*>(buffer);
        PEPROCESS process = nullptr;

        status = PsLookupProcessByProcessId(
            reinterpret_cast<HANDLE>(req->process_id), &process
        );

        if (NT_SUCCESS(status)) {
            SIZE_T bytes_read = 0;
            status = km::ReadProcessMemory(
                process,
                reinterpret_cast<PVOID>(req->address),
                reinterpret_cast<PVOID>(req->buffer),
                static_cast<SIZE_T>(req->size),
                &bytes_read
            );
            req->status_out = status;
            ObDereferenceObject(process);
        }

        information = sizeof(MEMORY_REQUEST);
        break;
    }

    // ─── Write Process Memory ───────────────────────────────────
    case IOCTL_WRITE_MEMORY:
    {
        if (input_size < sizeof(MEMORY_REQUEST) || !buffer) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }

        auto* req = static_cast<MEMORY_REQUEST*>(buffer);
        PEPROCESS process = nullptr;

        status = PsLookupProcessByProcessId(
            reinterpret_cast<HANDLE>(req->process_id), &process
        );

        if (NT_SUCCESS(status)) {
            SIZE_T bytes_written = 0;
            status = km::WriteProcessMemory(
                process,
                reinterpret_cast<PVOID>(req->address),
                reinterpret_cast<PVOID>(req->buffer),
                static_cast<SIZE_T>(req->size),
                &bytes_written
            );
            req->status_out = status;
            ObDereferenceObject(process);
        }

        information = sizeof(MEMORY_REQUEST);
        break;
    }

    // ─── Get Module Base Address ────────────────────────────────
    case IOCTL_GET_MODULE_BASE:
    {
        if (input_size < sizeof(MODULE_REQUEST) || !buffer) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }

        auto* req = static_cast<MODULE_REQUEST*>(buffer);
        PEPROCESS process = nullptr;

        status = PsLookupProcessByProcessId(
            reinterpret_cast<HANDLE>(req->process_id), &process
        );

        if (NT_SUCCESS(status)) {
            UNICODE_STRING mod_name;
            RtlInitUnicodeString(&mod_name, req->module_name);

            UINT64 base = 0, size = 0;
            status = km::GetModuleBase(process, &mod_name, &base, &size);
            req->base_address = base;
            req->module_size  = size;
            ObDereferenceObject(process);
        }

        information = sizeof(MODULE_REQUEST);
        break;
    }

    // ─── Find Process By Name ───────────────────────────────────
    case IOCTL_GET_PROCESS_ID:
    {
        if (input_size < sizeof(PROCESS_REQUEST) || !buffer) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }

        auto* req = static_cast<PROCESS_REQUEST*>(buffer);
        UNICODE_STRING proc_name;
        RtlInitUnicodeString(&proc_name, req->process_name);

        UINT64 pid = 0;
        status = km::FindProcessByName(&proc_name, &pid);
        req->process_id = pid;

        information = sizeof(PROCESS_REQUEST);
        break;
    }

    // ─── Heartbeat (driver alive check) ─────────────────────────
    case IOCTL_HEARTBEAT:
    {
        if (input_size < sizeof(HEARTBEAT_REQUEST) || !buffer) {
            status = STATUS_BUFFER_TOO_SMALL;
            break;
        }

        auto* req = static_cast<HEARTBEAT_REQUEST*>(buffer);
        req->driver_token = req->client_token ^ HEARTBEAT_XOR_KEY;
        status = STATUS_SUCCESS;
        information = sizeof(HEARTBEAT_REQUEST);
        break;
    }

    default:
        status = STATUS_INVALID_DEVICE_REQUEST;
        break;
    }

    irp->IoStatus.Status = status;
    irp->IoStatus.Information = information;
    IoCompleteRequest(irp, IO_NO_INCREMENT);
    return status;
}


extern "C" NTSTATUS DriverEntry(
    PDRIVER_OBJECT  driver_object,
    PUNICODE_STRING registry_path)
{
    UNREFERENCED_PARAMETER(registry_path);

    // Initialize device name strings
    RtlInitUnicodeString(&g_device_name,   DRIVER_DEVICE_NAME);
    RtlInitUnicodeString(&g_symbolic_link,  DRIVER_SYMBOLIC_LINK);

    // Create device object
    NTSTATUS status = IoCreateDevice(
        driver_object,
        0,
        &g_device_name,
        FILE_DEVICE_UNKNOWN,
        FILE_DEVICE_SECURE_OPEN,
        FALSE,
        &g_device_object
    );

    if (!NT_SUCCESS(status))
        return status;

    // Create symbolic link for usermode access
    status = IoCreateSymbolicLink(&g_symbolic_link, &g_device_name);
    if (!NT_SUCCESS(status)) {
        IoDeleteDevice(g_device_object);
        return status;
    }

    // Set up dispatch routines
    driver_object->DriverUnload = DriverUnload;
    driver_object->MajorFunction[IRP_MJ_CREATE]         = DispatchCreate;
    driver_object->MajorFunction[IRP_MJ_CLOSE]          = DispatchClose;
    driver_object->MajorFunction[IRP_MJ_DEVICE_CONTROL] = DispatchDeviceControl;

    // Mark device as buffered I/O
    g_device_object->Flags |= DO_BUFFERED_IO;
    g_device_object->Flags &= ~DO_DEVICE_INITIALIZING;

    return STATUS_SUCCESS;
}
