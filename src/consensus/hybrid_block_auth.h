// Copyright (c) 2026 The CoolCoin developers
// Experimental block staking authorization.

#ifndef COOLCOIN_CONSENSUS_HYBRID_BLOCK_AUTH_H
#define COOLCOIN_CONSENSUS_HYBRID_BLOCK_AUTH_H

#include <consensus/hybrid_bond_preflight.h>
#include <consensus/hybrid_exit_auth.h>
#include <consensus/hybrid_tx_intent.h>
#include <primitives/block.h>

#include <consensus/hybrid_withdraw_preflight.h>

#include <limits>
#include <set>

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

    std::set<StakeOutpoint> new_bonds;
    std::set<StakeOutpoint> withdrawals;

    // Collect new collateral before checking any spends.
    for (const auto& tx : block.vtx) {
        if (!tx)
            return false;

        StakeEnvelope intent;
        const auto result = ScanStakeIntent(*tx, intent);

        if (result == StakeIntentScanResult::INVALID)
            return false;

        if (result == StakeIntentScanResult::ONE &&
            intent.intent == StakeIntent::BOND) {
            if (!new_bonds.insert(intent.outpoint).second)
                return false;
        }
    }

    for (const auto& tx : block.vtx) {
        if (!tx)
            return false;

        StakeEnvelope intent;
        const auto result = ScanStakeIntent(*tx, intent);

        if (result == StakeIntentScanResult::INVALID)
            return false;

        const bool withdrawal =
            result == StakeIntentScanResult::ONE &&
            intent.intent == StakeIntent::WITHDRAW;

        if (withdrawal) {
            if (!PreflightWithdrawalStructure(
                    *tx, ledger, candidate_height) ||
                !withdrawals.insert(intent.outpoint).second)
                return false;
        }

        if (!tx->IsCoinBase()) {
            for (const auto& input : tx->vin) {
                const StakeOutpoint stake{
                    input.prevout.hash.ToUint256(),
                    input.prevout.n};

                if (new_bonds.count(stake))
                    return false;

                if (ledger.IsLocked(stake) &&
                    (!withdrawal || !(stake == intent.outpoint)))
                    return false;
            }
        }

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

        case StakeIntent::WITHDRAW:
            // Structure checked above. Ordinary input and
            // signature validation remains mandatory.
            break;

        default:
            return false;
        }
    }

    return true;
}


// Experimental event extraction.
// Requires ordinary transaction and script validation.
// Preserve output on failure.
inline bool ExtractAuthenticatedStakeEvents(
    const CBlock& block,
    const CCoinsView& parent_utxos,
    const HeightStakeLedger& ledger,
    const uint256& genesis,
    uint32_t parent_height,
    uint32_t candidate_height,
    std::vector<StakeEvent>& output)
{
    if (!CheckBlockStakeAuthorization(
            block, parent_utxos, ledger, genesis,
            parent_height, candidate_height))
        return false;

    std::vector<StakeEvent> candidate;
    std::set<std::string> validators;
    std::set<StakeOutpoint> outpoints;

    for (const auto& tx : block.vtx) {
        StakeEnvelope intent;
        const auto result = ScanStakeIntent(*tx, intent);

        if (result == StakeIntentScanResult::INVALID)
            return false;

        if (result == StakeIntentScanResult::NONE)
            continue;

        StakeEvent event{};
        event.validator = intent.validator_id.GetHex();
        event.outpoint = intent.outpoint;

        if (!validators.insert(event.validator).second ||
            !outpoints.insert(event.outpoint).second)
            return false;

        switch (intent.intent) {
        case StakeIntent::BOND: {
            Coin coin;

            if (!parent_utxos.GetCoin(
                    COutPoint{
                        Txid::FromUint256(intent.outpoint.txid),
                        intent.outpoint.vout}, coin) ||
                coin.IsSpent())
                return false;

            event.type = StakeEventType::BOND;
            event.committed = coin.out.nValue;
            break;
        }

        case StakeIntent::EXIT:
            event.type = StakeEventType::EXIT;
            break;

        case StakeIntent::WITHDRAW:
            event.type = StakeEventType::WITHDRAW;
            break;

        default:
            return false;
        }

        candidate.push_back(event);
    }

    output = std::move(candidate);
    return true;
}

} // namespace Consensus::Hybrid

#endif
