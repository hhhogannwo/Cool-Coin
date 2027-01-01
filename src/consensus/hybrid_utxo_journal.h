// Copyright (c) 2026 The CoolCoin developers
// Experimental atomic UTXO and staking journal.
// Not connected to production validation.

#ifndef COOLCOIN_CONSENSUS_HYBRID_UTXO_JOURNAL_H
#define COOLCOIN_CONSENSUS_HYBRID_UTXO_JOURNAL_H

#include <consensus/hybrid_db_journal.h>
#include <dbwrapper.h>
#include <streams.h>

#include <algorithm>
#include <vector>

namespace Consensus::Hybrid {

static constexpr uint8_t DB_HYBRID_UTXO_BEST{'B'};
static constexpr uint8_t DB_HYBRID_UTXO_HEADS{'H'};

// Caller must hold exclusive database access and authenticate
// the transition against validated block history.
// A null old tip requires independently verified initialization.
inline bool BeginHybridUTXOTransition(
    CDBWrapper& db,
    const HybridDBTransition& transition)
{
    if (!ValidateHybridDBTransition(transition))
        return false;

    // Never overwrite pending recovery records.
    if (db.Exists(DB_HYBRID_TRANSITION) ||
        db.Exists(DB_HYBRID_UTXO_HEADS))
        return false;

    // Verify the current UTXO database tip.
    if (db.Exists(DB_HYBRID_UTXO_BEST)) {
        uint256 best;

        if (!db.ReadExact(DB_HYBRID_UTXO_BEST, best) ||
            best.IsNull() ||
            best != transition.old_tip)
            return false;
    } else if (!transition.old_tip.IsNull()) {
        return false;
    }

    // Verify the persisted previous staking state.
    HeightStakeSnapshot previous;

    const auto result = ReadHybridSnapshot(db, previous);

    if (result == HybridStorageReadResult::INVALID)
        return false;

    if (transition.previous.initialized) {
        if (result != HybridStorageReadResult::FOUND)
            return false;
    } else if (result != HybridStorageReadResult::MISSING) {
        return false;
    }

    DataStream stored{};
    DataStream expected{};

    stored << previous;
    expected << transition.previous;

    if (stored.size() != expected.size() ||
        !std::equal(stored.begin(), stored.end(),
                    expected.begin()))
        return false;

    // Journal and UTXO recovery markers must be committed
    // together in one synchronous database batch.
    CDBBatch batch(db);

    if (!StageHybridTransition(batch, transition))
        return false;

    batch.Erase(DB_HYBRID_UTXO_BEST);

    batch.Write(
        DB_HYBRID_UTXO_HEADS,
        std::vector<uint256>{
            transition.new_tip,
            transition.old_tip
        });

    return db.WriteBatch(batch, true);
}


// Caller must hold exclusive database access, authenticate
// the transition and ensure all required UTXO changes are
// durable or included in this same final database batch.
// Discard the entire batch on failure.
// Not connected to production validation.
inline bool StageHybridUTXOCompletion(
    const CDBWrapper& db,
    CDBBatch& batch,
    const HybridDBTransition& transition)
{
    if (!ValidateHybridDBTransition(transition))
        return false;

    // A pending transition must not have a best-block marker.
    if (db.Exists(DB_HYBRID_UTXO_BEST))
        return false;

    HybridDBTransition pending;

    if (ReadHybridTransition(db, pending) !=
        HybridStorageReadResult::FOUND)
        return false;

    // Verify the requested transition matches the journal.
    DataStream stored{};
    DataStream expected{};

    stored << pending;
    expected << transition;

    if (stored.size() != expected.size() ||
        !std::equal(stored.begin(), stored.end(),
                    expected.begin()))
        return false;

    // Verify interrupted UTXO recovery markers.
    std::vector<uint256> heads;

    if (!db.ReadExact(DB_HYBRID_UTXO_HEADS, heads))
        return false;

    if (!CheckHybridJournalRecovery(
            pending, uint256{}, heads))
        return false;

    // Verify the previous staking state remains unchanged.
    HeightStakeSnapshot previous;

    const auto result = ReadHybridSnapshot(db, previous);

    if (result == HybridStorageReadResult::INVALID)
        return false;

    if (pending.previous.initialized) {
        if (result != HybridStorageReadResult::FOUND)
            return false;
    } else if (result != HybridStorageReadResult::MISSING) {
        return false;
    }

    DataStream stored_previous{};
    DataStream expected_previous{};

    stored_previous << previous;
    expected_previous << pending.previous;

    if (stored_previous.size() != expected_previous.size() ||
        !std::equal(stored_previous.begin(),
                    stored_previous.end(),
                    expected_previous.begin()))
        return false;

    // Stage staking state and journal removal.
    if (!StageHybridTransitionCompletion(batch, pending))
        return false;

    // Finalize UTXO recovery markers in the same batch.
    batch.Erase(DB_HYBRID_UTXO_HEADS);
    batch.Write(DB_HYBRID_UTXO_BEST, pending.new_tip);

    return true;
}

} // namespace Consensus::Hybrid

#endif
