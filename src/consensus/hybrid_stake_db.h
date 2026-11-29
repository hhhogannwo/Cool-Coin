// Copyright (c) 2026 The CoolCoin developers
// Experimental hybrid staking database prototype.
// NOT connected to blockchain consensus or production chainstate.

#ifndef COOLCOIN_CONSENSUS_HYBRID_STAKE_DB_H
#define COOLCOIN_CONSENSUS_HYBRID_STAKE_DB_H

#include <consensus/hybrid_height_ledger.h>
#include <dbwrapper.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
#include <string>

namespace Consensus::Hybrid {

class HybridStakeDB {
public:
    explicit HybridStakeDB(const DBParams& params)
        : db_(params) {}

    bool WriteUndo(const uint256& block, const HeightBlockUndo& undo)
    {
        if (block.IsNull() || undo.block != block) return false;
        return db_.Write(std::make_pair(uint8_t{'u'}, block), undo);
    }

    bool ReadUndo(const uint256& block, HeightBlockUndo& undo) const
    {
        return db_.Read(std::make_pair(uint8_t{'u'}, block), undo);
    }

    bool EraseUndo(const uint256& block)
    {
        return db_.Erase(std::make_pair(uint8_t{'u'}, block));
    }


    // Experimental snapshot storage. Not connected to production chainstate.
    bool WriteSnapshot(const HeightStakeSnapshot& snapshot)
    {
        if (!snapshot.initialized || snapshot.tip.IsNull()) return false;

        // Validate the complete snapshot before database storage.
        HeightStakeLedger validator;
        if (!validator.Restore(snapshot)) return false;

        return db_.Write(uint8_t{'s'}, snapshot);
    }

    bool ReadSnapshot(HeightStakeSnapshot& snapshot) const
    {
        HeightStakeSnapshot candidate;

        if (!db_.Read(uint8_t{'s'}, candidate))
            return false;

        HeightStakeLedger validator;

        if (!validator.Restore(candidate))
            return false;

        snapshot = std::move(candidate);
        return true;
    }

    bool EraseSnapshot()
    {
        return db_.Erase(uint8_t{'s'});
    }


    // Experimental atomic staking persistence.
    // Caller must supply trusted, consensus-validated state.
    bool WriteBlockState(const HeightStakeSnapshot& snapshot,
                         const HeightBlockUndo& undo)
    {
        HeightStakeLedger validator;

        if (!validator.Restore(snapshot))
            return false;

        if (snapshot.tip != undo.block)
            return false;

        if (!validator.Disconnect(undo))
            return false;

        if (undo.previous_initialized) {
            HeightStakeLedger previous;
            if (!previous.Restore(validator.Snapshot()))
                return false;
        } else {
            if (!undo.previous_tip.IsNull() ||
                undo.previous_height != 0 ||
                !undo.previous_bonds.empty() ||
                !undo.previous_claims.empty())
                return false;
        }


        // Reject stale updates and mismatched parent state.
        HeightStakeSnapshot stored_parent;

        if (undo.previous_initialized) {
            if (!ReadSnapshot(stored_parent))
                return false;

            DataStream expected{};
            DataStream actual{};

            expected << validator.Snapshot();
            actual << stored_parent;

            if (expected.size() != actual.size())
                return false;

            if (!std::equal(expected.begin(),
                            expected.end(),
                            actual.begin()))
                return false;
        } else {
            if (db_.Exists(uint8_t{'s'}))
                return false;
        }

        // Never overwrite an existing block undo record.
        if (db_.Exists(std::make_pair(uint8_t{'u'}, undo.block)))
            return false;

        CDBBatch batch(db_);

        batch.Write(uint8_t{'s'}, snapshot);
        batch.Write(
            std::make_pair(uint8_t{'u'}, undo.block),
            undo);

        return db_.WriteBatch(batch, true);
    }


    // Experimental persistent rollback.
    // Requires a single writer and trusted chainstate.
    bool DisconnectBlockState(const uint256& block)
    {
        if (block.IsNull())
            return false;

        HeightStakeSnapshot current;

        if (!ReadSnapshot(current) || current.tip != block)
            return false;

        HeightBlockUndo undo;

        if (!ReadUndo(block, undo) || undo.block != block)
            return false;

        HeightStakeLedger ledger;

        if (!ledger.Restore(current))
            return false;

        if (!ledger.Disconnect(undo))
            return false;

        const auto previous = ledger.Snapshot();

        CDBBatch batch(db_);

        if (previous.initialized) {
            HeightStakeLedger validator;

            if (!validator.Restore(previous))
                return false;

            batch.Write(uint8_t{'s'}, previous);
        } else {
            if (!previous.tip.IsNull() ||
                previous.height != 0 ||
                !previous.bonds.empty() ||
                !previous.claims.empty())
                return false;

            batch.Erase(uint8_t{'s'});
        }

        batch.Erase(std::make_pair(uint8_t{'u'}, block));

        return db_.WriteBatch(batch, true);
    }

private:
    CDBWrapper db_;
};

} // namespace Consensus::Hybrid

#endif // COOLCOIN_CONSENSUS_HYBRID_STAKE_DB_H
