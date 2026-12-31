// A key pair made at run time, for tests of what the project signs (menu/mod_signed.h). It lives in the memory of the test and nowhere
// else: the project's own key is never needed for a test.
#pragma once
#include <windows.h>
#include <bcrypt.h>

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>

#include "../../menu/mod_signed.h"

namespace vtest {

class TestKey {
public:
    TestKey() {
        uint8_t blob[sizeof(BCRYPT_ECCKEY_BLOB) + 64];
        ULONG size = 0;
        if (BCryptOpenAlgorithmProvider(&how_, BCRYPT_ECDSA_P256_ALGORITHM, nullptr, 0) < 0 || BCryptGenerateKeyPair(how_, &key_, 256, 0) < 0 || BCryptFinalizeKeyPair(key_, 0) < 0 ||
            BCryptExportKey(key_, nullptr, BCRYPT_ECCPUBLIC_BLOB, blob, sizeof blob, &size, 0) < 0 || size != sizeof blob)
            throw std::runtime_error("Windows made no key for the test");
        memcpy(public_, blob + sizeof(BCRYPT_ECCKEY_BLOB), 64);
    }
    ~TestKey() {
        if (key_) BCryptDestroyKey(key_);
        if (how_) BCryptCloseAlgorithmProvider(how_, 0);
    }
    TestKey(const TestKey&) = delete;
    TestKey& operator=(const TestKey&) = delete;

    const uint8_t* open() const { return public_; }  // X then Y, 64 bytes
    // The signature over the bytes as the .sig file holds it: 128 hex digits and a line end.
    std::string sign(std::string_view bytes) const {
        uint8_t digest[32], out[64];
        ULONG size = 0;
        if (!vhmods::signedlist::sha256(bytes, digest) || BCryptSignHash(key_, nullptr, digest, sizeof digest, out, sizeof out, &size, 0) < 0 || size != sizeof out)
            throw std::runtime_error("Windows did not sign for the test");
        return vhmods::signedlist::hex(out, sizeof out) + "\n";
    }

private:
    BCRYPT_ALG_HANDLE how_ = nullptr;
    BCRYPT_KEY_HANDLE key_ = nullptr;
    uint8_t public_[64] = {};
};

}  // namespace vtest
