// Copyright (c) 2026 The CoolCoin developers
// Experimental block staking authorization.

#ifndef COOLCOIN_CONSENSUS_HYBRID_BLOCK_AUTH_H
#define COOLCOIN_CONSENSUS_HYBRID_BLOCK_AUTH_H

#include <consensus/hybrid_bond_preflight.h>
#include <consensus/hybrid_exit_auth.h>
#include <consensus/hybrid_tx_intent.h>
#include <primitives/block.h>

#include <limits>

namespace Consensus::Hybrid {

// Requires an authenticated parent UTXO view and staking ledger.
// Ordinary transaction validation and collateral locking remain mandatory.
inline bool CheckBlockStakeAuthorization(
    const CBlock& block,
    const CCoinsView& parent_utxos,
    const HeightStakeLedger& ledger,
    const uint256& genesis,
    uint32_t parent_height,
    uint32_t candidate_height)
{
    if (genesis.IsNull() ||
        block.hashPrevBlock.IsNull() ||
        parent_utxos.GetBestBlock() != block.hashPrevBlock ||
        parent_height == std::numeric_limits<uint32_t>::max() ||
        candidate_height != parent_height + 1 ||
        block.vtx.empty())
        return false;

    for (const auto& tx : block.vtx) {
        if (!tx)
            return false;

        // Ordinary transactions must not bypass staking locks.
        if (!tx->IsCoinBase()) {
            for (const auto& input : tx->vin) {
                StakeOutpoint stake{};
                stake.txid = input.prevout.hash.ToUint256();
                stake.vout = input.prevout.n;

                if (ledger.IsLocked(stake))
                    return false;
            }
        }

        StakeEnvelope intent;
        const auto result = ScanStakeIntent(*tx, intent);

        if (result == StakeIntentScanResult::INVALID)
            return false;

        if (result == StakeIntentScanResult::NONE)
            continue;

        if (tx->IsCoinBase())
            return false;

        switch (intent.intent) {
        case StakeIntent::BOND:
            if (!PreflightEmbeddedBondTransaction(
                    *tx, parent_utxos, genesis,
                    parent_height, candidate_height))
                return false;
            break;

        case StakeIntent::EXIT:
            if (!VerifyEmbeddedExitAuthorization(
                    *tx, parent_utxos, ledger, genesis,
                    parent_height, candidate_height))
                return false;
            break;

        default:
            // Withdrawal integration is not yet complete.
            return false;
        }
    }

    return true;
}

} // namespace Consensus::Hybrid

#endif
