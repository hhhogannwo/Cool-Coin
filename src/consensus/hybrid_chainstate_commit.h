// Copyright (c) 2026 The CoolCoin developers

#ifndef COOLCOIN_HYBRID_CHAINSTATE_COMMIT_H
#define COOLCOIN_HYBRID_CHAINSTATE_COMMIT_H

#include <coins.h>
#include <consensus/hybrid_subsidy_schedule.h>
#include <consensus/hybrid_coinbase_payouts.h>
#include <consensus/hybrid_block_db_transition.h>
#include <txdb.h>
#include <consensus/hybrid_db_transition.h>

namespace Consensus::Hybrid {

// Caller must hold exclusive chainstate access and
// independently authenticate the block transition.
// Any failure after journal creation requires recovery.
inline bool CommitHybridChainstate(
    CCoinsViewDB& db,
    CCoinsViewCache& cache,
    const HybridDBTransition& transition,
    const CCoinsViewErrorCatcher* catcher = nullptr)
{
    if (catcher) {
        if (!catcher->HasDirectDatabase(db) ||
            !cache.HasDirectBackingView(*catcher))
            return false;
    } else if (!cache.HasDirectBackingView(db)) {
        return false;
    }

    if (!ValidateHybridDBTransition(transition))
        return false;

    if (db.HasPendingHybridTransition())
        return false;

    if (!db.GetHeadBlocks().empty())
        return false;

    if (db.GetBestBlock() != transition.old_tip)
        return false;

    if (cache.GetBestBlock() != transition.new_tip)
        return false;

    if (!db.BeginStakeTransition(transition))
        return false;

    return cache.FlushHybrid(transition);
}


// Prepare an authenticated transition against the
// persisted parent chainstate without modifying storage.
inline bool PrepareHybridConnect(
    CCoinsViewDB& db,
    const Consensus::Params& params,
    const CBlock& block,
    const uint256& genesis,
    int height,
    HybridDBTransition& output)
{
    if (height <= 0 ||
        !params.IsHybridActive(height) ||
        db.HasPendingHybridTransition() ||
        !db.GetHeadBlocks().empty() ||
        db.GetBestBlock() != block.hashPrevBlock)
        return false;

    HeightStakeSnapshot previous;

    const auto result = db.ReadStakeSnapshot(previous);

    if (result == HybridStorageReadResult::MISSING) {
        if (params.IsHybridActive(height - 1))
            return false;
        previous = HeightStakeSnapshot{};
    } else if (result != HybridStorageReadResult::FOUND) {
        return false;
    }

    return BuildAuthenticatedBlockDBTransition(
        params, block, db, genesis,
        height - 1, height, previous, output);
}

// Load trusted undo data and prepare a rollback
// without modifying the persisted chainstate.
inline bool PrepareHybridDisconnect(
    CCoinsViewDB& db,
    const Consensus::Params& params,
    const uint256& block,
    const uint256& parent,
    int height,
    HybridDBTransition& output)
{
    if (height <= 0 ||
        !params.IsHybridActive(height) ||
        db.HasPendingHybridTransition() ||
        !db.GetHeadBlocks().empty() ||
        db.GetBestBlock() != block)
        return false;

    HeightStakeSnapshot current;
    HeightBlockUndo undo;

    if (db.ReadStakeSnapshot(current) !=
        HybridStorageReadResult::FOUND)
        return false;

    if (db.ReadStakeUndo(block, undo) !=
        HybridStorageReadResult::FOUND)
        return false;

    return BuildHybridRollbackDBTransition(
        params, block, parent, height,
        current, undo, output);
}


// Calculate rewards from the authenticated parent state.
// Newly registered stakes cannot earn rewards retroactively.
inline bool BuildHybridRewardPlan(
    const Consensus::Params& params,
    int height,
    const HeightStakeSnapshot& previous,
    SubsidySplit& split,
    ValidatorPaymentPlan& plan)
{
    if (height <= 0 ||
        !params.IsHybridActive(height) ||
        params.nSubsidyHalvingInterval <= 0)
        return false;

    HeightStakeLedger ledger;

    if (previous.initialized) {
        if (previous.height != height - 1 ||
            !ledger.Restore(previous))
            return false;
    } else {
        if (params.IsHybridActive(height - 1) ||
            !previous.tip.IsNull() ||
            previous.height != 0 ||
            !previous.bonds.empty() ||
            !previous.claims.empty())
            return false;
    }

    const auto candidate_split = ProposedSubsidySplit(
        height,
        params.nSubsidyHalvingInterval,
        params.nHybridActivationHeight);

    const auto allocation = AllocateLedgerRewards(
        ledger, candidate_split.pos);

    const auto candidate_plan = BuildValidatorPaymentPlan(
        allocation, candidate_split.pos);

    if (!candidate_plan.valid)
        return false;

    split = candidate_split;
    plan = candidate_plan;
    return true;
}

inline bool CheckHybridBlockRewards(
    const Consensus::Params& params,
    int height,
    const HeightStakeSnapshot& previous,
    const CTransaction& coinbase,
    CAmount fees)
{
    SubsidySplit split;
    ValidatorPaymentPlan plan;

    if (!BuildHybridRewardPlan(
            params, height, previous, split, plan))
        return false;

    return VerifyValidatorCoinbasePayments(
        coinbase, plan, split.pow, split.pos, fees);
}


// Read the staking state associated with the mining parent.
inline bool LoadHybridMiningSnapshot(
    CCoinsViewDB& db,
    const Consensus::Params& params,
    const uint256& parent,
    int height,
    HeightStakeSnapshot& output)
{
    if (height <= 0 ||
        !params.IsHybridActive(height) ||
        parent.IsNull() ||
        db.HasPendingHybridTransition() ||
        !db.GetHeadBlocks().empty())
        return false;

    HeightStakeSnapshot candidate;

    const auto result = db.ReadStakeSnapshot(candidate);

    if (result == HybridStorageReadResult::MISSING) {
        if (params.IsHybridActive(height - 1))
            return false;
    } else if (result != HybridStorageReadResult::FOUND) {
        return false;
    }

    if (params.IsHybridActive(height - 1) &&
        db.GetBestBlock() != parent)
        return false;

    if (!CheckHybridDBConsistency(
            params, candidate, parent, height - 1))
        return false;

    output = std::move(candidate);
    return true;
}

} // namespace Consensus::Hybrid

#endif
