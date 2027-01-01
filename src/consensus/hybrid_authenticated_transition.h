// Copyright (c) 2026 The CoolCoin developers
// Experimental authenticated staking transition.
// Not connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_AUTHENTICATED_TRANSITION_H
#define COOLCOIN_CONSENSUS_HYBRID_AUTHENTICATED_TRANSITION_H

#include <consensus/hybrid_block_auth.h>
#include <consensus/hybrid_activation_transition.h>
#include <consensus/hybrid_db_consistency.h>

#include <limits>
#include <utility>

namespace Consensus::Hybrid {

// Ordinary transaction and script validation remains required.
// Preserve ledger and undo output if authentication fails.
inline bool ApplyAuthenticatedHybridBlock(
    const Consensus::Params& params,
    const CBlock& block,
    const CCoinsView& parent_utxos,
    const uint256& genesis,
    int parent_height,
    int height,
    HeightStakeLedger& ledger,
    HeightBlockUndo& output)
{
    if (parent_height < 0 ||
        parent_height == std::numeric_limits<int>::max() ||
        height != parent_height + 1 ||
        !params.IsHybridActive(height))
        return false;

    const auto parent = parent_utxos.GetBestBlock();
    const auto hash = block.GetHash();

    if (parent.IsNull() ||
        hash.IsNull() ||
        block.hashPrevBlock != parent)
        return false;

    const auto previous = ledger.Snapshot();

    if (!CheckHybridDBConsistency(
            params, previous, parent, parent_height))
        return false;

    std::vector<StakeEvent> events;

    if (!ExtractAuthenticatedStakeEvents(
            block, parent_utxos, ledger, genesis,
            parent_height, height, events))
        return false;

    HeightStakeLedger candidate;

    if (previous.initialized &&
        !candidate.Restore(previous))
        return false;

    HeightBlockUndo undo;

    if (!ApplyHybridTransition(
            params,
            candidate,
            parent,
            parent_height,
            block.hashPrevBlock,
            hash,
            height,
            events,
            undo))
        return false;

    ledger = std::move(candidate);
    output = std::move(undo);

    return true;
}

} // namespace Consensus::Hybrid

#endif
