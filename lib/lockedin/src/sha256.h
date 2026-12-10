#pragma once

// Portable SHA-256 and HMAC-SHA256 (FIPS 180-4, RFC 2104).
//
// The same code runs on the board and in the native tests, so the signature
// check tested on the host is the one flashed on the ESP8266. Inputs are a few
// hundred bytes at most: speed does not matter.

#include <stddef.h>
#include <stdint.h>

namespace lockedin {

constexpr size_t kSha256Size = 32;

class Sha256 {
public:
    Sha256();
    void update(const uint8_t* data, size_t length);
    void update(const char* text);
    void finish(uint8_t digest[kSha256Size]);

private:
    void compress(const uint8_t block[64]);

    uint32_t _state[8];
    uint8_t _buffer[64];
    size_t _bufferLength;
    uint64_t _totalLength;
};

// Streaming HMAC-SHA256: lets the signature be computed field by field,
// without building the signed string in memory.
class HmacSha256 {
public:
    HmacSha256(const uint8_t* key, size_t keyLength);
    void update(const uint8_t* data, size_t length) { _inner.update(data, length); }
    void update(const char* text) { _inner.update(text); }
    void finish(uint8_t mac[kSha256Size]);

private:
    uint8_t _key[64];
    Sha256 _inner;
};

void hmacSha256(const uint8_t* key, size_t keyLength,
                const uint8_t* message, size_t messageLength,
                uint8_t out[kSha256Size]);

// Lowercase hex, `out` must hold 2 * length + 1 characters.
void toHex(const uint8_t* bytes, size_t length, char* out);

}  // namespace lockedin
