#include "replay_guard.h"

#include <string.h>

namespace lockedin {

bool ReplayGuard::seen(const char* correlationId, int64_t now) const {
    for (const Entry& entry : _entries) {
        if (entry.used && entry.forgetAt >= now && strcmp(entry.id, correlationId) == 0) {
            return true;
        }
    }
    return false;
}

void ReplayGuard::remember(const char* correlationId, int64_t expiresAt, int64_t now) {
    size_t length = strlen(correlationId);
    if (length > kMaxCorrelationIdLength) {
        length = kMaxCorrelationIdLength;
    }

    // A free or forgotten slot, else the one that would be forgotten first.
    Entry* slot = &_entries[0];
    for (Entry& entry : _entries) {
        if (!entry.used || entry.forgetAt < now) {
            slot = &entry;
            break;
        }
        if (entry.forgetAt < slot->forgetAt) {
            slot = &entry;
        }
    }

    memcpy(slot->id, correlationId, length);
    slot->id[length] = '\0';
    int64_t retained = now + kRetentionSeconds;
    slot->forgetAt = expiresAt > retained ? expiresAt : retained;
    slot->used = true;
}

size_t ReplayGuard::size(int64_t now) const {
    size_t count = 0;
    for (const Entry& entry : _entries) {
        if (entry.used && entry.forgetAt >= now) {
            count++;
        }
    }
    return count;
}

}  // namespace lockedin
