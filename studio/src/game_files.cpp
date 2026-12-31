#include "game_files.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cstring>
#include <utility>

#include "miniz.h"

namespace studio {
namespace {

constexpr uint32_t kPage = 4096, kStreamStart = 16;
constexpr uint32_t kPiece = 256 * 1024;  // packed bytes between two questions to `stop`: 3 to 4 ms of unpacking
constexpr const wchar_t* kArchiveNames[2] = {L"levels.rpf", L"data.rpf"};
constexpr uint8_t kArchiveMark[4] = {0x39, 0x46, 0x50, 0x52};
constexpr uint8_t kStreamMark[2] = {0x78, 0xDA};
constexpr size_t kNameAt = 0xA8;

constexpr bool isLetter(wchar_t c) { return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z'); }

// "" for anything that is not on a drive letter.
std::wstring wholePath(const std::wstring& path) {
    if (path.empty()) return {};
    std::wstring full(32768, L'\0');
    const DWORD n = GetFullPathNameW(path.c_str(), static_cast<DWORD>(full.size()), full.data(), nullptr);
    if (n == 0 || n >= full.size()) return {};
    full.resize(n);
    if (full.compare(0, 4, L"\\\\?\\") == 0) full.erase(0, 4);
    if (full.size() < 3 || !isLetter(full[0]) || full[1] != L':' || full[2] != L'\\') return {};
    while (full.size() > 3 && full.back() == L'\\') full.pop_back();
    return full;
}

// "" when nothing is above.
std::wstring folderAbove(const std::wstring& path) {
    const size_t cut = path.rfind(L'\\');
    if (cut == std::wstring::npos || path.size() <= 3) return {};
    return path.substr(0, std::max<size_t>(cut, 3));
}

HANDLE openArchive(const std::wstring& folder, int number) {
    const std::wstring path = folder + (folder.back() == L'\\' ? L"" : L"\\") + kArchiveNames[number];
    const HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, nullptr);
    return file == INVALID_HANDLE_VALUE ? nullptr : file;
}

bool readAt(HANDLE file, uint64_t at, void* to, uint32_t bytes) {
    OVERLAPPED place{};
    place.Offset = static_cast<DWORD>(at);
    place.OffsetHigh = static_cast<DWORD>(at >> 32);
    DWORD got = 0;
    return file && ReadFile(file, to, bytes, &got, &place) && got == bytes;
}

bool onlyZeros(const uint8_t* p, size_t n) { return std::all_of(p, p + n, [](uint8_t b) { return b == 0; }); }

// The name the resource gives itself, in small letters and without its ending (.#ft, .#dr).
std::string nameInside(const Bytes& b) {
    uint64_t pointer = 0;
    if (b.system < kNameAt + sizeof pointer) return {};
    std::memcpy(&pointer, b.structures() + kNameAt, sizeof pointer);
    std::string name;
    for (uint64_t at = pointer - 0x50000000; at < b.system && b.structures()[at] && name.size() < 256; ++at) {
        const char c = static_cast<char>(b.structures()[at]);
        name += c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c;
    }
    return name.substr(0, name.find(".#"));
}

}  // namespace

std::vector<std::wstring> placesToLook(const std::vector<std::wstring>& arguments, const std::vector<std::wstring>& more) {
    std::vector<std::wstring> named, program, run;
    for (size_t i = 1; i < arguments.size(); ++i) {
        const std::wstring& a = arguments[i];
        const std::wstring* next = i + 1 < arguments.size() ? &arguments[i + 1] : nullptr;
        constexpr const wchar_t* option = L"--game-dir";
        constexpr const wchar_t* game = L"game_scarlett_master.exe";
        const size_t optionSize = wcslen(option);
        if (_wcsicmp(a.c_str(), option) == 0 && next) named.push_back(*next);
        else if (_wcsnicmp(a.c_str(), option, optionSize) == 0 && a.size() > optionSize && a[optionSize] == L'=') named.push_back(a.substr(optionSize + 1));
        if (_wcsicmp(a.c_str(), L"run") == 0 && next) run.push_back(*next);
        const size_t slash = a.find_last_of(L"\\/");
        if (_wcsicmp(a.c_str() + (slash == std::wstring::npos ? 0 : slash + 1), game) == 0) program.push_back(folderAbove(wholePath(a)));
    }
    std::vector<std::wstring> out;
    for (const std::vector<std::wstring>* list : {&std::as_const(named), &std::as_const(program), &std::as_const(run), &more})
        for (const std::wstring& path : *list)
            if (std::wstring whole = wholePath(path); !whole.empty() && std::find(out.begin(), out.end(), whole) == out.end()) out.push_back(std::move(whole));
    return out;
}

std::vector<std::wstring> placesOfThisProcess(void* module) {
    std::vector<std::wstring> arguments, more;
    int count = 0;
    if (wchar_t** words = CommandLineToArgvW(GetCommandLineW(), &count)) {
        arguments.assign(words, words + count);
        LocalFree(words);
    }
    std::wstring text(32768, L'\0');
    const auto take = [&](DWORD n) { more.push_back(n < text.size() ? text.substr(0, n) : std::wstring()); };
    take(GetEnvironmentVariableW(L"LARP_GAME_DIR", text.data(), static_cast<DWORD>(text.size())));
    take(GetEnvironmentVariableW(L"VODKA_GAME_DIR", text.data(), static_cast<DWORD>(text.size())));
    for (const HMODULE m : {static_cast<HMODULE>(module), static_cast<HMODULE>(nullptr)}) {
        take(GetModuleFileNameW(m, text.data(), static_cast<DWORD>(text.size())));
        more.back() = folderAbove(more.back());
    }
    take(GetCurrentDirectoryW(static_cast<DWORD>(text.size()), text.data()));
    return placesToLook(arguments, more);
}

std::wstring findGameFolder(const std::vector<std::wstring>& places) {
    for (std::wstring place : places) {
        const UINT drive = GetDriveTypeW(place.substr(0, 3).c_str());
        if (drive == DRIVE_REMOTE || drive == DRIVE_NO_ROOT_DIR) continue;  // a network that does not answer would hold up the menu
        for (int up = 0; up <= 4 && !place.empty(); ++up, place = folderAbove(place))
            if (Archives().open(place)) return place;
    }
    return {};
}

bool Archives::open(const std::wstring& folder) {
    close();
    for (int i = 0; i < 2; ++i) {
        uint8_t mark[4] = {};
        file_[i] = openArchive(folder, i);
        if (!readAt(file_[i], 0, mark, sizeof mark) || std::memcmp(mark, kArchiveMark, sizeof mark) != 0) {
            close();
            return false;
        }
    }
    return true;
}

void Archives::close() {
    for (void*& file : file_) {
        if (file) CloseHandle(file);
        file = nullptr;
    }
}

bool Archives::read(int archive, uint64_t at, void* to, uint32_t bytes) const { return archive >= 0 && archive < 2 && readAt(file_[archive], at, to, bytes); }

bool filesFit(const Archives& archives, const Index& index) {
    for (int archive = 0; archive < 2; ++archive) {
        std::vector<const FileRow*> rows;
        for (int i = 0; i < index.fileCount; ++i)
            if (index.files[i].archive == archive) rows.push_back(&index.files[i]);
        const size_t probes = std::min<size_t>(4, rows.size());
        for (size_t i = 0; i < probes; ++i) {
            const FileRow& row = *rows[probes == 1 ? 0 : i * (rows.size() - 1) / (probes - 1)];
            uint8_t head[18] = {};
            if (!archives.read(archive, uint64_t{row.page} * kPage, head, sizeof head) || !onlyZeros(head, 16) || std::memcmp(head + 16, kStreamMark, 2) != 0) return false;
        }
    }
    return true;
}

uint64_t keyOf(const std::string& name) {  // MurmurHash3 x64_128 with seed 0, the first half
    constexpr uint64_t a = 0x87C37B91114253D5, b = 0x4CF5AD432745937F;
    const auto turn = [](uint64_t x, int r) { return x << r | x >> (64 - r); };
    const auto mix = [](uint64_t k) {
        k = (k ^ k >> 33) * 0xFF51AFD7ED558CCD;
        k = (k ^ k >> 33) * 0xC4CEB9FE1A85EC53;
        return k ^ k >> 33;
    };
    uint64_t h[2] = {}, k[2];
    const size_t n = name.size();
    for (size_t at = 0; at <= n; at += 16) {
        k[0] = k[1] = 0;
        std::memcpy(k, name.data() + at, std::min<size_t>(16, n - at));
        h[0] ^= turn(k[0] * a, 31) * b;
        if (n - at < 16) {  // the end, also an empty one
            h[1] ^= turn(k[1] * b, 33) * a;
            break;
        }
        h[0] = (turn(h[0], 27) + h[1]) * 5 + 0x52DCE729;
        h[1] ^= turn(k[1] * b, 33) * a;
        h[1] = (turn(h[1], 31) + h[0]) * 5 + 0x38495AB5;
    }
    h[0] ^= n, h[1] ^= n;
    h[0] += h[1], h[1] += h[0];
    return mix(h[0]) + mix(h[1]);
}

bool readResource(const Archives& archives, const FileRow& row, Bytes& out, const Stop& stop, std::string& why, uint64_t key) {
    why.clear();
    const auto bad = [&](const char* what) { why = what; return false; };
    const size_t packedSize = row.packed, whole = size_t{row.system} + row.graphics;
    if (packedSize < kStreamStart + sizeof kStreamMark || whole == 0) return bad("nothing in the index");
    const std::unique_ptr<uint8_t[]> packed(new uint8_t[packedSize]);
    for (size_t at = 0; at < packedSize; at += kPiece) {
        if (stop && stop()) return false;
        if (!archives.read(row.archive, uint64_t{row.page} * kPage + at, packed.get() + at, static_cast<uint32_t>(std::min<size_t>(kPiece, packedSize - at)))) return bad("the file ends too early");
    }
    if (!onlyZeros(packed.get(), kStreamStart)) return bad("no model begins at its place");

    out.data.reset(new uint8_t[whole]);  // not cleared: every byte is written below or the resource is refused
    out.system = row.system;
    out.graphics = row.graphics;
    const auto inflater = std::make_unique<tinfl_decompressor>();
    size_t at = kStreamStart, end = at, done = 0;
    while (done < whole) {
        if (packedSize < at + 2 || std::memcmp(packed.get() + at, kStreamMark, 2) != 0) return bad("a part of it is missing");
        const size_t begin = done;
        tinfl_init(inflater.get());
        for (tinfl_status status = TINFL_STATUS_NEEDS_MORE_INPUT; status != TINFL_STATUS_DONE;) {
            if (stop && stop()) return false;
            size_t in = std::min<size_t>(kPiece, packedSize - at), room = whole - done;
            const bool last = in == packedSize - at;
            status = tinfl_decompress(inflater.get(), packed.get() + at, &in, out.data.get() + begin, out.data.get() + done, &room,
                                      TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF | TINFL_FLAG_COMPUTE_ADLER32 | (last ? 0 : TINFL_FLAG_HAS_MORE_INPUT));
            at += in;
            done += room;
            if (status == TINFL_STATUS_ADLER32_MISMATCH) return bad("wrong checksum");
            if (status == TINFL_STATUS_HAS_MORE_OUTPUT) return bad("longer than the index says");
            if (status == TINFL_STATUS_NEEDS_MORE_INPUT ? last : status != TINFL_STATUS_DONE) return bad(status == TINFL_STATUS_FAILED ? "damaged data" : "a stream ends too early");
        }
        end = at;
        at = (at + 15) & ~size_t{15};
    }
    if (end != packedSize) return bad("shorter than the index says");
    if (row.name ? nameInside(out) != row.name : keyOf(nameInside(out)) != key) return bad("another model lies at its place");
    return true;
}

}  // namespace studio
