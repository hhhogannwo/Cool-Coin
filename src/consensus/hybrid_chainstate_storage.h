// Copyright (c) 2026 The CoolCoin developers
// Experimental shared chainstate database storage.
// Not yet connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_CHAINSTATE_STORAGE_H
#define COOLCOIN_CONSENSUS_HYBRID_CHAINSTATE_STORAGE_H

#include <consensus/hybrid_height_ledger.h>
#include <dbwrapper.h>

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

} // namespace Consensus::Hybrid

#endif
