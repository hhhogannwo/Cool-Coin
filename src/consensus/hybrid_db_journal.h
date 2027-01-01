// Copyright (c) 2026 The CoolCoin developers
// Experimental hybrid database transition journal.
// Not connected to production chainstate.

#ifndef COOLCOIN_CONSENSUS_HYBRID_DB_JOURNAL_H
#define COOLCOIN_CONSENSUS_HYBRID_DB_JOURNAL_H

#include <consensus/hybrid_db_transition.h>
#include <consensus/hybrid_chainstate_storage.h>
#include <dbwrapper.h>

#include <utility>

namespace Consensus::Hybrid {

static constexpr uint8_t DB_HYBRID_TRANSITION{'J'};

inline bool StageHybridTransition(
    CDBBatch& batch,
    const HybridDBTransition& transition)
{
    if (!ValidateHybridDBTransition(transition))
        return false;

    batch.Write(DB_HYBRID_TRANSITION, transition);

    return true;
}

inline HybridStorageReadResult ReadHybridTransition(
    const CDBWrapper& db,
    HybridDBTransition& transition)
{
    if (!db.Exists(DB_HYBRID_TRANSITION))
        return HybridStorageReadResult::MISSING;

    HybridDBTransition candidate;

    if (!db.ReadExact(DB_HYBRID_TRANSITION, candidate))
        return HybridStorageReadResult::INVALID;

    if (!ValidateHybridDBTransition(candidate))
        return HybridStorageReadResult::INVALID;

    transition = std::move(candidate);

    return HybridStorageReadResult::FOUND;
}

// Caller must serialize database writers.
// Never overwrite an existing recovery journal.
inline bool BeginHybridTransition(
    CDBWrapper& db,
    const HybridDBTransition& transition)
{
    if (!ValidateHybridDBTransition(transition))
        return false;

    if (db.Exists(DB_HYBRID_TRANSITION))
        return false;

    CDBBatch batch(db);

    if (!StageHybridTransition(batch, transition))
        return false;

    return db.WriteBatch(batch, true);
}

inline void StageHybridTransitionRemoval(
    CDBBatch& batch)
{
    batch.Erase(DB_HYBRID_TRANSITION);
}

// Verify that a pending journal matches an interrupted
// UTXO database transition. Structural validation only.
inline bool CheckHybridJournalRecovery(
    const HybridDBTransition& transition,
    const uint256& best_block,
    const std::vector<uint256>& heads)
{
    if (!ValidateHybridDBTransition(transition))
        return false;

    if (!best_block.IsNull())
        return false;

    if (heads.size() != 2)
        return false;

    if (heads[0].IsNull() || heads[0] == heads[1])
        return false;

    return heads[0] == transition.new_tip &&
           heads[1] == transition.old_tip;
}


// Stage completion in the caller's final database batch.
// Caller must verify recovery markers, previous state,
// authenticated block history and exclusive database access.
// Discard the entire batch if this function fails.
inline bool StageHybridTransitionCompletion(
    CDBBatch& batch,
    const HybridDBTransition& transition)
{
    if (!ValidateHybridDBTransition(transition))
        return false;

    if (!StageHybridSnapshot(batch, transition.next))
        return false;

    for (const auto& undo : transition.added_undo) {
        if (!StageHybridUndo(batch, undo.block, undo))
            return false;
    }

    for (const auto& block : transition.removed_undo) {
        if (!StageHybridUndoRemoval(batch, block))
            return false;
    }

    StageHybridTransitionRemoval(batch);

    return true;
}

} // namespace Consensus::Hybrid

#endif // COOLCOIN_CONSENSUS_HYBRID_DB_JOURNAL_H
