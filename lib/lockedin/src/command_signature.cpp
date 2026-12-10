#include "command_signature.h"

#include <stdio.h>
#include <string.h>

namespace lockedin {

namespace {

const char kSigningKeyLabel[] = "locked-in/command-signing/v1";
const char kSignatureVersion[] = "v1";

}  // namespace

CommandSigner::CommandSigner(const char* deviceSecret) {
    hmacSha256(reinterpret_cast<const uint8_t*>(deviceSecret), strlen(deviceSecret),
               reinterpret_cast<const uint8_t*>(kSigningKeyLabel), strlen(kSigningKeyLabel),
               _signingKey);
}

void CommandSigner::sign(const char* deviceId, const char* correlationId, const char* action,
                         int32_t channel, int64_t expiresAt, char* out) const {
    char channelText[12];
    snprintf(channelText, sizeof(channelText), "%ld", static_cast<long>(channel));
    char expiresText[24];
    snprintf(expiresText, sizeof(expiresText), "%lld", static_cast<long long>(expiresAt));

    HmacSha256 mac(_signingKey, sizeof(_signingKey));
    mac.update(kSignatureVersion);
    mac.update("\n");
    mac.update(deviceId);
    mac.update("\n");
    mac.update(correlationId);
    mac.update("\n");
    mac.update(action);
    mac.update("\n");
    mac.update(channelText);
    mac.update("\n");
    mac.update(expiresText);

    uint8_t digest[kSha256Size];
    mac.finish(digest);
    toHex(digest, sizeof(digest), out);
}

bool CommandSigner::verify(const char* deviceId, const char* correlationId, const char* action,
                           int32_t channel, int64_t expiresAt, const char* signature) const {
    if (signature == nullptr || strlen(signature) != kSignatureHexLength) {
        return false;
    }
    char expected[kSignatureHexLength + 1];
    sign(deviceId, correlationId, action, channel, expiresAt, expected);

    uint8_t difference = 0;
    for (size_t i = 0; i < kSignatureHexLength; i++) {
        difference |= static_cast<uint8_t>(expected[i] ^ signature[i]);
    }
    return difference == 0;
}

}  // namespace lockedin
