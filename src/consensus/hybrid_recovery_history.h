// Copyright (c) 2026 The CoolCoin developers
// Experimental recovery block history validation.
// Not connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_RECOVERY_HISTORY_H
#define COOLCOIN_CONSENSUS_HYBRID_RECOVERY_HISTORY_H

#include <chain.h>
#include <consensus/hybrid_db_transition.h>

namespace Consensus::Hybrid {

inline bool IsValidatedRecoveryBlock(
    const CBlockIndex* index)
{
    if (index == nullptr)
        return false;

    if (index->nHeight < 0)
        return false;

    if (index->nStatus & BLOCK_ASSUMED_VALID)
        return false;

    return index->IsValid(BLOCK_VALID_SCRIPTS);
}

// Caller must hold the appropriate block index lock.
// This checks endpoint identity and validation status,
// not the authenticity of staking events or snapshots.
inline bool CheckHybridRecoveryHistory(
    const HybridDBTransition& transition,
    const CBlockIndex* old_index,
    const CBlockIndex* new_index)
{
    if (!ValidateHybridDBTransition(transition))
        return false;

    if (!IsValidatedRecoveryBlock(old_index) ||
        !IsValidatedRecoveryBlock(new_index))
        return false;

    if (old_index->GetBlockHash() != transition.old_tip ||
        new_index->GetBlockHash() != transition.new_tip)
        return false;

    if (transition.previous.initialized &&
        transition.previous.height !=
            static_cast<uint32_t>(old_index->nHeight))
        return false;

    if (transition.next.initialized &&
        transition.next.height !=
            static_cast<uint32_t>(new_index->nHeight))
        return false;

    return true;
}

} // namespace Consensus::Hybrid

#endif
