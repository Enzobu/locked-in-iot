#include "door_logic.h"

#include <string.h>

namespace lockedin {

void DoorSensor::begin(bool rawOpen, uint64_t nowMs) {
    _open = rawOpen;
    _candidate = rawOpen;
    _candidateSince = nowMs;
}

bool DoorSensor::update(bool rawOpen, uint64_t nowMs) {
    if (rawOpen != _candidate) {
        _candidate = rawOpen;
        _candidateSince = nowMs;
        return false;
    }
    if (_candidate != _open && nowMs - _candidateSince >= _stableMs) {
        _open = _candidate;
        return true;
    }
    return false;
}

bool OpenSequence::start(bool sensorOpen, uint64_t nowMs) {
    if (running()) {
        return false;
    }
    _attempt = 0;
    _justFinished = false;
    if (sensorOpen) {
        _status = OpenStatus::AlreadyOpen;
        _phase = Phase::Done;
        _justFinished = true;
        return true;
    }
    beginPulse(nowMs);
    return true;
}

void OpenSequence::beginPulse(uint64_t nowMs) {
    _attempt++;
    _phase = Phase::Pulse;
    _phaseEndsAt = nowMs + _timing.pulseMs;
}

bool OpenSequence::tick(bool sensorOpen, uint64_t nowMs) {
    if (_justFinished) {
        _justFinished = false;
        return true;
    }
    if (!running() || nowMs < _phaseEndsAt) {
        return false;
    }

    switch (_phase) {
        case Phase::Pulse:
            _phase = Phase::Settle;
            _phaseEndsAt = nowMs + _timing.settleMs;
            return false;

        case Phase::Settle:
            if (sensorOpen) {
                _status = OpenStatus::Opened;
                _phase = Phase::Done;
                return true;
            }
            if (_attempt >= _timing.attempts) {
                _status = OpenStatus::Failed;
                _phase = Phase::Done;
                return true;
            }
            _phase = Phase::Pause;
            _phaseEndsAt = nowMs + _timing.retryMs;
            return false;

        case Phase::Pause:
            beginPulse(nowMs);
            return false;

        default:
            return false;
    }
}

bool CommandQueue::push(const char* correlationId, int32_t channel, int64_t expiresAt) {
    if (_count == kCapacity) {
        return false;
    }
    PendingCommand& item = _items[(_head + _count) % kCapacity];
    size_t length = strlen(correlationId);
    if (length > kMaxCorrelationIdLength) {
        length = kMaxCorrelationIdLength;
    }
    memcpy(item.correlationId, correlationId, length);
    item.correlationId[length] = '\0';
    item.channel = channel;
    item.expiresAt = expiresAt;
    _count++;
    return true;
}

bool CommandQueue::pop(PendingCommand& out) {
    if (_count == 0) {
        return false;
    }
    out = _items[_head];
    _head = (_head + 1) % kCapacity;
    _count--;
    return true;
}

}  // namespace lockedin
