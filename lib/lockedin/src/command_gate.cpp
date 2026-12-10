#include "command_gate.h"

#include <string.h>

namespace lockedin {

const char* CommandGate::check(const Command& command, const ServerClock& clock, uint64_t uptimeMs) {
    if (!command.wellFormed) {
        return errors::kInvalidMessage;
    }

    if (!_signer.verify(_deviceId, command.correlationId, command.action, command.channel,
                        command.expiresAt, command.signature)) {
        return errors::kInvalidSignature;
    }

    // Without a "welcome" the time is unknown: refuse rather than guess.
    int64_t now = clock.now(uptimeMs);
    if (!clock.isSynced() || now > command.expiresAt) {
        return errors::kCommandExpired;
    }

    if (_replayGuard.seen(command.correlationId, now)) {
        return errors::kCommandReplayed;
    }
    _replayGuard.remember(command.correlationId, command.expiresAt, now);

    if (strcmp(command.action, "open") != 0) {
        return errors::kUnsupportedAction;
    }

    if (command.channel < 1 || static_cast<size_t>(command.channel) > _channelCount) {
        return errors::kInvalidChannel;
    }

    return nullptr;
}

}  // namespace lockedin
