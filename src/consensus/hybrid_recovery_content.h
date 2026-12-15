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

} // namespace Consensus::Hybrid

#endif
