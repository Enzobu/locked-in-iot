#pragma once

// Remembers the correlation ids of the commands accepted recently, to refuse
// a command played twice (command_replayed).
//
// An id is kept for kRetentionSeconds after it was accepted (the backend asks
// for at least 60 s), or until its expiry if that is later. A command whose
// expiry has passed is refused anyway, so forgetting it afterwards is safe.
// When the table is full, the entry expiring first is dropped.

#include <stddef.h>
#include <stdint.h>

#include "protocol.h"

namespace lockedin {

class ReplayGuard {
public:
    static constexpr size_t kCapacity = 32;
    static constexpr int64_t kRetentionSeconds = 60;

    bool seen(const char* correlationId, int64_t now) const;
    void remember(const char* correlationId, int64_t expiresAt, int64_t now);
    size_t size(int64_t now) const;

private:
    struct Entry {
        char id[kMaxCorrelationIdLength + 1];
        int64_t forgetAt;
        bool used;
    };

    Entry _entries[kCapacity] = {};
};

}  // namespace lockedin
