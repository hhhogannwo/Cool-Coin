// Copyright (c) 2026 The CoolCoin developers
// Experimental hybrid activation transition.
// Not connected to production chainstate.

#ifndef COOLCOIN_CONSENSUS_HYBRID_ACTIVATION_TRANSITION_H
#define COOLCOIN_CONSENSUS_HYBRID_ACTIVATION_TRANSITION_H

#include <consensus/params.h>
#include <consensus/hybrid_height_ledger.h>
#include <consensus/hybrid_subsidy_schedule.h>
#include <vector>

namespace Consensus::Hybrid {

// Requires trusted parent information and prevalidated stake events.
inline bool ApplyHybridTransition(
    const Consensus::Params& params,
    HeightStakeLedger& ledger,
    const uint256& trusted_parent,
    int parent_height,
    const uint256& candidate_parent,
    const uint256& block,
    int height,
    const std::vector<StakeEvent>& events,
    HeightBlockUndo& undo)
{
    if (params.nHybridActivationHeight <= 0 ||
        !params.IsHybridActive(height) ||
        height <= 0 ||
        parent_height != height - 1 ||
        trusted_parent.IsNull() ||
        candidate_parent != trusted_parent ||
        block.IsNull() ||
        block == trusted_parent)
        return false;

    const auto current = ledger.Snapshot();
    const CAmount pos_budget = ProposedSubsidySplit(
        height, params.nSubsidyHalvingInterval,
        params.nHybridActivationHeight).pos;

    if (height == params.nHybridActivationHeight) {
        if (current.initialized ||
            !current.tip.IsNull() ||
            !current.bonds.empty() ||
            !current.claims.empty())
            return false;

        return ledger.Apply(
            uint256{}, block, height, events, undo, pos_budget);
    }

    if (!current.initialized ||
        current.tip != trusted_parent ||
        current.height != static_cast<uint32_t>(parent_height))
        return false;

    return ledger.Apply(
        trusted_parent, block, height, events, undo, pos_budget);
}

} // namespace Consensus::Hybrid

#endif
