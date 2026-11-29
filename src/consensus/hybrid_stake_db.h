// Copyright (c) 2026 The CoolCoin developers
// Experimental hybrid staking database prototype.
// NOT connected to blockchain consensus or production chainstate.

#ifndef COOLCOIN_CONSENSUS_HYBRID_STAKE_DB_H
#define COOLCOIN_CONSENSUS_HYBRID_STAKE_DB_H

#include <consensus/hybrid_height_ledger.h>
#include <dbwrapper.h>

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
        return db_.Read(uint8_t{'s'}, snapshot);
    }

    bool EraseSnapshot()
    {
        return db_.Erase(uint8_t{'s'});
    }

private:
    CDBWrapper db_;
};

} // namespace Consensus::Hybrid

#endif // COOLCOIN_CONSENSUS_HYBRID_STAKE_DB_H
