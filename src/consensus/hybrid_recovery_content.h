// Copyright (c) 2026 The CoolCoin developers
// Experimental staking recovery content verification.
// Not connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_RECOVERY_CONTENT_H
#define COOLCOIN_CONSENSUS_HYBRID_RECOVERY_CONTENT_H

#include <consensus/hybrid_activation_transition.h>
#include <consensus/hybrid_db_consistency.h>
#include <streams.h>

#include <algorithm>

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

} // namespace Consensus::Hybrid

#endif
