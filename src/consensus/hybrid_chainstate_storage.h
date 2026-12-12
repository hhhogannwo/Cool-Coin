// Copyright (c) 2026 The CoolCoin developers
// Experimental shared chainstate database storage.
// Not yet connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_CHAINSTATE_STORAGE_H
#define COOLCOIN_CONSENSUS_HYBRID_CHAINSTATE_STORAGE_H

#include <consensus/hybrid_height_ledger.h>
#include <dbwrapper.h>
#include <utility>

namespace Consensus::Hybrid {

static constexpr uint8_t DB_HYBRID_SNAPSHOT{'S'};
static constexpr uint8_t DB_HYBRID_UNDO{'U'};

inline bool StageHybridSnapshot(
    CDBBatch& batch,
    const HeightStakeSnapshot& snapshot)
{
    if (!snapshot.initialized) {
        if (!snapshot.tip.IsNull() ||
            snapshot.height != 0 ||
            !snapshot.bonds.empty() ||
            !snapshot.claims.empty())
            return false;

        batch.Erase(DB_HYBRID_SNAPSHOT);
        return true;
    }

    HeightStakeLedger validator;

    if (!validator.Restore(snapshot))
        return false;

    batch.Write(DB_HYBRID_SNAPSHOT, snapshot);
    return true;
}

inline bool StageHybridUndo(
    CDBBatch& batch,
    const uint256& block,
    const HeightBlockUndo& undo)
{
    if (block.IsNull() || undo.block != block)
        return false;

    batch.Write(
        std::make_pair(DB_HYBRID_UNDO, block), undo);

    return true;
}

inline bool StageHybridUndoRemoval(
    CDBBatch& batch,
    const uint256& block)
{
    if (block.IsNull())
        return false;

    batch.Erase(
        std::make_pair(DB_HYBRID_UNDO, block));

    return true;
}


enum class HybridStorageReadResult {
    FOUND,
    MISSING,
    INVALID
};

inline HybridStorageReadResult ReadHybridSnapshot(
    const CDBWrapper& db,
    HeightStakeSnapshot& snapshot)
{
    if (!db.Exists(DB_HYBRID_SNAPSHOT))
        return HybridStorageReadResult::MISSING;

    HeightStakeSnapshot candidate;

    if (!db.ReadExact(DB_HYBRID_SNAPSHOT, candidate))
        return HybridStorageReadResult::INVALID;

    HeightStakeLedger validator;

    if (!validator.Restore(candidate))
        return HybridStorageReadResult::INVALID;

    snapshot = std::move(candidate);

    return HybridStorageReadResult::FOUND;
}

inline HybridStorageReadResult ReadHybridUndo(
    const CDBWrapper& db,
    const uint256& block,
    HeightBlockUndo& undo)
{
    if (block.IsNull())
        return HybridStorageReadResult::INVALID;

    const auto key = std::make_pair(
        DB_HYBRID_UNDO, block);

    if (!db.Exists(key))
        return HybridStorageReadResult::MISSING;

    HeightBlockUndo candidate;

    if (!db.ReadExact(key, candidate) ||
        candidate.block != block)
        return HybridStorageReadResult::INVALID;

    undo = std::move(candidate);

    return HybridStorageReadResult::FOUND;
}

} // namespace Consensus::Hybrid

#endif
