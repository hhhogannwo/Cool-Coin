// Copyright (c) 2026 The CoolCoin developers
// Experimental database recovery classifier.
// Not connected to production chainstate.

#ifndef COOLCOIN_CONSENSUS_HYBRID_DB_RECOVERY_H
#define COOLCOIN_CONSENSUS_HYBRID_DB_RECOVERY_H

#include <uint256.h>
#include <vector>

namespace Consensus::Hybrid {

enum class HybridRecoveryStatus {
    CLEAN,
    REPLAY_REQUIRED,
    INVALID
};

inline HybridRecoveryStatus ClassifyHybridRecovery(
    const uint256& best_block,
    const std::vector<uint256>& heads)
{
    if (heads.empty()) {
        return best_block.IsNull()
            ? HybridRecoveryStatus::INVALID
            : HybridRecoveryStatus::CLEAN;
    }

    if (!best_block.IsNull() ||
        heads.size() != 2 ||
        heads[0].IsNull() ||
        heads[0] == heads[1]) {
        return HybridRecoveryStatus::INVALID;
    }

    return HybridRecoveryStatus::REPLAY_REQUIRED;
}

} // namespace Consensus::Hybrid

#endif
