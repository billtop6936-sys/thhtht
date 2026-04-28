#pragma once

/*
 * portable_executable.h — PE parsing utilities for manual mapping
 *
 * Handles section mapping, import resolution, and relocation fixing
 * for mapping our driver into kernel address space.
 */

#include <Windows.h>
#include <cstdint>
#include <vector>
#include <functional>

namespace pe {

    struct MappedImage {
        std::vector<uint8_t> data;           // Full mapped image
        uint64_t             image_base;     // Preferred base address
        uint32_t             image_size;     // SizeOfImage
        uint64_t             entry_point;    // AddressOfEntryPoint RVA
    };

    // Parse PE file from disk into a mapped image (sections laid out at their VAs)
    bool MapImageFromFile(const std::wstring& path, MappedImage& image);

    // Parse PE from raw bytes
    bool MapImageFromMemory(const uint8_t* raw_data, size_t raw_size, MappedImage& image);

    // Fix relocations for a new base address
    bool RelocateImage(MappedImage& image, uint64_t new_base);

    // Resolve imports using a kernel export resolver
    using ExportResolver = std::function<uint64_t(const char* module, const char* function)>;
    bool ResolveImports(MappedImage& image, ExportResolver resolver);

    // Get NT headers
    IMAGE_NT_HEADERS64* GetNtHeaders(uint8_t* image_data);

    // Get section headers
    IMAGE_SECTION_HEADER* GetSectionHeaders(uint8_t* image_data, uint32_t* count);

} // namespace pe
