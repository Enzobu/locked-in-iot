#pragma once

// Door logic without any I/O, driven by loop() with the time and the sensor
// reading, so it never blocks the board (#6) and is tested on the host.

#include <stddef.h>
#include <stdint.h>

#include "protocol.h"

namespace lockedin {

// Debounced door sensor: a new state counts once it has been read without
// interruption for `stableMs`.
class DoorSensor {
public:
    explicit DoorSensor(uint32_t stableMs = 50) : _stableMs(stableMs) {}

    // First reading, at boot: taken as the state without waiting.
    void begin(bool rawOpen, uint64_t nowMs);

    // true when the debounced state has just changed.
    bool update(bool rawOpen, uint64_t nowMs);

    bool isOpen() const { return _open; }

private:
    uint32_t _stableMs;
    bool _open = false;
    bool _candidate = false;
    uint64_t _candidateSince = 0;
};

struct OpenTiming {
    uint32_t pulseMs = 500;   // coil powered
    uint32_t settleMs = 300;  // wait before reading the sensor
    uint32_t retryMs = 1000;  // pause before the next attempt
    uint8_t attempts = 2;
};

// Opening of one door: power the coil, wait, check the sensor, retry. Same
// timings as the original blocking firmware (up to ~2.6 s), without delay().
class OpenSequence {
public:
    explicit OpenSequence(OpenTiming timing = OpenTiming()) : _timing(timing) {}

    // Starts an opening. Returns false (and does nothing) if one is running.
    bool start(bool sensorOpen, uint64_t nowMs);

    // Advances the sequence. Returns true once, when it has just finished;
    // the result is then in status().
    bool tick(bool sensorOpen, uint64_t nowMs);

    bool running() const { return _phase != Phase::Idle && _phase != Phase::Done; }
    bool coilOn() const { return _phase == Phase::Pulse; }
    OpenStatus status() const { return _status; }
    uint8_t attempt() const { return _attempt; }

private:
    enum class Phase { Idle, Pulse, Settle, Pause, Done };

    void beginPulse(uint64_t nowMs);

    OpenTiming _timing;
    Phase _phase = Phase::Idle;
    uint64_t _phaseEndsAt = 0;
    uint8_t _attempt = 0;
    OpenStatus _status = OpenStatus::Failed;
    bool _justFinished = false;
};

// Commands waiting for their door, run one at a time (one coil powered at a
// time). Small: the backend waits 5 s for an answer, a long queue would only
// hold expired commands.
struct PendingCommand {
    char correlationId[kMaxCorrelationIdLength + 1];
    int32_t channel;
    int64_t expiresAt;
};

class CommandQueue {
public:
    static constexpr size_t kCapacity = 4;

    bool push(const char* correlationId, int32_t channel, int64_t expiresAt);
    bool pop(PendingCommand& out);
    size_t size() const { return _count; }
    bool empty() const { return _count == 0; }

private:
    PendingCommand _items[kCapacity] = {};
    size_t _head = 0;
    size_t _count = 0;
};

}  // namespace lockedin
