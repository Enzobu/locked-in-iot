// Parsing of the server messages and serialization of the board messages,
// against the shapes of docs/locker-websocket.md (backend).

#include <stdio.h>
#include <string.h>
#include <unity.h>

#include "protocol.h"

using namespace lockedin;

namespace {

ServerMessage parse(const char* json) { return parseServerMessage(json, strlen(json)); }

void test_parses_backend_command() {
    ServerMessage m = parse(
        "{\"type\":\"command\",\"correlationId\":\"01939b7e-4a5c-7d2e-9f10-123456789abc\",\"action\":\"open\","
        "\"channel\":2,\"expiresAt\":1796904005,"
        "\"signature\":\"48a143e9bc5c1ee07bec6dc31145a538798304917a64d49fcea8f4e65f80eb80\"}");
    TEST_ASSERT_EQUAL(MessageType::Command, m.type);
    TEST_ASSERT_TRUE(m.command.wellFormed);
    TEST_ASSERT_EQUAL_STRING("01939b7e-4a5c-7d2e-9f10-123456789abc", m.command.correlationId);
    TEST_ASSERT_EQUAL_STRING("open", m.command.action);
    TEST_ASSERT_EQUAL_INT32(2, m.command.channel);
    TEST_ASSERT_EQUAL_INT64(1796904005, m.command.expiresAt);
    TEST_ASSERT_EQUAL_STRING("48a143e9bc5c1ee07bec6dc31145a538798304917a64d49fcea8f4e65f80eb80", m.command.signature);
}

void test_parsing_ignores_whitespace_and_key_order() {
    // The old firmware searched for "\"action\":\"open\"": one space broke it.
    ServerMessage m = parse(
        "{ \"expiresAt\" : 1796904005 , \"channel\" : 7,\n \"action\" : \"open\", \"signature\": \"ab\", "
        "\"correlationId\" : \"c1\", \"type\" : \"command\" }");
    TEST_ASSERT_EQUAL(MessageType::Command, m.type);
    TEST_ASSERT_TRUE(m.command.wellFormed);
    TEST_ASSERT_EQUAL_INT32(7, m.command.channel);
    TEST_ASSERT_EQUAL_STRING("c1", m.command.correlationId);
}

void test_command_with_bad_fields_is_not_well_formed() {
    const char* bad[] = {
        // channel as a string, as a float, missing
        "{\"type\":\"command\",\"correlationId\":\"c1\",\"action\":\"open\",\"channel\":\"2\",\"expiresAt\":10,\"signature\":\"x\"}",
        "{\"type\":\"command\",\"correlationId\":\"c1\",\"action\":\"open\",\"channel\":2.5,\"expiresAt\":10,\"signature\":\"x\"}",
        "{\"type\":\"command\",\"correlationId\":\"c1\",\"action\":\"open\",\"expiresAt\":10,\"signature\":\"x\"}",
        // expiresAt missing or not an integer
        "{\"type\":\"command\",\"correlationId\":\"c1\",\"action\":\"open\",\"channel\":2,\"signature\":\"x\"}",
        "{\"type\":\"command\",\"correlationId\":\"c1\",\"action\":\"open\",\"channel\":2,\"expiresAt\":\"10\",\"signature\":\"x\"}",
        // action missing, correlationId empty or missing
        "{\"type\":\"command\",\"correlationId\":\"c1\",\"channel\":2,\"expiresAt\":10,\"signature\":\"x\"}",
        "{\"type\":\"command\",\"correlationId\":\"\",\"action\":\"open\",\"channel\":2,\"expiresAt\":10,\"signature\":\"x\"}",
        "{\"type\":\"command\",\"action\":\"open\",\"channel\":2,\"expiresAt\":10,\"signature\":\"x\"}",
        // channel beyond 32 bits
        "{\"type\":\"command\",\"correlationId\":\"c1\",\"action\":\"open\",\"channel\":4294967298,\"expiresAt\":10,\"signature\":\"x\"}",
    };
    for (const char* json : bad) {
        ServerMessage m = parse(json);
        TEST_ASSERT_EQUAL_MESSAGE(MessageType::Command, m.type, json);
        TEST_ASSERT_FALSE_MESSAGE(m.command.wellFormed, json);
    }
}

void test_malformed_command_keeps_its_correlation_id() {
    ServerMessage m = parse("{\"type\":\"command\",\"correlationId\":\"c1\",\"action\":\"open\",\"channel\":\"x\"}");
    TEST_ASSERT_FALSE(m.command.wellFormed);
    TEST_ASSERT_EQUAL_STRING("c1", m.command.correlationId);
}

void test_too_long_correlation_id_is_dropped() {
    char json[256];
    char id[kMaxCorrelationIdLength + 2];
    memset(id, 'a', sizeof(id) - 1);
    id[sizeof(id) - 1] = '\0';
    snprintf(json, sizeof(json),
             "{\"type\":\"command\",\"correlationId\":\"%s\",\"action\":\"open\",\"channel\":1,\"expiresAt\":10,"
             "\"signature\":\"x\"}",
             id);
    ServerMessage m = parse(json);
    TEST_ASSERT_FALSE(m.command.wellFormed);
    TEST_ASSERT_EQUAL_STRING("", m.command.correlationId);
}

void test_missing_or_oversized_signature_stays_well_formed_but_empty() {
    // Refused later as invalid_signature, like the backend fake device does.
    ServerMessage m =
        parse("{\"type\":\"command\",\"correlationId\":\"c1\",\"action\":\"open\",\"channel\":1,\"expiresAt\":10}");
    TEST_ASSERT_TRUE(m.command.wellFormed);
    TEST_ASSERT_EQUAL_STRING("", m.command.signature);
}

void test_parses_other_server_messages() {
    ServerMessage welcome = parse("{\"type\":\"welcome\",\"deviceId\":\"dev-device\",\"protocol\":1,\"serverTime\":1796904000}");
    TEST_ASSERT_EQUAL(MessageType::Welcome, welcome.type);
    TEST_ASSERT_EQUAL_INT64(1796904000, welcome.serverTime);

    TEST_ASSERT_EQUAL(MessageType::Ping, parse("{\"type\":\"ping\"}").type);

    ServerMessage error = parse("{\"type\":\"error\",\"error\":\"identify_rejected\"}");
    TEST_ASSERT_EQUAL(MessageType::Error, error.type);
    TEST_ASSERT_EQUAL_STRING("identify_rejected", error.error);

    TEST_ASSERT_EQUAL(MessageType::Other, parse("{\"type\":\"something_new\"}").type);
}

void test_invalid_frames() {
    TEST_ASSERT_EQUAL(MessageType::Invalid, parse("").type);
    TEST_ASSERT_EQUAL(MessageType::Invalid, parse("not json").type);
    TEST_ASSERT_EQUAL(MessageType::Invalid, parse("[1,2]").type);
    TEST_ASSERT_EQUAL(MessageType::Invalid, parse("{\"action\":\"open\"}").type);
    TEST_ASSERT_EQUAL(MessageType::Invalid, parse("{\"type\":3}").type);
    TEST_ASSERT_EQUAL(MessageType::Invalid, parse("{\"type\":\"command\"").type);
}

void test_writes_identify() {
    char out[256];
    size_t n = writeIdentify(out, sizeof(out), "dev-device", "dev-device-fixture-secret", "0.2.0");
    TEST_ASSERT_EQUAL_STRING(
        "{\"type\":\"identify\",\"deviceId\":\"dev-device\",\"secret\":\"dev-device-fixture-secret\",\"firmware\":\"0.2.0\"}",
        out);
    TEST_ASSERT_EQUAL(strlen(out), n);
}

void test_writes_command_results() {
    char out[256];
    writeCommandResult(out, sizeof(out), "c1", 2, OpenStatus::Opened, nullptr);
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"command_result\",\"channel\":2,\"status\":\"opened\",\"correlationId\":\"c1\"}", out);
    writeCommandResult(out, sizeof(out), "c1", 2, OpenStatus::AlreadyOpen, nullptr);
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"command_result\",\"channel\":2,\"status\":\"already_open\",\"correlationId\":\"c1\"}", out);
    writeCommandResult(out, sizeof(out), "c1", 2, OpenStatus::Failed, "jammed");
    TEST_ASSERT_EQUAL_STRING(
        "{\"type\":\"command_result\",\"channel\":2,\"status\":\"failed\",\"error\":\"jammed\",\"correlationId\":\"c1\"}", out);
}

void test_writes_errors() {
    char out[256];
    writeError(out, sizeof(out), "invalid_channel", "c1");
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"error\",\"error\":\"invalid_channel\",\"correlationId\":\"c1\"}", out);
    writeError(out, sizeof(out), "invalid_message", "");
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"error\",\"error\":\"invalid_message\"}", out);
}

void test_escapes_strings() {
    char out[256];
    writeError(out, sizeof(out), "x", "a\"b\\c");
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"error\",\"error\":\"x\",\"correlationId\":\"a\\\"b\\\\c\"}", out);
}

void test_writes_door_events_and_heartbeat() {
    char out[256];
    writeDoorEvent(out, sizeof(out), 3, true);
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"door_opened\",\"channel\":3}", out);
    writeDoorEvent(out, sizeof(out), 3, false);
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"door_closed\",\"channel\":3}", out);
    writePong(out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("{\"type\":\"pong\"}", out);

    DoorState doors[] = {{1, false}, {2, true}};
    writeHeartbeat(out, sizeof(out), doors, 2);
    TEST_ASSERT_EQUAL_STRING(
        "{\"type\":\"heartbeat\",\"doors\":[{\"channel\":1,\"state\":\"closed\"},{\"channel\":2,\"state\":\"open\"}]}", out);
}

void test_writers_report_a_too_small_buffer() {
    char out[10];
    TEST_ASSERT_EQUAL(0, writeDoorEvent(out, sizeof(out), 1, true));
    TEST_ASSERT_EQUAL_STRING("", out);
}

}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_parses_backend_command);
    RUN_TEST(test_parsing_ignores_whitespace_and_key_order);
    RUN_TEST(test_command_with_bad_fields_is_not_well_formed);
    RUN_TEST(test_malformed_command_keeps_its_correlation_id);
    RUN_TEST(test_too_long_correlation_id_is_dropped);
    RUN_TEST(test_missing_or_oversized_signature_stays_well_formed_but_empty);
    RUN_TEST(test_parses_other_server_messages);
    RUN_TEST(test_invalid_frames);
    RUN_TEST(test_writes_identify);
    RUN_TEST(test_writes_command_results);
    RUN_TEST(test_writes_errors);
    RUN_TEST(test_escapes_strings);
    RUN_TEST(test_writes_door_events_and_heartbeat);
    RUN_TEST(test_writers_report_a_too_small_buffer);
    return UNITY_END();
}
