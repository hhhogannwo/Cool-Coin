// Copyright (c) 2026 The CoolCoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <chainparams.h>
#include <consensus/hybrid_exit_auth.h>
#include <consensus/hybrid_tx_auth.h>
#include <core_io.h>
#include <interfaces/chain.h>
#include <key_io.h>
#include <policy/policy.h>
#include <random.h>
#include <rpc/util.h>
#include <util/moneystr.h>
#include <util/translation.h>
#include <wallet/coincontrol.h>
#include <wallet/fees.h>
#include <wallet/rpc/util.h>
#include <wallet/spend.h>
#include <wallet/wallet.h>

#include <univalue.h>

using namespace Consensus::Hybrid;

namespace wallet {
namespace {

HeightStakeSnapshot LoadStakes(CWallet& wallet, int& next_height)
{
    HeightStakeSnapshot snapshot;
    if (!wallet.chain().getStakes(snapshot, next_height)) {
        throw JSONRPCError(RPC_MISC_ERROR, "Staking is not active on this network");
    }
    return snapshot;
}

WitnessV0KeyHash ParseOwner(const UniValue& param)
{
    const CTxDestination dest = DecodeDestination(param.get_str());
    const auto* owner = std::get_if<WitnessV0KeyHash>(&dest);
    if (!owner) throw JSONRPCError(RPC_INVALID_ADDRESS_OR_KEY, "Not a native SegWit (bech32) address");
    return *owner;
}

const HeightBond& FindStake(const HeightStakeSnapshot& snapshot, const WitnessV0KeyHash& owner)
{
    const auto it = snapshot.bonds.find(uint160{owner}.GetHex());
    if (it == snapshot.bonds.end()) throw JSONRPCError(RPC_INVALID_PARAMETER, "No stake found for this address");
    return it->second;
}

COutPoint ToOutPoint(const StakeOutpoint& outpoint)
{
    return COutPoint{Txid::FromUint256(outpoint.txid), outpoint.vout};
}

void CheckCanSign(const CWallet& wallet)
{
    EnsureWalletIsUnlocked(wallet);
    if (wallet.IsWalletFlagSet(WALLET_FLAG_DISABLE_PRIVATE_KEYS)) {
        throw JSONRPCError(RPC_WALLET_ERROR, "Private keys are disabled for this wallet");
    }
}

void LockStakedCoin(CWallet& wallet, const COutPoint& outpoint) EXCLUSIVE_LOCKS_REQUIRED(wallet.cs_wallet)
{
    WalletBatch batch{wallet.GetDatabase()};
    wallet.LockCoin(outpoint, &batch);
}

// Check with the node before recording anything, so a rejected request leaves
// no stuck transaction in the wallet.
void Broadcast(CWallet& wallet, const CMutableTransaction& mtx)
{
    const CTransactionRef tx = MakeTransactionRef(mtx);
    std::string error;
    if (!wallet.chain().broadcastTransaction(tx, wallet.m_default_max_tx_fee, /*relay=*/true, error)) {
        throw JSONRPCError(RPC_TRANSACTION_REJECTED, "The network rejected this staking request: " + error);
    }
    wallet.CommitTransaction(tx, {}, {});
}

// Build, authorize and send a BOND or EXIT request. The staked coin itself is
// never an input: only the network fee is spent.
uint256 SendStakeRequest(CWallet& wallet, StakeIntent type, const WitnessV0KeyHash& owner,
                         const StakeOutpoint& stake, CAmount amount)
    EXCLUSIVE_LOCKS_REQUIRED(wallet.cs_wallet)
{
    const StakeEnvelope intent{type, stake, uint160{owner}};
    const uint256 genesis = Params().GenesisBlock().GetHash();

    StakeProofCarrier proof;
    proof.nonce = GetRandHash();
    if (wallet.SignStakeDigest(uint256::ONE, owner, proof.owner, proof.signature) != SigningResult::OK) {
        throw JSONRPCError(RPC_WALLET_ERROR, "This wallet does not hold the key for that address");
    }

    // Fund with a maximum-size placeholder so the final fee is never too low.
    proof.signature.assign(72, 0);
    CMutableTransaction draft;
    draft.vout.emplace_back(0, EncodeStakeEnvelope(intent));
    draft.vout.emplace_back(0, EncodeStakeProofCarrier(proof));
    std::vector<CRecipient> recipients;
    for (const auto& out : draft.vout) recipients.push_back({CNoDestination{out.scriptPubKey}, 0, false});
    CCoinControl control;
    control.m_signal_bip125_rbf = false;
    auto funded = CreateTransaction(wallet, recipients, /*change_pos=*/std::nullopt, control, /*sign=*/false);
    if (!funded) throw JSONRPCError(RPC_WALLET_INSUFFICIENT_FUNDS, util::ErrorString(funded).original);

    CMutableTransaction tx{*funded->tx};
    for (const auto& in : tx.vin) {
        if (in.prevout == ToOutPoint(stake)) throw JSONRPCError(RPC_WALLET_ERROR, "Need a separate coin to pay the network fee");
    }

    uint256 digest;
    const CTransaction unsigned_tx{tx};
    const bool ok = type == StakeIntent::BOND ?
        EmbeddedBondTransactionDigest(unsigned_tx, intent, proof.owner, genesis, proof.nonce, amount, STAKE_DIGEST_HEIGHT, digest) :
        EmbeddedExitDigest(unsigned_tx, intent, genesis, proof.nonce, digest);
    CPubKey signer;
    if (!ok || wallet.SignStakeDigest(digest, owner, signer, proof.signature) != SigningResult::OK || signer != proof.owner) {
        throw JSONRPCError(RPC_WALLET_ERROR, "Could not authorize the staking request");
    }
    for (auto& out : tx.vout) {
        StakeProofCarrier placeholder;
        if (DecodeStakeProofCarrier(out.scriptPubKey, placeholder)) out.scriptPubKey = EncodeStakeProofCarrier(proof);
    }
    if (!wallet.SignTransaction(tx)) throw JSONRPCError(RPC_WALLET_ERROR, "Signing transaction failed");
    Broadcast(wallet, tx);
    return tx.GetHash().ToUint256();
}

} // namespace

RPCHelpMan preparestake()
{
    return RPCHelpMan{"preparestake",
        "\nStep 1 of staking: move coins to a new address in this wallet, ready to stake.\n"
        "The coins stay spendable until startstake is used. They need " + ToString(PROPOSED_MIN_CONFIRMATIONS) + " confirmations first.\n" + HELP_REQUIRING_PASSPHRASE,
        {{"amount", RPCArg::Type::AMOUNT, RPCArg::Optional::NO, "Amount to stake, at least " + FormatMoney(MINIMUM_STAKE)}},
        RPCResult{RPCResult::Type::OBJ, "", "", {
            {RPCResult::Type::STR_HEX, "txid", "Transaction id"},
            {RPCResult::Type::NUM, "vout", "Output number"},
            {RPCResult::Type::STR, "address", "The address holding the coins"},
        }},
        RPCExamples{HelpExampleCli("preparestake", "1000")},
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
{
    const std::shared_ptr<CWallet> wallet = GetWalletForJSONRPCRequest(request);
    if (!wallet) return UniValue::VNULL;
    wallet->BlockUntilSyncedToCurrentChain();
    int next_height;
    LoadStakes(*wallet, next_height);

    LOCK(wallet->cs_wallet);
    CheckCanSign(*wallet);
    const CAmount amount = AmountFromValue(request.params[0]);
    if (amount < MINIMUM_STAKE) throw JSONRPCError(RPC_INVALID_PARAMETER, "The smallest stake is " + FormatMoney(MINIMUM_STAKE));
    const auto dest = wallet->GetNewDestination(OutputType::BECH32, "stake");
    if (!dest) throw JSONRPCError(RPC_WALLET_KEYPOOL_RAN_OUT, util::ErrorString(dest).original);
    auto res = CreateTransaction(*wallet, {{*dest, amount, false}}, /*change_pos=*/std::nullopt, CCoinControl{}, true);
    if (!res) throw JSONRPCError(RPC_WALLET_INSUFFICIENT_FUNDS, util::ErrorString(res).original);
    Broadcast(*wallet, CMutableTransaction{*res->tx});

    UniValue result(UniValue::VOBJ);
    result.pushKV("txid", res->tx->GetHash().GetHex());
    const CScript script = GetScriptForDestination(*dest);
    for (size_t i = 0; i < res->tx->vout.size(); ++i) {
        if (res->tx->vout[i].scriptPubKey == script) result.pushKV("vout", uint64_t{i});
    }
    result.pushKV("address", EncodeDestination(*dest));
    return result;
},
    };
}

RPCHelpMan startstake()
{
    return RPCHelpMan{"startstake",
        "\nStep 2 of staking: lock prepared coins. They cannot be spent until the stake is stopped and withdrawn.\n" + HELP_REQUIRING_PASSPHRASE,
        {
            {"txid", RPCArg::Type::STR_HEX, RPCArg::Optional::NO, "Transaction id from preparestake"},
            {"vout", RPCArg::Type::NUM, RPCArg::Optional::NO, "Output number from preparestake"},
        },
        RPCResult{RPCResult::Type::STR_HEX, "txid", "The staking request's transaction id"},
        RPCExamples{HelpExampleCli("startstake", "\"txid\" 0")},
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
{
    const std::shared_ptr<CWallet> wallet = GetWalletForJSONRPCRequest(request);
    if (!wallet) return UniValue::VNULL;
    wallet->BlockUntilSyncedToCurrentChain();
    int next_height;
    const auto snapshot = LoadStakes(*wallet, next_height);

    LOCK(wallet->cs_wallet);
    CheckCanSign(*wallet);
    const uint256 txid = ParseHashV(request.params[0], "txid");
    const int vout = request.params[1].getInt<int>();
    const CWalletTx* wtx = wallet->GetWalletTx(txid);
    if (!wtx || vout < 0 || static_cast<size_t>(vout) >= wtx->tx->vout.size()) {
        throw JSONRPCError(RPC_INVALID_PARAMETER, "That coin is not in this wallet");
    }
    const COutPoint outpoint{wtx->tx->GetHash(), static_cast<uint32_t>(vout)};
    const CTxOut& coin = wtx->tx->vout[vout];
    CTxDestination dest;
    const auto* owner = ExtractDestination(coin.scriptPubKey, dest) ? std::get_if<WitnessV0KeyHash>(&dest) : nullptr;
    if (!owner) throw JSONRPCError(RPC_INVALID_PARAMETER, "Only coins on a native SegWit (bech32) address can be staked");
    if (wallet->IsSpent(outpoint)) throw JSONRPCError(RPC_INVALID_PARAMETER, "That coin has already been spent");
    if (coin.nValue < MINIMUM_STAKE) throw JSONRPCError(RPC_INVALID_PARAMETER, "The smallest stake is " + FormatMoney(MINIMUM_STAKE));
    const int depth = wallet->GetTxDepthInMainChain(*wtx);
    if (depth < static_cast<int>(PROPOSED_MIN_CONFIRMATIONS)) {
        throw JSONRPCError(RPC_INVALID_PARAMETER, strprintf("The coin has %d of %d confirmations needed", std::max(depth, 0), PROPOSED_MIN_CONFIRMATIONS));
    }
    if (snapshot.bonds.count(uint160{*owner}.GetHex())) throw JSONRPCError(RPC_INVALID_PARAMETER, "This address is already staking");

    const bool was_locked = wallet->IsLockedCoin(outpoint);
    LockStakedCoin(*wallet, outpoint);
    try {
        return SendStakeRequest(*wallet, StakeIntent::BOND, *owner,
            StakeOutpoint{txid, outpoint.n}, coin.nValue).GetHex();
    } catch (...) {
        if (!was_locked) {
            WalletBatch batch{wallet->GetDatabase()};
            wallet->UnlockCoin(outpoint, &batch);
        }
        throw;
    }
},
    };
}

RPCHelpMan stopstake()
{
    return RPCHelpMan{"stopstake",
        "\nStop earning on a stake. The coins can be withdrawn " + ToString(PROPOSED_UNBONDING_BLOCKS) + " blocks later.\n" + HELP_REQUIRING_PASSPHRASE,
        {{"address", RPCArg::Type::STR, RPCArg::Optional::NO, "The staking address"}},
        RPCResult{RPCResult::Type::STR_HEX, "txid", "The request's transaction id"},
        RPCExamples{HelpExampleCli("stopstake", "\"address\"")},
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
{
    const std::shared_ptr<CWallet> wallet = GetWalletForJSONRPCRequest(request);
    if (!wallet) return UniValue::VNULL;
    wallet->BlockUntilSyncedToCurrentChain();
    int next_height;
    const auto snapshot = LoadStakes(*wallet, next_height);

    LOCK(wallet->cs_wallet);
    CheckCanSign(*wallet);
    const auto owner = ParseOwner(request.params[0]);
    const auto& stake = FindStake(snapshot, owner);
    if (stake.phase == BondPhase::PENDING) {
        throw JSONRPCError(RPC_INVALID_PARAMETER, strprintf("This stake is still starting. It can be stopped after block %d", stake.eligible_height));
    }
    if (stake.phase == BondPhase::EXIT_PENDING) throw JSONRPCError(RPC_INVALID_PARAMETER, "This stake is already stopping");
    LockStakedCoin(*wallet, ToOutPoint(stake.outpoint)); // also covers a wallet restored from backup
    return SendStakeRequest(*wallet, StakeIntent::EXIT, owner, stake.outpoint, stake.committed).GetHex();
},
    };
}

RPCHelpMan withdrawstake()
{
    return RPCHelpMan{"withdrawstake",
        "\nReturn a stopped stake and all of its rewards to a new address in this wallet.\n" + HELP_REQUIRING_PASSPHRASE,
        {{"address", RPCArg::Type::STR, RPCArg::Optional::NO, "The staking address"}},
        RPCResult{RPCResult::Type::OBJ, "", "", {
            {RPCResult::Type::STR_HEX, "txid", "Transaction id"},
            {RPCResult::Type::STR_AMOUNT, "amount", "Amount returned after the fee"},
            {RPCResult::Type::STR_AMOUNT, "rewards", "Rewards included"},
            {RPCResult::Type::STR_AMOUNT, "fee", "Network fee"},
        }},
        RPCExamples{HelpExampleCli("withdrawstake", "\"address\"")},
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
{
    const std::shared_ptr<CWallet> wallet = GetWalletForJSONRPCRequest(request);
    if (!wallet) return UniValue::VNULL;
    wallet->BlockUntilSyncedToCurrentChain();
    int next_height;
    const auto snapshot = LoadStakes(*wallet, next_height);

    LOCK(wallet->cs_wallet);
    CheckCanSign(*wallet);
    const auto owner = ParseOwner(request.params[0]);
    const auto& stake = FindStake(snapshot, owner);
    if (stake.phase != BondPhase::EXIT_PENDING) throw JSONRPCError(RPC_INVALID_PARAMETER, "Use stopstake first");
    if (static_cast<uint32_t>(next_height) < stake.withdraw_height) {
        throw JSONRPCError(RPC_INVALID_PARAMETER, strprintf("This stake can be withdrawn after block %d", stake.withdraw_height - 1));
    }
    const COutPoint outpoint = ToOutPoint(stake.outpoint);
    if (wallet->IsSpent(outpoint)) throw JSONRPCError(RPC_INVALID_PARAMETER, "This withdrawal was already sent");
    const auto dest = wallet->GetNewDestination(OutputType::BECH32, "");
    if (!dest) throw JSONRPCError(RPC_WALLET_KEYPOOL_RAN_OUT, util::ErrorString(dest).original);

    CMutableTransaction tx;
    tx.vin.emplace_back(outpoint);
    tx.vout.emplace_back(stake.committed + stake.accrued, GetScriptForDestination(*dest));
    tx.vout.emplace_back(0, EncodeStakeEnvelope({StakeIntent::WITHDRAW, stake.outpoint, uint160{owner}}));
    const auto size = CalculateMaximumSignedTxSize(CTransaction{tx}, wallet.get(), nullptr);
    if (size.vsize < 0) throw JSONRPCError(RPC_WALLET_ERROR, "This wallet does not hold the key for that address");
    const CAmount fee = GetMinimumFee(*wallet, size.vsize, CCoinControl{}, nullptr);
    tx.vout[0].nValue -= fee;
    if (!wallet->SignTransaction(tx)) throw JSONRPCError(RPC_WALLET_ERROR, "Signing transaction failed");
    Broadcast(*wallet, tx);

    UniValue result(UniValue::VOBJ);
    result.pushKV("txid", tx.GetHash().GetHex());
    result.pushKV("amount", ValueFromAmount(tx.vout[0].nValue));
    result.pushKV("rewards", ValueFromAmount(stake.accrued));
    result.pushKV("fee", ValueFromAmount(fee));
    return result;
},
    };
}

RPCHelpMan liststakes()
{
    return RPCHelpMan{"liststakes",
        "\nList this wallet's stakes.\n", {},
        RPCResult{RPCResult::Type::ARR, "", "", {{RPCResult::Type::OBJ, "", "", {
            {RPCResult::Type::STR, "address", "The staking address"},
            {RPCResult::Type::STR_AMOUNT, "amount", "Staked amount"},
            {RPCResult::Type::STR_AMOUNT, "rewards", "Rewards earned, paid on withdrawal"},
            {RPCResult::Type::STR, "status", "starting, earning, stopping or withdrawable"},
            {RPCResult::Type::NUM, "blocks_left", "Blocks until the next status"},
        }}}},
        RPCExamples{HelpExampleCli("liststakes", "")},
        [&](const RPCHelpMan& self, const JSONRPCRequest& request) -> UniValue
{
    const std::shared_ptr<CWallet> wallet = GetWalletForJSONRPCRequest(request);
    if (!wallet) return UniValue::VNULL;
    wallet->BlockUntilSyncedToCurrentChain();
    int next_height;
    const auto snapshot = LoadStakes(*wallet, next_height);

    LOCK(wallet->cs_wallet);
    UniValue result(UniValue::VARR);
    for (const auto& [id, stake] : snapshot.bonds) {
        uint160 hash;
        hash.SetHex(id);
        const WitnessV0KeyHash owner{hash};
        if (!(wallet->IsMine(owner) & ISMINE_SPENDABLE)) continue;
        const int64_t until = stake.phase == BondPhase::PENDING ? stake.eligible_height + 1 : stake.withdraw_height;
        UniValue entry(UniValue::VOBJ);
        entry.pushKV("address", EncodeDestination(owner));
        entry.pushKV("amount", ValueFromAmount(stake.committed));
        entry.pushKV("rewards", ValueFromAmount(stake.accrued));
        entry.pushKV("status", StakeStatus(stake, next_height));
        entry.pushKV("blocks_left", std::max<int64_t>(0, until - next_height));
        result.push_back(entry);
    }
    return result;
},
    };
}

} // namespace wallet
