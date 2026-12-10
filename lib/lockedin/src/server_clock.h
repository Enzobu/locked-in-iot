#pragma once

// Unix time learnt from the server (welcome.serverTime), used to check the
// expiry of commands. The board needs no NTP for that: the offset between
// the server time and the board uptime is taken at each "welcome".
//
// Uptime is given in milliseconds as a 64-bit value (see Uptime), so the clock
// keeps working past the 49 days after which millis() wraps around.

#include <stdint.h>

namespace lockedin {

// Extends a wrapping 32-bit millisecond counter (millis()) to 64 bits. Must be
// called at least once every 49 days, which loop() does.
class Uptime {
public:
    uint64_t update(uint32_t millisNow) {
        _high += (millisNow < _last) ? (uint64_t(1) << 32) : 0;
        _last = millisNow;
        return _high + millisNow;
    }

private:
    uint64_t _high = 0;
    uint32_t _last = 0;
};

class ServerClock {
public:
    void sync(int64_t serverTime, uint64_t uptimeMs) {
        _offsetMs = serverTime * 1000 - static_cast<int64_t>(uptimeMs);
        _synced = true;
    }

    bool isSynced() const { return _synced; }

    // Unix seconds; 0 if never synced.
    int64_t now(uint64_t uptimeMs) const {
        if (!_synced) {
            return 0;
        }
        int64_t ms = _offsetMs + static_cast<int64_t>(uptimeMs);
        return ms >= 0 ? ms / 1000 : 0;
    }

private:
    int64_t _offsetMs = 0;
    bool _synced = false;
};

}  // namespace lockedin
