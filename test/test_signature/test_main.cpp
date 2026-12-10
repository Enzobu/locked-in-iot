// SHA-256, HMAC and command signature. The signature vectors were produced by
// the backend PHP code itself (DeviceSecret::signingKey, CommandSigner::sign
// of Enzobu/locked-in-backend, dev branch after #129); the first one is the
// vector published in its docs/locker-websocket.md.

#include <string.h>
#include <unity.h>

#include "command_signature.h"
#include "sha256.h"

using namespace lockedin;

namespace {

void hexOf(const uint8_t* bytes, size_t length, char* out) { toHex(bytes, length, out); }

void test_sha256_known_answers() {
    struct {
        const char* input;
        const char* digest;
    } cases[] = {
        {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
        {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
        {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
         "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"},
        // Backend: SHA-256 of the fixture secret, as stored.
        {"dev-device-fixture-secret", "ba12c61906ba85a85a4e1cd127fd344a06545f21ab1c0dddc98a81d9c54b45a9"},
    };
    for (const auto& c : cases) {
        Sha256 hash;
        hash.update(c.input);
        uint8_t digest[kSha256Size];
        hash.finish(digest);
        char hex[65];
        hexOf(digest, sizeof(digest), hex);
        TEST_ASSERT_EQUAL_STRING(c.digest, hex);
    }
}

void test_sha256_million_a_in_chunks() {
    Sha256 hash;
    uint8_t chunk[1000];
    memset(chunk, 'a', sizeof(chunk));
    for (int i = 0; i < 1000; i++) {
        hash.update(chunk, sizeof(chunk));
    }
    uint8_t digest[kSha256Size];
    hash.finish(digest);
    char hex[65];
    hexOf(digest, sizeof(digest), hex);
    TEST_ASSERT_EQUAL_STRING("cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", hex);
}

void test_hmac_rfc4231() {
    // Test case 2 (short key) and test case 6 (131-byte key, hashed first).
    uint8_t mac[kSha256Size];
    char hex[65];
    const char* key2 = "Jefe";
    const char* data2 = "what do ya want for nothing?";
    hmacSha256(reinterpret_cast<const uint8_t*>(key2), strlen(key2), reinterpret_cast<const uint8_t*>(data2),
               strlen(data2), mac);
    hexOf(mac, sizeof(mac), hex);
    TEST_ASSERT_EQUAL_STRING("5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843", hex);

    uint8_t key6[131];
    memset(key6, 0xaa, sizeof(key6));
    const char* data6 = "Test Using Larger Than Block-Size Key - Hash Key First";
    hmacSha256(key6, sizeof(key6), reinterpret_cast<const uint8_t*>(data6), strlen(data6), mac);
    hexOf(mac, sizeof(mac), hex);
    TEST_ASSERT_EQUAL_STRING("60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54", hex);
}

struct BackendVector {
    const char* secret;
    const char* deviceId;
    const char* correlationId;
    const char* action;
    int32_t channel;
    int64_t expiresAt;
    const char* signingKey;
    const char* signature;
};

// Generated with the backend PHP classes (see the header comment).
const BackendVector kBackendVectors[] = {
    {"dev-device-fixture-secret", "dev-device", "01939b7e-4a5c-7d2e-9f10-123456789abc", "open", 2, 1796904005,
     "549c1964e857a071a1ada117d623f83742dd175530c7003e60ff25532f2bdf37",
     "48a143e9bc5c1ee07bec6dc31145a538798304917a64d49fcea8f4e65f80eb80"},
    {"bay-2-board-1-fixture-secret", "bay-2-board-1", "019a0000-0000-7000-8000-000000000001", "open", 1, 1800000000,
     "88b285a5f75f58b27a7953be527ba28d040eab58636c2d30ab90e8676367123a",
     "0e61c402fe5a2618616b7e38046717ef621151c25d014081a8de8062924dc87d"},
    {"Zx3_kq-9AbCdEfGhIjKlMnOpQrStUvWxYz0123456789", "board.A:01", "c0ffee00-1234-4abc-8def-0123456789ab", "open", 8,
     2000000123, "5b1cc89ea7e0d54c43d1e17e95d4f1cac701bb1ba7f7f2f80fe84d1e1472a959",
     "8f48b285735734d4ef02a1f498d1d2284c7f74e50bea1b093da8b0237e048a33"},
    // 80-character secret: longer than an HMAC block, hashed first.
    {"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789ABCDEF", "x", "id", "open", 64, 1,
     "402e39ebee9f07dc8a17727a0024894c60faf623d6e892dbbe7c236fe637f21b",
     "2642c5f0abea7a0562863e177b93f9487c869b5699a978f7728e8d708078e4d8"},
};

void test_signing_key_matches_backend() {
    for (const auto& v : kBackendVectors) {
        CommandSigner signer(v.secret);
        char hex[65];
        hexOf(signer.signingKey(), kSha256Size, hex);
        TEST_ASSERT_EQUAL_STRING(v.signingKey, hex);
    }
}

void test_signature_matches_backend() {
    for (const auto& v : kBackendVectors) {
        CommandSigner signer(v.secret);
        char signature[kSignatureHexLength + 1];
        signer.sign(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt, signature);
        TEST_ASSERT_EQUAL_STRING(v.signature, signature);
        TEST_ASSERT_TRUE(signer.verify(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt, v.signature));
    }
}

void test_verify_rejects_any_changed_field() {
    const BackendVector& v = kBackendVectors[0];
    CommandSigner signer(v.secret);
    TEST_ASSERT_FALSE(signer.verify("other-device", v.correlationId, v.action, v.channel, v.expiresAt, v.signature));
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, "01939b7e-4a5c-7d2e-9f10-123456789abd", v.action, v.channel,
                                    v.expiresAt, v.signature));
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, v.correlationId, "close", v.channel, v.expiresAt, v.signature));
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, v.correlationId, v.action, 1, v.expiresAt, v.signature));
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt + 1, v.signature));

    CommandSigner otherSecret("another-secret-of-the-board");
    TEST_ASSERT_FALSE(otherSecret.verify(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt, v.signature));
}

void test_verify_rejects_malformed_signatures() {
    const BackendVector& v = kBackendVectors[0];
    CommandSigner signer(v.secret);
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt, nullptr));
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt, ""));
    // Truncated, uppercase, extended.
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt,
                                    "48a143e9bc5c1ee07bec6dc31145a538798304917a64d49fcea8f4e65f80eb8"));
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt,
                                    "48A143E9BC5C1EE07BEC6DC31145A538798304917A64D49FCEA8F4E65F80EB80"));
    TEST_ASSERT_FALSE(signer.verify(v.deviceId, v.correlationId, v.action, v.channel, v.expiresAt,
                                    "48a143e9bc5c1ee07bec6dc31145a538798304917a64d49fcea8f4e65f80eb800"));
}

}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_sha256_known_answers);
    RUN_TEST(test_sha256_million_a_in_chunks);
    RUN_TEST(test_hmac_rfc4231);
    RUN_TEST(test_signing_key_matches_backend);
    RUN_TEST(test_signature_matches_backend);
    RUN_TEST(test_verify_rejects_any_changed_field);
    RUN_TEST(test_verify_rejects_malformed_signatures);
    return UNITY_END();
}
