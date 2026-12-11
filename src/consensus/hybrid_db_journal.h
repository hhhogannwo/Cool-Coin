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

    if (!db.Read(DB_HYBRID_TRANSITION, candidate))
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

} // namespace Consensus::Hybrid

#endif // COOLCOIN_CONSENSUS_HYBRID_DB_JOURNAL_H
