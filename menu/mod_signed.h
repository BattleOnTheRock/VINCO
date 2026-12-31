// A list of VINCO's own mods that came later than the program, signed by us. The program knows its mods by their files (menu/mod_grants.h,
// ownModAsBuilt): newer mods beside an older menu would look changed. So an archive of mods brings VINCO\VINCO-MODS.txt and
// VINCO\VINCO-MODS.sig, and the program takes that list beside the one it was built with - when the signature is of our key (menu/mods_key.h)
// and the list does not ask for a newer menu. Nothing else in the mods folder can add to the lists.
//
//   VINCO-MODS 1                     the first line, and the number of this form
//   version 1.1.0.2                  of the mods: three or four numbers. A release of the menu brings <its version>.0
//   menu 1.1.0                       the oldest menu these mods run with
//   mod taxi 14                      a mod and how many files follow
//   file main.lua <SHA-256>          of the file with every line end as LF, as in own_mods_list.h
//
// Every line ends with LF. The signature is over the bytes of the file as they are: 64 bytes, r then s, written as 128 hex digits.
// Windows' own CNG does the work (bcrypt.dll, a system library the program is linked with already). tools/mods_pack.py writes the
// list, tools/sign_mods.py signs it; tests/modsignedtest.cpp runs every refusal with a key made at run time.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace vhmods::signedlist {

inline constexpr char kListName[] = "VINCO-MODS.txt";
inline constexpr char kSignName[] = "VINCO-MODS.sig";
inline constexpr size_t kListMost = 2u << 20, kModsMost = 200, kFilesMost = 20000;

inline bool sha256(std::string_view bytes, uint8_t out[32]) {
    BCRYPT_ALG_HANDLE how = nullptr;
    BCRYPT_HASH_HANDLE sum = nullptr;
    const bool good = BCryptOpenAlgorithmProvider(&how, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0 && BCryptCreateHash(how, &sum, nullptr, 0, nullptr, 0, 0) >= 0 &&
                      BCryptHashData(sum, reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data())), static_cast<ULONG>(bytes.size()), 0) >= 0 && BCryptFinishHash(sum, out, 32, 0) >= 0;
    if (sum) BCryptDestroyHash(sum);
    if (how) BCryptCloseAlgorithmProvider(how, 0);
    return good;
}
inline std::string hex(const uint8_t* bytes, size_t count) {
    std::string out;
    for (size_t i = 0; i < count; ++i) out += "0123456789abcdef"[bytes[i] >> 4], out += "0123456789abcdef"[bytes[i] & 15];
    return out;
}
inline std::string sha256Hex(std::string_view bytes) {
    uint8_t sum[32];
    return sha256(bytes, sum) ? hex(sum, 32) : std::string();
}
// Exactly 2 * count hex digits, small or capital; blanks and line ends around them do not count.
inline bool unhex(std::string_view text, uint8_t* out, size_t count) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.remove_suffix(1);
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    if (text.size() != count * 2) return false;
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) return false;
        out[i / 2] = static_cast<uint8_t>(i % 2 ? out[i / 2] | v : v << 4);
    }
    return true;
}
inline bool noKey(const uint8_t key[64]) {
    for (int i = 0; i < 64; ++i)
        if (key[i]) return false;
    return true;
}
// Is this the signature of the key over these bytes? No key, a damaged one, a signature of another key or over other bytes: no.
inline bool signedBy(const uint8_t key[64], std::string_view message, const uint8_t signature[64]) {
    if (noKey(key)) return false;
    uint8_t digest[32];
    if (!sha256(message, digest)) return false;
    uint8_t blob[sizeof(BCRYPT_ECCKEY_BLOB) + 64];
    BCRYPT_ECCKEY_BLOB head{};
    head.dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC, head.cbKey = 32;
    memcpy(blob, &head, sizeof head), memcpy(blob + sizeof head, key, 64);
    BCRYPT_ALG_HANDLE how = nullptr;
    BCRYPT_KEY_HANDLE with = nullptr;
    const bool good = BCryptOpenAlgorithmProvider(&how, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) >= 0 &&
                      BCryptImportKeyPair(how, nullptr, BCRYPT_ECCPUBLIC_BLOB, &with, blob, sizeof blob, 0) >= 0 &&
                      BCryptVerifySignature(with, nullptr, digest, sizeof digest, const_cast<PUCHAR>(signature), 64, 0) == 0;
    if (with) BCryptDestroyKey(with);
    if (how) BCryptCloseAlgorithmProvider(how, 0);
    return good;
}

// "1.1.0" or "1.1.0.2": three or four numbers up to 9999 with dots, nothing else. -1: not a version. A missing fourth number counts as 0.
inline int64_t versionOf(std::string_view text) {
    int64_t out = 0;
    int parts = 0;
    for (size_t at = 0; at < text.size(); ++parts) {
        const size_t from = at;
        int64_t n = 0;
        while (at < text.size() && text[at] >= '0' && text[at] <= '9' && at - from < 4) n = n * 10 + (text[at++] - '0');
        if (at == from || parts >= 4) return -1;
        out = out << 16 | n;
        if (at == text.size()) { ++parts; break; }
        if (text[at++] != '.' || at == text.size()) return -1;
    }
    if (parts < 3 || parts > 4) return -1;
    return parts == 3 ? out << 16 : out;
}

// A folder of a mod: small letters, digits and hyphens, as cmake/own_mods_list.cmake asks.
inline bool modName(std::string_view name) {
    if (name.empty() || name.size() > 64 || name[0] == '-') return false;
    for (const char c : name)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
    return true;
}
// A file in a mod's folder: letters, digits, _ . - in every part, / between the parts; no part of dots only, none that ends with a dot
// or a blank (Windows cuts those off, and the name would mean another file), at most 8 parts and 200 signs.
inline bool filePath(std::string_view path) {
    if (path.empty() || path.size() > 200) return false;
    int parts = 0;
    for (size_t at = 0; at <= path.size(); ++parts) {
        const size_t end = (std::min)(path.find('/', at), path.size());
        const std::string_view part = path.substr(at, end - at);
        if (part.empty() || part.back() == '.' || part.find_first_not_of('.') == std::string_view::npos) return false;
        for (const char c : part)
            if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-')) return false;
        at = end + 1;
    }
    return parts <= 8;
}
inline bool sumText(std::string_view sum) {
    if (sum.size() != 64) return false;
    for (const char c : sum)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

struct List {
    struct File { std::string path, sum; };
    struct Mod { std::string folder, sum; size_t first = 0, count = 0; };  // sum: over the lines "<path>\n<sum>\n" of its files, as the build's list has it
    std::string version, menu;
    std::vector<Mod> mods;
    std::vector<File> files;  // of all mods, one after the other
};

// The text of a list, read strictly: a line that is not as the form says makes the whole list worthless.
inline bool parse(std::string_view text, List* out, std::string* why) {
    *out = {};
    const auto bad = [&](const char* what) { return *out = {}, *why = what, false; };
    if (text.size() > kListMost) return bad("the list is too long");
    size_t at = 0, left = 0;  // left: files the mod in work still waits for
    int line = 0;
    std::string listing;
    while (at < text.size()) {
        const size_t end = text.find('\n', at);
        if (end == std::string_view::npos) return bad("the last line of the list is cut off");
        const std::string_view row = text.substr(at, end - at);
        at = end + 1, ++line;
        const size_t blank = row.find(' ');
        const std::string_view word = row.substr(0, blank), rest = blank == std::string_view::npos ? std::string_view() : row.substr(blank + 1);
        if (line == 1) {
            if (row != "VINCO-MODS 1") return bad("this is no list of mods, or one of a later form");
        } else if (line == 2) {
            if (word != "version" || versionOf(rest) < 0) return bad("the list names no version of the mods");
            out->version = rest;
        } else if (line == 3) {
            if (word != "menu" || versionOf(rest) < 0 || std::count(rest.begin(), rest.end(), '.') != 2) return bad("the list does not say which menu it needs");
            out->menu = rest;
        } else if (word == "mod" && !left) {
            const size_t gap = rest.find(' ');
            const std::string_view folder = rest.substr(0, gap), count = gap == std::string_view::npos ? std::string_view() : rest.substr(gap + 1);
            size_t n = 0;
            for (const char c : count) n = c >= '0' && c <= '9' && n < kFilesMost ? n * 10 + static_cast<size_t>(c - '0') : kFilesMost + 1;
            if (!modName(folder) || count.empty() || n == 0 || n > kFilesMost || out->mods.size() >= kModsMost || out->files.size() + n > kFilesMost) return bad("a line of the list names no mod");
            for (const List::Mod& m : out->mods)
                if (m.folder == folder) return bad("the list names a mod twice");
            out->mods.push_back({std::string(folder), {}, out->files.size(), n});
            left = n, listing.clear();
        } else if (word == "file" && left) {
            const size_t gap = rest.find(' ');
            const std::string_view path = rest.substr(0, gap), sum = gap == std::string_view::npos ? std::string_view() : rest.substr(gap + 1);
            if (!filePath(path) || !sumText(sum)) return bad("a line of the list names no file");
            out->files.push_back({std::string(path), std::string(sum)});
            (listing += path) += "\n", (listing += sum) += "\n";
            if (!--left) out->mods.back().sum = sha256Hex(listing);
        } else {
            return bad("a line of the list is not understood");
        }
    }
    if (line < 3 || left) return bad("the list is cut off");
    if (out->mods.empty()) return bad("the list names no mod");
    return why->clear(), true;
}

// The list and its signature as they were read from the disk, against a key. The answer is the list only when everything holds.
inline bool accept(const uint8_t key[64], std::string_view text, std::string_view signature, std::string_view menuHere, List* out, std::string* why) {
    *out = {};
    uint8_t sig[64];
    if (noKey(key)) return *why = "this version takes no signed list", false;
    if (!unhex(signature, sig, 64) || !signedBy(key, text, sig)) return *why = "its signature is not ours", false;
    if (!parse(text, out, why)) return false;
    if (versionOf(out->menu) > versionOf(menuHere)) {
        *why = "it needs VINCO " + out->menu + " or newer";
        return *out = {}, false;
    }
    return true;
}

}  // namespace vhmods::signedlist
