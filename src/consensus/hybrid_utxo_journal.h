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

} // namespace Consensus::Hybrid

#endif
