#pragma once

/*
 * kdmapper.h — Manual kernel driver mapper
 *
 * Uses intel_driver (iqvw64e.sys) to write our unsigned driver image
 * into kernel-allocated memory, fix relocations/imports, and call DriverEntry.
 *
 * After mapping:
 *   - Driver is in kernel with NO loaded module list entry
 *   - No registry footprint
 *   - No disk presence needed (intel driver is unloaded and deleted)
 *   - Invisible to most anti-cheat driver enumeration
 */

#include <Windows.h>
#include <string>
#include <cstdint>

namespace kdmapper {

    // Map a .sys file into kernel space and call its DriverEntry
    // Returns true if mapping and initialization succeeded
    bool MapDriver(const std::wstring& driver_path);

    // Map from memory buffer
    bool MapDriverFromMemory(const uint8_t* driver_data, size_t driver_size);

} // namespace kdmapper
