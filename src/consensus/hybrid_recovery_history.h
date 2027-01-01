// Copyright (c) 2026 The CoolCoin developers
// Experimental recovery block history validation.
// Not connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_RECOVERY_HISTORY_H
#define COOLCOIN_CONSENSUS_HYBRID_RECOVERY_HISTORY_H

#include <chain.h>
#include <algorithm>
#include <vector>
#include <utility>
#include <consensus/hybrid_db_transition.h>
#include <consensus/hybrid_db_consistency.h>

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

    if (!old_index->phashBlock ||
        !new_index->phashBlock)
        return false;

    if (old_index->GetBlockHash().IsNull() ||
        new_index->GetBlockHash().IsNull())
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


struct HybridRecoveryPath {
    const CBlockIndex* ancestor{nullptr};
    std::vector<const CBlockIndex*> disconnect;
    std::vector<const CBlockIndex*> connect;
};

// Caller must hold cs_main and supply trusted block indexes.
// Preserve the output if ancestry validation fails.
inline bool BuildHybridRecoveryPath(
    const CBlockIndex* old_index,
    const CBlockIndex* new_index,
    HybridRecoveryPath& output)
{
    AssertLockHeld(cs_main);

    if (!IsValidatedRecoveryBlock(old_index) ||
        !IsValidatedRecoveryBlock(new_index))
        return false;

    HybridRecoveryPath candidate;

    const auto valid_parent = [](const CBlockIndex* index)
    {
        return index->nHeight > 0 &&
               IsValidatedRecoveryBlock(index->pprev) &&
               index->pprev->nHeight == index->nHeight - 1;
    };

    while (old_index != new_index) {
        if (old_index->nHeight >= new_index->nHeight) {
            if (!valid_parent(old_index))
                return false;

            candidate.disconnect.push_back(old_index);
            old_index = old_index->pprev;
        } else {
            if (!valid_parent(new_index))
                return false;

            candidate.connect.push_back(new_index);
            new_index = new_index->pprev;
        }
    }

    candidate.ancestor = old_index;

    std::reverse(
        candidate.connect.begin(),
        candidate.connect.end());

    output = std::move(candidate);

    return true;
}


// Verify that journal undo records correspond to the
// independently validated blockchain recovery path.
// This does not authenticate historical staking events.
inline bool CheckHybridRecoveryUndoPath(
    const Consensus::Params& params,
    const HybridDBTransition& transition,
    const CBlockIndex* old_index,
    const CBlockIndex* new_index)
{
    AssertLockHeld(cs_main);

    if (!old_index || !new_index ||
        !old_index->phashBlock ||
        !new_index->phashBlock)
        return false;

    if (!CheckHybridRecoveryHistory(
            transition, old_index, new_index))
        return false;

    if (!CheckHybridDBConsistency(
            params,
            transition.previous,
            transition.old_tip,
            old_index->nHeight) ||
        !CheckHybridDBConsistency(
            params,
            transition.next,
            transition.new_tip,
            new_index->nHeight))
        return false;

    HybridRecoveryPath path;

    if (!BuildHybridRecoveryPath(
            old_index, new_index, path))
        return false;

    std::vector<uint256> expected_removed;
    std::vector<const CBlockIndex*> expected_added;
    std::set<uint256> visited;

    if (!path.ancestor ||
        !path.ancestor->phashBlock ||
        path.ancestor->GetBlockHash().IsNull())
        return false;

    visited.insert(path.ancestor->GetBlockHash());

    for (const auto* index : path.disconnect) {
        if (!index->phashBlock ||
            index->GetBlockHash().IsNull() ||
            !visited.insert(index->GetBlockHash()).second)
            return false;

        if (params.IsHybridActive(index->nHeight))
            expected_removed.push_back(
                index->GetBlockHash());
    }

    for (const auto* index : path.connect) {
        if (!index->phashBlock ||
            index->GetBlockHash().IsNull() ||
            !visited.insert(index->GetBlockHash()).second)
            return false;

        if (params.IsHybridActive(index->nHeight))
            expected_added.push_back(index);
    }

    if (transition.removed_undo != expected_removed ||
        transition.added_undo.size() != expected_added.size())
        return false;

    for (size_t i = 0; i < expected_added.size(); ++i) {
        const auto* index = expected_added[i];
        const auto& undo = transition.added_undo[i];

        if (undo.block != index->GetBlockHash() ||
            !index->pprev ||
            !index->pprev->phashBlock)
            return false;

        HeightStakeSnapshot previous;
        previous.tip = undo.previous_tip;
        previous.height = undo.previous_height;
        previous.initialized = undo.previous_initialized;
        previous.bonds = undo.previous_bonds;
        previous.claims = undo.previous_claims;

        if (!CheckHybridDBConsistency(
                params,
                previous,
                index->pprev->GetBlockHash(),
                index->pprev->nHeight))
            return false;
    }

    return true;
}

} // namespace Consensus::Hybrid

#endif
