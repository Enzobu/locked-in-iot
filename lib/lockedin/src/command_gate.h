#pragma once

// Decides whether a command received from the server may run, in the order
// required by the backend (docs/locker-websocket.md, #71): well formed, then
// signature, expiry, replay, action, and last the channel, so that nothing is
// revealed about the board to an unsigned command.

#include <stddef.h>
#include <stdint.h>

#include "command_signature.h"
#include "protocol.h"
#include "replay_guard.h"
#include "server_clock.h"

namespace lockedin {

class CommandGate {
public:
    CommandGate(const char* deviceId, const CommandSigner& signer, size_t channelCount)
        : _deviceId(deviceId), _signer(signer), _channelCount(channelCount) {}

    // nullptr when the command is accepted (its id is then remembered),
    // otherwise the error code to send back.
    const char* check(const Command& command, const ServerClock& clock, uint64_t uptimeMs);

private:
    const char* _deviceId;
    const CommandSigner& _signer;
    size_t _channelCount;
    ReplayGuard _replayGuard;
};

}  // namespace lockedin
