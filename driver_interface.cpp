/*
 * driver_interface.cpp — IOCTL communication with kernel driver
 */

#include "driver_interface.h"
#include <iostream>

DriverInterface::DriverInterface()
    : m_device_handle(INVALID_HANDLE_VALUE)
    , m_connected(false)
{
}

DriverInterface::~DriverInterface()
{
    Disconnect();
}

bool DriverInterface::Connect()
{
    if (m_connected) return true;

    m_device_handle = CreateFileW(
        DRIVER_USER_PATH,
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr
    );

    if (m_device_handle == INVALID_HANDLE_VALUE) {
        std::cerr << "[!] Failed to connect to driver: " << GetLastError() << std::endl;
        return false;
    }

    // Verify with heartbeat
    if (!Heartbeat()) {
        std::cerr << "[!] Driver heartbeat failed" << std::endl;
        CloseHandle(m_device_handle);
        m_device_handle = INVALID_HANDLE_VALUE;
        return false;
    }

    m_connected = true;
    std::cout << "[+] Connected to kernel driver" << std::endl;
    return true;
}

void DriverInterface::Disconnect()
{
    if (m_device_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(m_device_handle);
        m_device_handle = INVALID_HANDLE_VALUE;
    }
    m_connected = false;
}

bool DriverInterface::IsConnected() const
{
    return m_connected;
}

bool DriverInterface::Heartbeat()
{
    if (m_device_handle == INVALID_HANDLE_VALUE)
        return false;

    HEARTBEAT_REQUEST req = {};
    req.client_token = __rdtsc(); // Random-ish token

    DWORD bytes_returned = 0;
    if (!DeviceIoControl(
            m_device_handle,
            IOCTL_HEARTBEAT,
            &req, sizeof(req),
            &req, sizeof(req),
            &bytes_returned, nullptr))
    {
        return false;
    }

    // Verify XOR response
    constexpr uint64_t HEARTBEAT_XOR_KEY = 0xDEADCAFEBABE1337ULL;
    return req.driver_token == (req.client_token ^ HEARTBEAT_XOR_KEY);
}

uint64_t DriverInterface::GetProcessId(const std::wstring& process_name)
{
    if (m_device_handle == INVALID_HANDLE_VALUE) return 0;

    PROCESS_REQUEST req = {};
    wcsncpy_s(req.process_name, process_name.c_str(), _TRUNCATE);

    DWORD bytes_returned = 0;
    if (!DeviceIoControl(
            m_device_handle,
            IOCTL_GET_PROCESS_ID,
            &req, sizeof(req),
            &req, sizeof(req),
            &bytes_returned, nullptr))
    {
        return 0;
    }

    return req.process_id;
}

uint64_t DriverInterface::GetModuleBase(uint64_t pid, const std::wstring& module_name, uint64_t* module_size)
{
    if (m_device_handle == INVALID_HANDLE_VALUE) return 0;

    MODULE_REQUEST req = {};
    req.process_id = pid;
    wcsncpy_s(req.module_name, module_name.c_str(), _TRUNCATE);

    DWORD bytes_returned = 0;
    if (!DeviceIoControl(
            m_device_handle,
            IOCTL_GET_MODULE_BASE,
            &req, sizeof(req),
            &req, sizeof(req),
            &bytes_returned, nullptr))
    {
        return 0;
    }

    if (module_size) *module_size = req.module_size;
    return req.base_address;
}

bool DriverInterface::ReadMemory(uint64_t pid, uint64_t address, void* buffer, size_t size)
{
    if (m_device_handle == INVALID_HANDLE_VALUE || !buffer || size == 0)
        return false;

    MEMORY_REQUEST req = {};
    req.process_id = pid;
    req.address    = address;
    req.buffer     = reinterpret_cast<uint64_t>(buffer);
    req.size       = size;

    DWORD bytes_returned = 0;
    return DeviceIoControl(
        m_device_handle,
        IOCTL_READ_MEMORY,
        &req, sizeof(req),
        &req, sizeof(req),
        &bytes_returned, nullptr
    ) != FALSE;
}

bool DriverInterface::WriteMemory(uint64_t pid, uint64_t address, const void* buffer, size_t size)
{
    if (m_device_handle == INVALID_HANDLE_VALUE || !buffer || size == 0)
        return false;

    MEMORY_REQUEST req = {};
    req.process_id = pid;
    req.address    = address;
    req.buffer     = reinterpret_cast<uint64_t>(buffer);
    req.size       = size;

    DWORD bytes_returned = 0;
    return DeviceIoControl(
        m_device_handle,
        IOCTL_WRITE_MEMORY,
        &req, sizeof(req),
        &req, sizeof(req),
        &bytes_returned, nullptr
    ) != FALSE;
}

uint64_t DriverInterface::ReadChain(uint64_t pid, uint64_t base, const std::initializer_list<uint64_t>& offsets)
{
    uint64_t current = base;
    for (auto offset : offsets) {
        current = Read<uint64_t>(pid, current + offset);
        if (!current) return 0;
    }
    return current;
}
