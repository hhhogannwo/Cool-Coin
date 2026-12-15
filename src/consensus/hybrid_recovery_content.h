// Copyright (c) 2026 The CoolCoin developers
// Experimental staking recovery content verification.
// Not connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_RECOVERY_CONTENT_H
#define COOLCOIN_CONSENSUS_HYBRID_RECOVERY_CONTENT_H

#include <consensus/hybrid_activation_transition.h>
#include <consensus/hybrid_db_consistency.h>
#include <streams.h>

#include <algorithm>
#include <limits>
#include <set>
#include <utility>

namespace Consensus::Hybrid {

template <typename T>
inline bool EqualHybridRecoveryContent(
    const T& first,
    const T& second)
{
    DataStream a{};
    DataStream b{};

    a << first;
    b << second;

    return a.size() == b.size() &&
           std::equal(a.begin(), a.end(), b.begin());
}

// Requires an independently authenticated previous snapshot
// and independently validated historical staking events.
inline bool CheckHybridRecoveryContent(
    const Consensus::Params& params,
    const HeightStakeSnapshot& previous,
    const uint256& parent,
    int parent_height,
    const uint256& block,
    int height,
    const std::vector<StakeEvent>& events,
    const HeightBlockUndo& recorded_undo,
    const HeightStakeSnapshot& recorded_next)
{
    if (!CheckHybridDBConsistency(
            params, previous, parent, parent_height))
        return false;

    if (!CheckHybridDBConsistency(
            params, recorded_next, block, height))
        return false;

    HeightStakeLedger rebuilt;

    if (previous.initialized &&
        !rebuilt.Restore(previous))
        return false;

    HeightBlockUndo expected_undo;

    if (!ApplyHybridTransition(
            params,
            rebuilt,
            parent,
            parent_height,
            parent,
            block,
            height,
            events,
            expected_undo))
        return false;

    if (!EqualHybridRecoveryContent(
            expected_undo, recorded_undo))
        return false;

    if (!EqualHybridRecoveryContent(
            rebuilt.Snapshot(), recorded_next))
        return false;

    return true;
}


struct HybridRecoveryContentBlock {
    uint256 parent;
    uint256 block;
    int height{0};
    std::vector<StakeEvent> events;
    HeightBlockUndo undo;
    HeightStakeSnapshot next;
};

// Requires independently authenticated block history,
// initial snapshot and validated historical stake events.
inline bool CheckHybridMultiBlockRecovery(
    const Consensus::Params& params,
    const HeightStakeSnapshot& initial,
    const uint256& initial_tip,
    int initial_height,
    const std::vector<HybridRecoveryContentBlock>& blocks,
    const HeightStakeSnapshot& expected_final)
{
    if (!CheckHybridDBConsistency(
            params, initial, initial_tip, initial_height))
        return false;

    HeightStakeSnapshot current = initial;
    uint256 tip = initial_tip;
    int height = initial_height;

    for (const auto& entry : blocks) {
        if (height == std::numeric_limits<int>::max())
            return false;

        if (entry.parent != tip ||
            entry.height != height + 1)
            return false;

        if (!CheckHybridRecoveryContent(
                params,
                current,
                tip,
                height,
                entry.block,
                entry.height,
                entry.events,
                entry.undo,
                entry.next))
            return false;

        current = entry.next;
        tip = entry.block;
        height = entry.height;
    }

    return EqualHybridRecoveryContent(
        current, expected_final);
}

// Requires independently authenticated historical events.
// Verify rollback by replaying the disconnected block.
// Preserve the output if verification fails.
inline bool VerifyHybridRecoveryRollback(
    const Consensus::Params& params,
    const HeightStakeSnapshot& current,
    const uint256& parent,
    int parent_height,
    const uint256& block,
    int height,
    const std::vector<StakeEvent>& events,
    const HeightBlockUndo& undo,
    HeightStakeSnapshot& output)
{
    if (!params.IsHybridActive(height) ||
        !current.initialized ||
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
            params, previous, parent, parent_height))
        return false;

    if (!CheckHybridRecoveryContent(
            params,
            previous,
            parent,
            parent_height,
            block,
            height,
            events,
            undo,
            current))
        return false;

    output = previous;

    return true;
}

// Requires an independently authenticated ancestor snapshot,
// validated block history and authenticated staking events.
// Both competing branches must reproduce their recorded states.
inline bool CheckHybridReorganizationContent(
    const Consensus::Params& params,
    const HeightStakeSnapshot& ancestor,
    const uint256& ancestor_tip,
    int ancestor_height,
    const std::vector<HybridRecoveryContentBlock>& old_branch,
    const std::vector<HybridRecoveryContentBlock>& new_branch,
    const HeightStakeSnapshot& old_snapshot,
    const HeightStakeSnapshot& new_snapshot)
{
    if (!CheckHybridDBConsistency(
            params, ancestor, ancestor_tip, ancestor_height))
        return false;

    if (old_branch.empty() && new_branch.empty())
        return false;

    std::set<uint256> visited;
    visited.insert(ancestor_tip);

    for (const auto& entry : old_branch) {
        if (entry.block.IsNull() ||
            !visited.insert(entry.block).second)
            return false;
    }

    for (const auto& entry : new_branch) {
        if (entry.block.IsNull() ||
            !visited.insert(entry.block).second)
            return false;
    }

    if (!CheckHybridMultiBlockRecovery(
            params,
            ancestor,
            ancestor_tip,
            ancestor_height,
            old_branch,
            old_snapshot))
        return false;

    if (!CheckHybridMultiBlockRecovery(
            params,
            ancestor,
            ancestor_tip,
            ancestor_height,
            new_branch,
            new_snapshot))
        return false;

    HeightStakeSnapshot current = old_snapshot;

    for (auto it = old_branch.rbegin();
         it != old_branch.rend(); ++it) {

        HeightStakeSnapshot previous;

        if (!VerifyHybridRecoveryRollback(
                params,
                current,
                it->parent,
                it->height - 1,
                it->block,
                it->height,
                it->events,
                it->undo,
                previous))
            return false;

        current = std::move(previous);
    }

    return EqualHybridRecoveryContent(
        current, ancestor);
}

} // namespace Consensus::Hybrid

#endif
