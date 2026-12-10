// Non-blocking door logic (#6): debounced sensor, opening sequence, queue.

#include <unity.h>

#include "door_logic.h"

using namespace lockedin;

namespace {

void test_sensor_debounce() {
    DoorSensor sensor(50);
    sensor.begin(false, 0);
    TEST_ASSERT_FALSE(sensor.isOpen());

    // Bounces shorter than 50 ms are ignored.
    TEST_ASSERT_FALSE(sensor.update(true, 10));
    TEST_ASSERT_FALSE(sensor.update(false, 20));
    TEST_ASSERT_FALSE(sensor.update(true, 30));
    TEST_ASSERT_FALSE(sensor.update(true, 79));
    TEST_ASSERT_FALSE(sensor.isOpen());

    // Stable for 50 ms: reported once.
    TEST_ASSERT_TRUE(sensor.update(true, 80));
    TEST_ASSERT_TRUE(sensor.isOpen());
    TEST_ASSERT_FALSE(sensor.update(true, 500));

    TEST_ASSERT_FALSE(sensor.update(false, 1000));
    TEST_ASSERT_TRUE(sensor.update(false, 1050));
    TEST_ASSERT_FALSE(sensor.isOpen());
}

void test_sensor_initial_state_open() {
    DoorSensor sensor(50);
    sensor.begin(true, 0);
    TEST_ASSERT_TRUE(sensor.isOpen());
    TEST_ASSERT_FALSE(sensor.update(true, 100));
}

void test_open_succeeds_first_attempt() {
    OpenSequence seq;
    TEST_ASSERT_TRUE(seq.start(false, 1000));
    TEST_ASSERT_TRUE(seq.running());
    TEST_ASSERT_TRUE(seq.coilOn());
    TEST_ASSERT_EQUAL_UINT8(1, seq.attempt());

    TEST_ASSERT_FALSE(seq.tick(false, 1499));
    TEST_ASSERT_TRUE(seq.coilOn());
    TEST_ASSERT_FALSE(seq.tick(false, 1500));  // pulse over
    TEST_ASSERT_FALSE(seq.coilOn());
    TEST_ASSERT_FALSE(seq.tick(true, 1799));
    TEST_ASSERT_TRUE(seq.tick(true, 1800));  // checked 300 ms after the pulse
    TEST_ASSERT_EQUAL(OpenStatus::Opened, seq.status());
    TEST_ASSERT_FALSE(seq.running());
    TEST_ASSERT_FALSE(seq.tick(true, 1900));  // reported once
}

void test_open_retries_then_succeeds() {
    OpenSequence seq;
    seq.start(false, 0);
    seq.tick(false, 500);
    TEST_ASSERT_FALSE(seq.tick(false, 800));  // still closed: pause
    TEST_ASSERT_FALSE(seq.coilOn());
    TEST_ASSERT_FALSE(seq.tick(false, 1799));
    TEST_ASSERT_FALSE(seq.tick(false, 1800));  // second pulse
    TEST_ASSERT_TRUE(seq.coilOn());
    TEST_ASSERT_EQUAL_UINT8(2, seq.attempt());
    seq.tick(false, 2300);
    TEST_ASSERT_TRUE(seq.tick(true, 2600));
    TEST_ASSERT_EQUAL(OpenStatus::Opened, seq.status());
}

void test_open_fails_after_two_attempts() {
    OpenSequence seq;
    seq.start(false, 0);
    uint64_t t = 0;
    bool finished = false;
    while (!finished && t < 10000) {
        t += 10;
        finished = seq.tick(false, t);
    }
    TEST_ASSERT_TRUE(finished);
    TEST_ASSERT_EQUAL(OpenStatus::Failed, seq.status());
    TEST_ASSERT_EQUAL_UINT8(2, seq.attempt());
    TEST_ASSERT_FALSE(seq.coilOn());
    // 2 x (500 + 300) + 1000 = 2600 ms, as the original firmware.
    TEST_ASSERT_EQUAL_UINT64(2600, t);
}

void test_already_open_does_not_pulse() {
    OpenSequence seq;
    TEST_ASSERT_TRUE(seq.start(true, 0));
    TEST_ASSERT_FALSE(seq.coilOn());
    TEST_ASSERT_TRUE(seq.tick(true, 0));
    TEST_ASSERT_EQUAL(OpenStatus::AlreadyOpen, seq.status());
    TEST_ASSERT_EQUAL_UINT8(0, seq.attempt());
}

void test_cannot_start_twice() {
    OpenSequence seq;
    TEST_ASSERT_TRUE(seq.start(false, 0));
    TEST_ASSERT_FALSE(seq.start(false, 10));
    TEST_ASSERT_EQUAL_UINT8(1, seq.attempt());
}

void test_restart_after_finish() {
    OpenSequence seq;
    seq.start(true, 0);
    seq.tick(true, 0);
    TEST_ASSERT_TRUE(seq.start(false, 100));
    TEST_ASSERT_TRUE(seq.coilOn());
}

void test_command_queue_fifo_and_capacity() {
    CommandQueue queue;
    TEST_ASSERT_TRUE(queue.empty());
    for (size_t i = 0; i < CommandQueue::kCapacity; i++) {
        TEST_ASSERT_TRUE(queue.push("c", static_cast<int32_t>(i + 1), 100));
    }
    TEST_ASSERT_FALSE(queue.push("full", 9, 100));

    PendingCommand item;
    TEST_ASSERT_TRUE(queue.pop(item));
    TEST_ASSERT_EQUAL_INT32(1, item.channel);
    TEST_ASSERT_TRUE(queue.push("again", 7, 200));
    for (int32_t expected = 2; expected <= 4; expected++) {
        TEST_ASSERT_TRUE(queue.pop(item));
        TEST_ASSERT_EQUAL_INT32(expected, item.channel);
    }
    TEST_ASSERT_TRUE(queue.pop(item));
    TEST_ASSERT_EQUAL_STRING("again", item.correlationId);
    TEST_ASSERT_EQUAL_INT64(200, item.expiresAt);
    TEST_ASSERT_FALSE(queue.pop(item));
}

}  // namespace

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_sensor_debounce);
    RUN_TEST(test_sensor_initial_state_open);
    RUN_TEST(test_open_succeeds_first_attempt);
    RUN_TEST(test_open_retries_then_succeeds);
    RUN_TEST(test_open_fails_after_two_attempts);
    RUN_TEST(test_already_open_does_not_pulse);
    RUN_TEST(test_cannot_start_twice);
    RUN_TEST(test_restart_after_finish);
    RUN_TEST(test_command_queue_fifo_and_capacity);
    return UNITY_END();
}
