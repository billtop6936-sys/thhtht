#pragma once

/*
 * driver_interface.h — Usermode communication with kernel driver
 *
 * Opens a handle to our mapped driver's device and provides
 * clean wrappers for all IOCTL operations.
 */

#include <Windows.h>
#include <cstdint>
#include <string>
#include "../shared/protocol.h"

class DriverInterface {
public:
    DriverInterface();
    ~DriverInterface();

    // Connect to driver device
    bool Connect();
    void Disconnect();
    bool IsConnected() const;

    // Verify driver is still alive (heartbeat)
    bool Heartbeat();

    // Find process by name, returns PID
    uint64_t GetProcessId(const std::wstring& process_name);

    // Get module base address within a process
    uint64_t GetModuleBase(uint64_t pid, const std::wstring& module_name, uint64_t* module_size = nullptr);

    // Read/Write process memory
    bool ReadMemory(uint64_t pid, uint64_t address, void* buffer, size_t size);
    bool WriteMemory(uint64_t pid, uint64_t address, const void* buffer, size_t size);

    // Template helpers
    template<typename T>
    T Read(uint64_t pid, uint64_t address) {
        T value{};
        ReadMemory(pid, address, &value, sizeof(T));
        return value;
    }

    template<typename T>
    bool Write(uint64_t pid, uint64_t address, const T& value) {
        return WriteMemory(pid, address, &value, sizeof(T));
    }

    // Read a chain of pointers: base -> [offset0] -> [offset1] -> ... -> final
    uint64_t ReadChain(uint64_t pid, uint64_t base, const std::initializer_list<uint64_t>& offsets);

private:
    HANDLE m_device_handle;
    bool   m_connected;
};
