/*
 * portable_executable.cpp — PE mapping, relocation, and import resolution
 */

#include "portable_executable.h"
#include <fstream>
#include <iostream>

namespace pe {

    IMAGE_NT_HEADERS64* GetNtHeaders(uint8_t* image_data)
    {
        auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(image_data);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return nullptr;

        auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(image_data + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return nullptr;

        return nt;
    }

    IMAGE_SECTION_HEADER* GetSectionHeaders(uint8_t* image_data, uint32_t* count)
    {
        auto* nt = GetNtHeaders(image_data);
        if (!nt) return nullptr;

        if (count) *count = nt->FileHeader.NumberOfSections;
        return IMAGE_FIRST_SECTION(nt);
    }

    bool MapImageFromFile(const std::wstring& path, MappedImage& image)
    {
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            std::cerr << "[!] Failed to open driver file" << std::endl;
            return false;
        }

        size_t file_size = file.tellg();
        file.seekg(0);

        std::vector<uint8_t> raw(file_size);
        file.read(reinterpret_cast<char*>(raw.data()), file_size);
        file.close();

        return MapImageFromMemory(raw.data(), raw.size(), image);
    }

    bool MapImageFromMemory(const uint8_t* raw_data, size_t raw_size, MappedImage& image)
    {
        auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(raw_data);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) return false;

        auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(raw_data + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

        image.image_base  = nt->OptionalHeader.ImageBase;
        image.image_size  = nt->OptionalHeader.SizeOfImage;
        image.entry_point = nt->OptionalHeader.AddressOfEntryPoint;

        // Allocate full image
        image.data.resize(image.image_size, 0);

        // Copy headers
        memcpy(image.data.data(), raw_data,
            min((size_t)nt->OptionalHeader.SizeOfHeaders, raw_size));

        // Map sections
        auto* sections = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; i++) {
            auto& sec = sections[i];
            if (sec.SizeOfRawData == 0) continue;

            size_t copy_size = min((size_t)sec.SizeOfRawData, raw_size - sec.PointerToRawData);
            if (sec.PointerToRawData + copy_size > raw_size) continue;
            if (sec.VirtualAddress + copy_size > image.image_size) continue;

            memcpy(
                image.data.data() + sec.VirtualAddress,
                raw_data + sec.PointerToRawData,
                copy_size
            );
        }

        return true;
    }

    bool RelocateImage(MappedImage& image, uint64_t new_base)
    {
        auto* nt = GetNtHeaders(image.data.data());
        if (!nt) return false;

        int64_t delta = static_cast<int64_t>(new_base - nt->OptionalHeader.ImageBase);
        if (delta == 0) return true; // No relocation needed

        auto& reloc_dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
        if (reloc_dir.VirtualAddress == 0 || reloc_dir.Size == 0) {
            // No relocations — if delta != 0 this is a problem
            return delta == 0;
        }

        uint8_t* reloc_base = image.data.data() + reloc_dir.VirtualAddress;
        uint8_t* reloc_end  = reloc_base + reloc_dir.Size;

        while (reloc_base < reloc_end) {
            auto* block = reinterpret_cast<IMAGE_BASE_RELOCATION*>(reloc_base);
            if (block->SizeOfBlock == 0) break;

            uint32_t entry_count = (block->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(WORD);
            auto* entries = reinterpret_cast<WORD*>(reloc_base + sizeof(IMAGE_BASE_RELOCATION));

            for (uint32_t i = 0; i < entry_count; i++) {
                uint16_t type   = entries[i] >> 12;
                uint16_t offset = entries[i] & 0xFFF;

                if (type == IMAGE_REL_BASED_DIR64) {
                    uint64_t* patch_addr = reinterpret_cast<uint64_t*>(
                        image.data.data() + block->VirtualAddress + offset
                    );
                    *patch_addr += delta;
                }
                else if (type == IMAGE_REL_BASED_HIGHLOW) {
                    uint32_t* patch_addr = reinterpret_cast<uint32_t*>(
                        image.data.data() + block->VirtualAddress + offset
                    );
                    *patch_addr += static_cast<uint32_t>(delta);
                }
                // IMAGE_REL_BASED_ABSOLUTE = padding, skip
            }

            reloc_base += block->SizeOfBlock;
        }

        // Update image base in headers
        nt->OptionalHeader.ImageBase = new_base;
        image.image_base = new_base;
        return true;
    }

    bool ResolveImports(MappedImage& image, ExportResolver resolver)
    {
        auto* nt = GetNtHeaders(image.data.data());
        if (!nt) return false;

        auto& import_dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (import_dir.VirtualAddress == 0) return true; // No imports

        auto* desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(
            image.data.data() + import_dir.VirtualAddress
        );

        while (desc->Name) {
            const char* module_name = reinterpret_cast<const char*>(
                image.data.data() + desc->Name
            );

            auto* thunk = reinterpret_cast<IMAGE_THUNK_DATA64*>(
                image.data.data() + (desc->OriginalFirstThunk ? desc->OriginalFirstThunk : desc->FirstThunk)
            );
            auto* iat = reinterpret_cast<IMAGE_THUNK_DATA64*>(
                image.data.data() + desc->FirstThunk
            );

            while (thunk->u1.AddressOfData) {
                uint64_t resolved = 0;

                if (thunk->u1.Ordinal & IMAGE_ORDINAL_FLAG64) {
                    // Import by ordinal — not common for kernel drivers
                    std::cerr << "[!] Ordinal import not supported: " << module_name << std::endl;
                    return false;
                }
                else {
                    // Import by name
                    auto* import = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(
                        image.data.data() + thunk->u1.AddressOfData
                    );

                    resolved = resolver(module_name, import->Name);
                    if (!resolved) {
                        std::cerr << "[!] Failed to resolve: "
                                  << module_name << "!" << import->Name << std::endl;
                        return false;
                    }
                }

                iat->u1.Function = resolved;
                thunk++;
                iat++;
            }

            desc++;
        }

        return true;
    }

} // namespace pe
