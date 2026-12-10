#include "sha256.h"

#include <string.h>

namespace lockedin {

namespace {

const uint32_t kRoundConstants[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

inline uint32_t rotr(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }

}  // namespace

Sha256::Sha256() : _bufferLength(0), _totalLength(0) {
    _state[0] = 0x6a09e667;
    _state[1] = 0xbb67ae85;
    _state[2] = 0x3c6ef372;
    _state[3] = 0xa54ff53a;
    _state[4] = 0x510e527f;
    _state[5] = 0x9b05688c;
    _state[6] = 0x1f83d9ab;
    _state[7] = 0x5be0cd19;
}

void Sha256::compress(const uint8_t block[64]) {
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t(block[i * 4]) << 24) | (uint32_t(block[i * 4 + 1]) << 16) |
               (uint32_t(block[i * 4 + 2]) << 8) | uint32_t(block[i * 4 + 3]);
    }
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint32_t a = _state[0], b = _state[1], c = _state[2], d = _state[3];
    uint32_t e = _state[4], f = _state[5], g = _state[6], h = _state[7];

    for (int i = 0; i < 64; i++) {
        uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
        uint32_t ch = (e & f) ^ (~e & g);
        uint32_t t1 = h + s1 + ch + kRoundConstants[i] + w[i];
        uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t t2 = s0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    _state[0] += a;
    _state[1] += b;
    _state[2] += c;
    _state[3] += d;
    _state[4] += e;
    _state[5] += f;
    _state[6] += g;
    _state[7] += h;
}

void Sha256::update(const uint8_t* data, size_t length) {
    _totalLength += length;
    while (length > 0) {
        size_t take = 64 - _bufferLength;
        if (take > length) {
            take = length;
        }
        memcpy(_buffer + _bufferLength, data, take);
        _bufferLength += take;
        data += take;
        length -= take;
        if (_bufferLength == 64) {
            compress(_buffer);
            _bufferLength = 0;
        }
    }
}

void Sha256::update(const char* text) {
    update(reinterpret_cast<const uint8_t*>(text), strlen(text));
}

void Sha256::finish(uint8_t digest[kSha256Size]) {
    uint64_t bitLength = _totalLength * 8;
    uint8_t pad = 0x80;
    update(&pad, 1);
    uint8_t zero = 0;
    while (_bufferLength != 56) {
        update(&zero, 1);
    }
    uint8_t lengthBytes[8];
    for (int i = 0; i < 8; i++) {
        lengthBytes[i] = uint8_t(bitLength >> (56 - 8 * i));
    }
    update(lengthBytes, 8);

    for (int i = 0; i < 8; i++) {
        digest[i * 4] = uint8_t(_state[i] >> 24);
        digest[i * 4 + 1] = uint8_t(_state[i] >> 16);
        digest[i * 4 + 2] = uint8_t(_state[i] >> 8);
        digest[i * 4 + 3] = uint8_t(_state[i]);
    }
}

HmacSha256::HmacSha256(const uint8_t* key, size_t keyLength) {
    memset(_key, 0, sizeof(_key));
    if (keyLength > sizeof(_key)) {
        Sha256 keyHash;
        keyHash.update(key, keyLength);
        keyHash.finish(_key);
    } else {
        memcpy(_key, key, keyLength);
    }

    uint8_t pad[64];
    for (size_t i = 0; i < sizeof(pad); i++) {
        pad[i] = _key[i] ^ 0x36;
    }
    _inner.update(pad, sizeof(pad));
}

void HmacSha256::finish(uint8_t mac[kSha256Size]) {
    uint8_t innerDigest[kSha256Size];
    _inner.finish(innerDigest);

    uint8_t pad[64];
    for (size_t i = 0; i < sizeof(pad); i++) {
        pad[i] = _key[i] ^ 0x5c;
    }
    Sha256 outer;
    outer.update(pad, sizeof(pad));
    outer.update(innerDigest, sizeof(innerDigest));
    outer.finish(mac);
}

void hmacSha256(const uint8_t* key, size_t keyLength,
                const uint8_t* message, size_t messageLength,
                uint8_t out[kSha256Size]) {
    HmacSha256 mac(key, keyLength);
    mac.update(message, messageLength);
    mac.finish(out);
}

void toHex(const uint8_t* bytes, size_t length, char* out) {
    static const char kDigits[] = "0123456789abcdef";
    for (size_t i = 0; i < length; i++) {
        out[i * 2] = kDigits[bytes[i] >> 4];
        out[i * 2 + 1] = kDigits[bytes[i] & 0x0f];
    }
    out[length * 2] = '\0';
}

}  // namespace lockedin
