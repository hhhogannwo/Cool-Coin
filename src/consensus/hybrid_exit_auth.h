#ifndef COOLCOIN_CONSENSUS_HYBRID_EXIT_AUTH_H
#define COOLCOIN_CONSENSUS_HYBRID_EXIT_AUTH_H

// EXPERIMENTAL ONLY: EXIT authorization primitives.
// Not connected to live consensus validation.

#include <consensus/hybrid_auth.h>
#include <consensus/hybrid_proof_carrier.h>
#include <consensus/hybrid_tx_intent.h>
#include <consensus/hybrid_bond_auth.h>
#include <consensus/hybrid_event_envelope.h>
#include <consensus/hybrid_height_ledger.h>
#include <consensus/hybrid_owner_proof.h>
#include <consensus/hybrid_utxo.h>
#include <primitives/transaction.h>

#include <string>
#include <vector>

namespace Consensus::Hybrid {

// Domain-separated authorization for one validator's EXIT request.
// The transaction hash binds the proof to a specific transaction.
// The caller must independently verify the parent stake record,
// stake ownership, proof encoding, and ordinary transaction scripts.
inline uint256 ExitAuthorizationDigest(
    const uint256& chain_genesis,
    const uint256& transaction_hash,
    const std::string& validator,
    const StakeOutpoint& stake,
    uint32_t exit_height,
    const uint256& nonce)
{
    const unsigned char domain[] = {
        'C','o','o','l','C','o','i','n','-',
        'P','o','S','-','E','X','I','T','-','v','1'
    };

    std::vector<unsigned char> payload(
        domain, domain + sizeof(domain));

    payload.insert(
        payload.end(), chain_genesis.begin(), chain_genesis.end());

    payload.insert(
        payload.end(), transaction_hash.begin(), transaction_hash.end());

    AppendLE32(payload, static_cast<uint32_t>(validator.size()));

    payload.insert(
        payload.end(), validator.begin(), validator.end());

    payload.insert(
        payload.end(), stake.txid.begin(), stake.txid.end());

    AppendLE32(payload, stake.vout);
    AppendLE32(payload, exit_height);

    payload.insert(
        payload.end(), nonce.begin(), nonce.end());

    return Hash(payload);
}

// Verifies cryptographic key control only.
// It does NOT establish that the key owns the bonded UTXO.
inline bool VerifyExitAuthorizationSignature(
    const CPubKey& owner,
    const uint256& digest,
    const std::vector<unsigned char>& signature)
{
    return owner.IsFullyValid() &&
           owner.Verify(digest, signature);
}


// EXPERIMENTAL: Verify EXIT authority against the trusted parent ledger
// and original bonded UTXO. The parent ledger must represent the actual
// parent block; the digest must bind a canonical unsigned transaction.
inline bool VerifyExitIntentOwner(
    const CCoinsView& view,
    const HeightStakeLedger& parent_ledger,
    const StakeEnvelope& intent,
    const CPubKey& owner,
    const std::vector<unsigned char>& signature,
    const uint256& digest,
    uint32_t tip_height)
{
    if (intent.intent != StakeIntent::EXIT ||
        !owner.IsFullyValid() ||
        !owner.IsCompressed() ||
        intent.validator_id != Hash160(owner)) {
        return false;
    }

    const std::string validator_id = intent.validator_id.GetHex();
    const auto& records = parent_ledger.Records();
    const auto record = records.find(validator_id);

    if (record == records.end() ||
        record->second.phase != BondPhase::BONDED ||
        record->second.outpoint.txid != intent.outpoint.txid ||
        record->second.outpoint.vout != intent.outpoint.vout ||
        !parent_ledger.IsLocked(intent.outpoint)) {
        return false;
    }

    const auto evidence =
        InspectStakeOutpoint(view, intent.outpoint, tip_height);

    if (!evidence.unspent ||
        evidence.confirmations < PROPOSED_MIN_CONFIRMATIONS) {
        return false;
    }

    Coin coin;
    const COutPoint outpoint(
        Txid::FromUint256(intent.outpoint.txid),
        intent.outpoint.vout);

    if (!view.GetCoin(outpoint, coin) || coin.IsSpent()) {
        return false;
    }

    return VerifyP2WPKHRegistration(
        coin.out, owner, digest, signature);
}


// Digest an EXIT signature must cover: the whole transaction apart from its
// witnesses and the one output that carries the signature itself.
inline bool EmbeddedExitDigest(
    const CTransaction& tx,
    const StakeEnvelope& intent,
    const uint256& genesis,
    const uint256& nonce,
    uint256& digest)
{
    CMutableTransaction unsigned_tx(tx);
    size_t removed = 0;
    for (auto it = unsigned_tx.vout.begin(); it != unsigned_tx.vout.end();) {
        StakeProofCarrier candidate;
        if (DecodeStakeProofCarrier(it->scriptPubKey, candidate)) {
            if (it->nValue != 0) return false;
            it = unsigned_tx.vout.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    if (removed != 1) return false;
    for (auto& input : unsigned_tx.vin) {
        input.scriptSig.clear();
        input.scriptWitness.SetNull();
    }
    digest = ExitAuthorizationDigest(
        genesis, CTransaction(unsigned_tx).GetHash().ToUint256(),
        intent.validator_id.GetHex(), intent.outpoint, STAKE_DIGEST_HEIGHT, nonce);
    return true;
}

// Experimental transaction-bound EXIT verification.
// Requires trusted parent UTXO and staking state.
inline bool VerifyEmbeddedExitAuthorization(
    const CTransaction& tx,
    const CCoinsView& view,
    const HeightStakeLedger& parent_ledger,
    const uint256& genesis,
    uint32_t tip_height,
    uint32_t exit_height)
{
    if (tx.IsCoinBase() ||
        exit_height == 0 ||
        exit_height - 1 != tip_height)
        return false;

    StakeEnvelope intent;

    if (ScanStakeIntent(tx, intent) !=
            StakeIntentScanResult::ONE ||
        intent.intent != StakeIntent::EXIT)
        return false;

    StakeProofCarrier proof;

    if (!ScanStakeProofCarrier(tx, proof))
        return false;

    uint256 digest;

    if (!EmbeddedExitDigest(tx, intent, genesis, proof.nonce, digest))
        return false;

    return VerifyExitIntentOwner(
        view,
        parent_ledger,
        intent,
        proof.owner,
        proof.signature,
        digest,
        tip_height);
}

} // namespace Consensus::Hybrid

#endif
