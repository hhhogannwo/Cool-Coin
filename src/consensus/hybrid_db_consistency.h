// Copyright (c) 2026 The CoolCoin developers
// Experimental staking and UTXO consistency verification.

#ifndef COOLCOIN_CONSENSUS_HYBRID_DB_CONSISTENCY_H
#define COOLCOIN_CONSENSUS_HYBRID_DB_CONSISTENCY_H

#include <consensus/params.h>
#include <consensus/hybrid_height_ledger.h>

namespace Consensus::Hybrid {

inline bool CheckHybridDBConsistency(
    const Consensus::Params& params,
    const HeightStakeSnapshot& snapshot,
    const uint256& utxo_tip,
    int utxo_height)
{
    if (utxo_height < 0 || utxo_tip.IsNull())
        return false;

    if (!params.IsHybridActive(utxo_height)) {
        return !snapshot.initialized &&
               snapshot.tip.IsNull() &&
               snapshot.height == 0 &&
               snapshot.bonds.empty() &&
               snapshot.claims.empty();
    }

    if (!snapshot.initialized ||
        snapshot.tip != utxo_tip ||
        snapshot.height != static_cast<uint32_t>(utxo_height))
        return false;

    HeightStakeLedger validator;
    return validator.Restore(snapshot);
}

} // namespace Consensus::Hybrid

#endif
