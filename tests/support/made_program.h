// Builds the bytes of a small 64-bit DLL with the imports and exports a test asks for. It has no code: it is there to be read, not to be loaded.
#pragma once
#include <windows.h>

#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace vtest {

struct MadeProgram {
    std::vector<std::pair<std::string, std::vector<std::string>>> imports, lateImports;
    std::vector<std::string> exports;
    std::string extra;                                   // text somewhere in it
    WORD machine = IMAGE_FILE_MACHINE_AMD64;
    bool dotNet = false;

    std::string bytes() const {
        constexpr uint32_t kFile = 0x400, kAt = 0x1000;  // one section, from this place in the file to that address
        std::string body;
        const auto put = [&](const void* p, size_t n) { const uint32_t at = kAt + static_cast<uint32_t>(body.size()); body.append(static_cast<const char*>(p), n); return at; };
        const auto text = [&](const std::string& s) { return put(s.c_str(), s.size() + 1); };
        const auto even = [&] { while (body.size() % 8) body += '\0'; };
        const auto namesOf = [&](const std::vector<std::string>& names) {
            std::vector<uint64_t> cells;
            for (const std::string& n : names) { even(); cells.push_back(put("\0\0", 2)); text(n); }
            cells.push_back(0), even();
            return put(cells.data(), cells.size() * 8);
        };
        text(extra);
        IMAGE_DATA_DIRECTORY lists[IMAGE_NUMBEROF_DIRECTORY_ENTRIES] = {};
        if (!imports.empty()) {
            std::vector<IMAGE_IMPORT_DESCRIPTOR> all;
            for (const auto& [dll, names] : imports) { IMAGE_IMPORT_DESCRIPTOR d = {}; d.Name = text(dll), d.OriginalFirstThunk = d.FirstThunk = namesOf(names); all.push_back(d); }
            all.push_back({}), even();
            lists[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress = put(all.data(), all.size() * sizeof all[0]);
        }
        if (!lateImports.empty()) {
            std::vector<IMAGE_DELAYLOAD_DESCRIPTOR> all;
            for (const auto& [dll, names] : lateImports) { IMAGE_DELAYLOAD_DESCRIPTOR d = {}; d.Attributes.RvaBased = 1, d.DllNameRVA = text(dll), d.ImportNameTableRVA = namesOf(names); all.push_back(d); }
            all.push_back({}), even();
            lists[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress = put(all.data(), all.size() * sizeof all[0]);
        }
        if (!exports.empty()) {
            std::vector<uint32_t> cells;
            for (const std::string& n : exports) cells.push_back(text(n));
            even();
            IMAGE_EXPORT_DIRECTORY d = {};
            d.NumberOfNames = d.NumberOfFunctions = static_cast<DWORD>(cells.size());
            d.AddressOfNames = put(cells.data(), cells.size() * 4);
            even();
            lists[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress = put(&d, sizeof d);
        }
        if (dotNet) lists[IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR].VirtualAddress = kAt;
        while (body.size() % 0x200) body += '\0';

        std::string head(kFile, '\0');
        IMAGE_DOS_HEADER dos = {};
        dos.e_magic = IMAGE_DOS_SIGNATURE, dos.e_lfanew = 0x80;
        IMAGE_NT_HEADERS64 nt = {};
        nt.Signature = IMAGE_NT_SIGNATURE, nt.FileHeader.Machine = machine, nt.FileHeader.NumberOfSections = 1, nt.FileHeader.SizeOfOptionalHeader = sizeof nt.OptionalHeader;
        nt.FileHeader.Characteristics = IMAGE_FILE_DLL | IMAGE_FILE_EXECUTABLE_IMAGE;
        nt.OptionalHeader.Magic = machine == IMAGE_FILE_MACHINE_AMD64 ? IMAGE_NT_OPTIONAL_HDR64_MAGIC : IMAGE_NT_OPTIONAL_HDR32_MAGIC;
        nt.OptionalHeader.SizeOfHeaders = kFile, nt.OptionalHeader.NumberOfRvaAndSizes = IMAGE_NUMBEROF_DIRECTORY_ENTRIES;
        std::memcpy(nt.OptionalHeader.DataDirectory, lists, sizeof lists);
        IMAGE_SECTION_HEADER s = {};
        s.VirtualAddress = kAt, s.PointerToRawData = kFile, s.SizeOfRawData = s.Misc.VirtualSize = static_cast<DWORD>(body.size());
        std::memcpy(head.data(), &dos, sizeof dos), std::memcpy(head.data() + 0x80, &nt, sizeof nt), std::memcpy(head.data() + 0x80 + sizeof nt, &s, sizeof s);
        return head + body;
    }
};

}  // namespace vtest
