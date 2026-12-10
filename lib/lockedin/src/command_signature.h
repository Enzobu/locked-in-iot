#pragma once

// Command signature, as computed by the backend (CommandSigner, DeviceSecret,
// docs/locker-websocket.md, Enzobu/locked-in-backend#71):
//
//   signing key = HMAC-SHA256(key = device secret, message = "locked-in/command-signing/v1")
//   signature   = hex(HMAC-SHA256(key = signing key bytes,
//                                 message = "v1\n<deviceId>\n<correlationId>\n<action>\n<channel>\n<expiresAt>"))

#include <stddef.h>
#include <stdint.h>

#include "sha256.h"

namespace lockedin {

constexpr size_t kSignatureHexLength = kSha256Size * 2;

class CommandSigner {
public:
    // Derives the signing key from the device secret once, at boot.
    explicit CommandSigner(const char* deviceSecret);

    // Lowercase hex signature, `out` must hold kSignatureHexLength + 1 chars.
    void sign(const char* deviceId, const char* correlationId, const char* action,
              int32_t channel, int64_t expiresAt, char* out) const;

    // Constant-time comparison with the expected signature (case-sensitive,
    // lowercase hex as sent by the backend).
    bool verify(const char* deviceId, const char* correlationId, const char* action,
                int32_t channel, int64_t expiresAt, const char* signature) const;

    const uint8_t* signingKey() const { return _signingKey; }

private:
    uint8_t _signingKey[kSha256Size];
};

}  // namespace lockedin
