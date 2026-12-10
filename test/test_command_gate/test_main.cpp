// Checks applied to a command before it runs (#5): signature, expiry, replay,
// action and channel, in the order required by the backend.

#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "command_gate.h"
#include "replay_guard.h"
#include "server_clock.h"

using namespace lockedin;

namespace {

const char* kDeviceId = "dev-device";
const char* kSecret = "dev-device-fixture-secret";
const int64_t kServerTime = 1796904000;

Command makeCommand(const CommandSigner& signer, const char* correlationId, int32_t channel, int64_t expiresAt,
                    const char* action = "open") {
    Command command;
    memset(&command, 0, sizeof(command));
    strcpy(command.correlationId, correlationId);
    strcpy(command.action, action);
    command.channel = channel;
    command.expiresAt = expiresAt;
    command.wellFormed = true;
    signer.sign(kDeviceId, correlationId, action, channel, expiresAt, command.signature);
    return command;
}

struct Fixture {
    CommandSigner signer{kSecret};
    CommandGate gate{kDeviceId, signer, 2};
    ServerClock clock;
    uint64_t uptime = 120000;

    Fixture() { clock.sync(kServerTime, uptime); }
};

void test_accepts_the_backend_test_vector() {
    // docs/locker-websocket.md: channel 2, expiresAt 1796904005, known signature.
    Fixture f;
    Command command = makeCommand(f.signer, "01939b7e-4a5c-7d2e-9f10-123456789abc", 2, 1796904005);
    TEST_ASSERT_EQUAL_STRING("48a143e9bc5c1ee07bec6dc31145a538798304917a64d49fcea8f4e65f80eb80", command.signature);
    TEST_ASSERT_NULL(f.gate.check(command, f.clock, f.uptime));
}

void test_refuses_malformed_command_first() {
    Fixture f;
    Command command = makeCommand(f.signer, "c1", 9, kServerTime - 100);
    command.wellFormed = false;
    TEST_ASSERT_EQUAL_STRING("invalid_message", f.gate.check(command, f.clock, f.uptime));
}

void test_refuses_bad_signature_before_anything_else() {
    Fixture f;
    // Expired, unknown channel, but forged: the signature is reported.
    Command command = makeCommand(f.signer, "c1", 9, kServerTime - 100);
    command.signature[0] = command.signature[0] == 'a' ? 'b' : 'a';
    TEST_ASSERT_EQUAL_STRING("invalid_signature", f.gate.check(command, f.clock, f.uptime));

    Command otherBoard = makeCommand(f.signer, "c2", 1, kServerTime + 5);
    CommandSigner otherSigner("another-board-secret-value");
    otherSigner.sign(kDeviceId, "c2", "open", 1, kServerTime + 5, otherBoard.signature);
    TEST_ASSERT_EQUAL_STRING("invalid_signature", f.gate.check(otherBoard, f.clock, f.uptime));

    Command unsigned_ = makeCommand(f.signer, "c3", 1, kServerTime + 5);
    unsigned_.signature[0] = '\0';
    TEST_ASSERT_EQUAL_STRING("invalid_signature", f.gate.check(unsigned_, f.clock, f.uptime));
}

void test_signature_binds_the_channel() {
    Fixture f;
    Command command = makeCommand(f.signer, "c1", 1, kServerTime + 5);
    command.channel = 2;
    TEST_ASSERT_EQUAL_STRING("invalid_signature", f.gate.check(command, f.clock, f.uptime));
}

void test_expiry() {
    Fixture f;
    // Valid up to and including the second of expiresAt.
    TEST_ASSERT_NULL(f.gate.check(makeCommand(f.signer, "c1", 1, kServerTime), f.clock, f.uptime));
    TEST_ASSERT_EQUAL_STRING("command_expired",
                             f.gate.check(makeCommand(f.signer, "c2", 1, kServerTime - 1), f.clock, f.uptime));

    // Time moves with the uptime after "welcome".
    Command later = makeCommand(f.signer, "c3", 1, kServerTime + 5);
    TEST_ASSERT_EQUAL_STRING("command_expired", f.gate.check(later, f.clock, f.uptime + 6000));
}

void test_refuses_everything_before_welcome() {
    CommandSigner signer(kSecret);
    CommandGate gate(kDeviceId, signer, 2);
    ServerClock neverSynced;
    TEST_ASSERT_EQUAL_STRING("command_expired",
                             gate.check(makeCommand(signer, "c1", 1, kServerTime + 5), neverSynced, 1000));
}

void test_refuses_replay() {
    Fixture f;
    Command command = makeCommand(f.signer, "c1", 1, kServerTime + 5);
    TEST_ASSERT_NULL(f.gate.check(command, f.clock, f.uptime));
    TEST_ASSERT_EQUAL_STRING("command_replayed", f.gate.check(command, f.clock, f.uptime + 1000));
}

void test_unsupported_action_then_channel() {
    Fixture f;
    TEST_ASSERT_EQUAL_STRING("unsupported_action",
                             f.gate.check(makeCommand(f.signer, "c1", 1, kServerTime + 5, "close"), f.clock, f.uptime));
    TEST_ASSERT_EQUAL_STRING("invalid_channel",
                             f.gate.check(makeCommand(f.signer, "c2", 3, kServerTime + 5), f.clock, f.uptime));
    TEST_ASSERT_EQUAL_STRING("invalid_channel",
                             f.gate.check(makeCommand(f.signer, "c3", 0, kServerTime + 5), f.clock, f.uptime));
    TEST_ASSERT_EQUAL_STRING("invalid_channel",
                             f.gate.check(makeCommand(f.signer, "c4", -1, kServerTime + 5), f.clock, f.uptime));
    // Database ids of lockers (the old protocol) are not channels.
    TEST_ASSERT_EQUAL_STRING("invalid_channel",
                             f.gate.check(makeCommand(f.signer, "c5", 42, kServerTime + 5), f.clock, f.uptime));
}

void test_replay_guard_retention_and_capacity() {
    ReplayGuard guard;
    guard.remember("a", 100, 100);
    TEST_ASSERT_TRUE(guard.seen("a", 100));
    TEST_ASSERT_TRUE(guard.seen("a", 160));   // kept 60 s
    TEST_ASSERT_FALSE(guard.seen("a", 161));  // then forgotten
    TEST_ASSERT_FALSE(guard.seen("b", 100));

    // An expiry later than the retention keeps the id until the expiry.
    guard.remember("long", 1000, 100);
    TEST_ASSERT_TRUE(guard.seen("long", 999));

    // Full table: the entry forgotten first goes, the others stay.
    ReplayGuard full;
    char id[8];
    for (size_t i = 0; i < ReplayGuard::kCapacity; i++) {
        snprintf(id, sizeof(id), "id%u", static_cast<unsigned>(i));
        full.remember(id, 0, 100 + static_cast<int64_t>(i));
    }
    TEST_ASSERT_EQUAL(ReplayGuard::kCapacity, full.size(110));
    full.remember("new", 0, 140);
    TEST_ASSERT_TRUE(full.seen("new", 140));
    TEST_ASSERT_FALSE(full.seen("id0", 140));
    TEST_ASSERT_TRUE(full.seen("id1", 140));
}

void test_server_clock_and_uptime() {
    ServerClock clock;
    TEST_ASSERT_FALSE(clock.isSynced());
    TEST_ASSERT_EQUAL_INT64(0, clock.now(5000));
    clock.sync(1000, 5000);
    TEST_ASSERT_EQUAL_INT64(1000, clock.now(5000));
    TEST_ASSERT_EQUAL_INT64(1001, clock.now(6000));
    TEST_ASSERT_EQUAL_INT64(1000, clock.now(5999));

    Uptime uptime;
    TEST_ASSERT_EQUAL_UINT64(10, uptime.update(10));
    TEST_ASSERT_EQUAL_UINT64(0xFFFFFFF0ull, uptime.update(0xFFFFFFF0u));
    // millis() wraps after ~49.7 days: the uptime keeps growing.
    TEST_ASSERT_EQUAL_UINT64(0x100000005ull, uptime.update(5));
}

}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_accepts_the_backend_test_vector);
    RUN_TEST(test_refuses_malformed_command_first);
    RUN_TEST(test_refuses_bad_signature_before_anything_else);
    RUN_TEST(test_signature_binds_the_channel);
    RUN_TEST(test_expiry);
    RUN_TEST(test_refuses_everything_before_welcome);
    RUN_TEST(test_refuses_replay);
    RUN_TEST(test_unsupported_action_then_channel);
    RUN_TEST(test_replay_guard_retention_and_capacity);
    RUN_TEST(test_server_clock_and_uptime);
    return UNITY_END();
}
