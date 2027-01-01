// Copyright (c) 2026 The CoolCoin developers
// Experimental authenticated database transition builder.

#ifndef COOLCOIN_HYBRID_BLOCK_DB_TRANSITION_H
#define COOLCOIN_HYBRID_BLOCK_DB_TRANSITION_H

#include <consensus/hybrid_authenticated_transition.h>
#include <consensus/hybrid_db_transition.h>

namespace Consensus::Hybrid {

// Ordinary block and script validation remains mandatory.
inline bool BuildAuthenticatedBlockDBTransition(
    const Consensus::Params& params,
    const CBlock& block,
    const CCoinsView& parent_utxos,
    const uint256& genesis,
    int parent_height,
    int height,
    const HeightStakeSnapshot& previous,
    HybridDBTransition& output)
{
    HeightStakeLedger ledger;

    if (previous.initialized &&
        !ledger.Restore(previous))
        return false;

    if (!CheckHybridDBConsistency(
            params, previous,
            parent_utxos.GetBestBlock(),
            parent_height))
        return false;

    HeightBlockUndo undo;

    if (!ApplyAuthenticatedHybridBlock(
            params, block, parent_utxos,
            genesis, parent_height, height,
            ledger, undo))
        return false;

    HybridDBTransition candidate;

    candidate.old_tip = parent_utxos.GetBestBlock();
    candidate.new_tip = block.GetHash();
    candidate.previous = previous;
    candidate.next = ledger.Snapshot();
    candidate.added_undo.push_back(undo);

    output = std::move(candidate);
    return true;
}


// Prepare a single-block staking rollback.
// Ordinary UTXO disconnection remains mandatory.
// The caller must obtain the undo record from trusted
// chainstate storage for the block being disconnected.
inline bool BuildHybridRollbackDBTransition(
    const Consensus::Params& params,
    const uint256& block,
    const uint256& parent,
    int height,
    const HeightStakeSnapshot& current,
    const HeightBlockUndo& undo,
    HybridDBTransition& output)
{
    if (height <= 0 ||
        !params.IsHybridActive(height) ||
        block.IsNull() ||
        parent.IsNull() ||
        block == parent ||
        undo.block != block)
        return false;

    if (!CheckHybridDBConsistency(
            params, current, block, height))
        return false;

    HeightStakeLedger ledger;

    if (!ledger.Restore(current))
        return false;

    if (!ledger.Disconnect(undo))
        return false;

    const auto previous = ledger.Snapshot();

    if (!CheckHybridDBConsistency(
            params, previous, parent, height - 1))
        return false;

    HybridDBTransition candidate;

    candidate.old_tip = block;
    candidate.new_tip = parent;
    candidate.previous = current;
    candidate.next = previous;
    candidate.removed_undo.push_back(block);

    if (!ValidateHybridDBTransition(candidate))
        return false;

    output = std::move(candidate);
    return true;
}

} // namespace Consensus::Hybrid

#endif
