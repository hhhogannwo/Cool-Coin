// Copyright (c) 2026 The CoolCoin developers
// Experimental unified chainstate transition.
// Not connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_DB_TRANSITION_H
#define COOLCOIN_CONSENSUS_HYBRID_DB_TRANSITION_H

#include <consensus/hybrid_height_ledger.h>

#include <set>
#include <vector>

namespace Consensus::Hybrid {

struct HybridDBTransition {
    uint256 old_tip;
    uint256 new_tip;

    HeightStakeSnapshot previous;
    HeightStakeSnapshot next;

    std::vector<HeightBlockUndo> added_undo;
    std::vector<uint256> removed_undo;

    SERIALIZE_METHODS(HybridDBTransition, obj)
    {
        READWRITE(
            obj.old_tip,
            obj.new_tip,
            obj.previous,
            obj.next,
            obj.added_undo,
            obj.removed_undo);
    }
};


// Structural validation only. Does not authenticate blocks
// or establish consensus validity.
inline bool ValidateHybridDBTransition(
    const HybridDBTransition& transition)
{
    if (transition.new_tip.IsNull() ||
        transition.old_tip == transition.new_tip)
        return false;

    const auto valid_snapshot = [](
        const HeightStakeSnapshot& snapshot,
        const uint256& tip)
    {
        if (!snapshot.initialized) {
            return snapshot.tip.IsNull() &&
                   snapshot.height == 0 &&
                   snapshot.bonds.empty() &&
                   snapshot.claims.empty();
        }

        if (snapshot.tip != tip || tip.IsNull())
            return false;

        HeightStakeLedger validator;
        return validator.Restore(snapshot);
    };

    if (!valid_snapshot(
            transition.previous,
            transition.old_tip) ||
        !valid_snapshot(
            transition.next,
            transition.new_tip))
        return false;

    std::set<uint256> added;
    std::set<uint256> removed;

    for (const auto& undo : transition.added_undo) {
        if (undo.block.IsNull() ||
            !added.insert(undo.block).second)
            return false;
    }

    for (const auto& block : transition.removed_undo) {
        if (block.IsNull() ||
            !removed.insert(block).second ||
            added.count(block))
            return false;
    }

    return true;
}

} // namespace Consensus::Hybrid

#endif // COOLCOIN_CONSENSUS_HYBRID_DB_TRANSITION_H
