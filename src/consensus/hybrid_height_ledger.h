// Copyright (c) 2026 The CoolCoin developers
// EXPERIMENTAL height-aware stake ledger; NOT blockchain consensus.
// Events and block hashes must originate from a consensus-validated chain.
// No funds are locked by this header, and no wallet or RPC input is trusted.
#ifndef COOLCOIN_CONSENSUS_HYBRID_HEIGHT_LEDGER_H
#define COOLCOIN_CONSENSUS_HYBRID_HEIGHT_LEDGER_H

#include <consensus/hybrid_lifecycle.h>
#include <consensus/hybrid_reward_math.h>
#include <consensus/hybrid_state_undo.h>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Consensus::Hybrid {

struct HeightBond {
    StakeOutpoint outpoint;
    BondPhase phase{BondPhase::PENDING};
    uint32_t eligible_height{0};
    uint32_t withdraw_height{0};
    CAmount committed{0};
    // Rewards earned so far. Paid only by the WITHDRAW transaction.
    CAmount accrued{0};

    SERIALIZE_METHODS(HeightBond, obj)
    {
        uint8_t phase = static_cast<uint8_t>(obj.phase);
        READWRITE(
            obj.outpoint,
            phase,
            obj.eligible_height,
            obj.withdraw_height,
            obj.committed,
            obj.accrued);
        if constexpr (std::is_same_v<Operation, ActionUnserialize>) {
            if (phase > static_cast<uint8_t>(BondPhase::EXIT_PENDING)) {
                throw std::ios_base::failure("Invalid hybrid bond phase");
            }
            obj.phase = static_cast<BondPhase>(phase);
        }
    }
};

// Plain-language state of a stake for RPC and wallet displays.
inline const char* StakeStatus(const HeightBond& bond, uint32_t next_height)
{
    switch (bond.phase) {
    case BondPhase::PENDING: return "starting";
    case BondPhase::BONDED: return "earning";
    case BondPhase::EXIT_PENDING: break;
    }
    return next_height >= bond.withdraw_height ? "withdrawable" : "stopping";
}

struct HeightBlockUndo {
    uint256 previous_tip;
    uint256 block;
    uint32_t previous_height{0};
    bool previous_initialized{false};
    std::map<std::string, HeightBond> previous_bonds;
    std::set<StakeOutpoint> previous_claims;

    SERIALIZE_METHODS(HeightBlockUndo, obj)
    {
        READWRITE(
            obj.previous_tip,
            obj.block,
            obj.previous_height,
            obj.previous_initialized,
            obj.previous_bonds,
            obj.previous_claims);
    }
};


// Experimental serialized snapshot of the height-aware staking ledger.
// Persistence and consensus integration are not yet implemented.
struct HeightStakeSnapshot {
    uint256 tip;
    uint32_t height{0};
    bool initialized{false};
    std::map<std::string, HeightBond> bonds;
    std::set<StakeOutpoint> claims;

    SERIALIZE_METHODS(HeightStakeSnapshot, obj)
    {
        READWRITE(
            obj.tip,
            obj.height,
            obj.initialized,
            obj.bonds,
            obj.claims);
    }
};

class HeightStakeLedger {
public:
    // Height zero may be used as the first fixture block.
    bool Apply(const uint256& parent, const uint256& block, uint32_t height,
               const std::vector<StakeEvent>& events, HeightBlockUndo& undo,
               CAmount pos_budget = 0)
    {
        if (block.IsNull() || block == parent || parent != tip_) return false;
        if (initialized_ && (height != last_height_ + 1 || last_height_ == UINT32_MAX)) return false;
        auto bonds = bonds_;
        auto claims = claims_;
        for (const auto& event : events) {
            if (event.validator.empty()) return false;
            auto it = bonds.find(event.validator);
            switch (event.type) {
            case StakeEventType::BOND:
                if (event.outpoint.txid.IsNull() ||
                    event.committed < MINIMUM_STAKE ||
                    event.committed > MAX_MONEY ||
                    it != bonds.end() || claims.count(event.outpoint) ||
                    height > UINT32_MAX - PROPOSED_MIN_CONFIRMATIONS) return false;
                bonds.emplace(event.validator, HeightBond{event.outpoint, BondPhase::PENDING,
                    height + PROPOSED_MIN_CONFIRMATIONS, 0});
                bonds.at(event.validator).committed = event.committed;
                claims.insert(event.outpoint);
                break;
            case StakeEventType::EXIT:
                if (it == bonds.end() || it->second.phase != BondPhase::BONDED ||
                    it->second.outpoint.txid != event.outpoint.txid ||
                    it->second.outpoint.vout != event.outpoint.vout ||
                    height > UINT32_MAX - PROPOSED_UNBONDING_BLOCKS) return false;
                it->second.phase = BondPhase::EXIT_PENDING;
                it->second.withdraw_height = height + PROPOSED_UNBONDING_BLOCKS;
                break;
            case StakeEventType::WITHDRAW: {
                // The exit must exist in parent state; cannot exit and
                // withdraw within the same block, even if event order changes.
                const auto prior = bonds_.find(event.validator);
                if (prior == bonds_.end() || prior->second.phase != BondPhase::EXIT_PENDING ||
                    height < prior->second.withdraw_height ||
                    it == bonds.end() ||
                    it->second.outpoint.txid != event.outpoint.txid ||
                    it->second.outpoint.vout != event.outpoint.vout) return false;
                claims.erase(it->second.outpoint);
                bonds.erase(it);
                break;
            }
            default:
                return false;
            }
        }
        // Credit this block's staking subsidy to everyone who was bonded in the
        // parent state. New bonds cannot earn retroactively.
        std::vector<std::string> earners;
        std::vector<CAmount> weights;
        for (const auto& [id, bond] : bonds_) {
            if (bond.phase != BondPhase::BONDED) continue;
            earners.push_back(id);
            weights.push_back(bond.committed);
        }
        const auto rewards = AllocateRewards(weights, pos_budget);
        if (!rewards.valid) return false;
        for (size_t i = 0; i < earners.size(); ++i) {
            // A bonded stake must exit before it can withdraw, so it still exists.
            auto& bond = bonds.at(earners[i]);
            if (bond.accrued > MAX_MONEY - rewards.entries[i].reward) return false;
            bond.accrued += rewards.entries[i].reward;
        }
        // Eligibility changes by block height even when there are no events.
        for (auto& [id, bond] : bonds) {
            if (bond.phase == BondPhase::PENDING && height >= bond.eligible_height)
                bond.phase = BondPhase::BONDED;
        }
        HeightBlockUndo next;
        next.previous_tip = tip_;
        next.block = block;
        next.previous_height = last_height_;
        next.previous_initialized = initialized_;
        next.previous_bonds = bonds_;
        next.previous_claims = claims_;
        bonds_.swap(bonds);
        claims_.swap(claims);
        tip_ = block;
        last_height_ = height;
        initialized_ = true;
        undo = std::move(next);
        return true;
    }

    bool Disconnect(const HeightBlockUndo& undo)
    {
        // Prototype only: undo records must be supplied by trusted chainstate.
        // Check structural consistency before applying caller-supplied undo.
        if (tip_ != undo.block || undo.block.IsNull() ||
            undo.previous_tip == undo.block ||
            (undo.previous_initialized &&
             (last_height_ == 0 || undo.previous_height != last_height_ - 1)) ||
            (!undo.previous_initialized && !undo.previous_tip.IsNull())) return false;
        std::set<StakeOutpoint> derived;
        for (const auto& [id, record] : undo.previous_bonds) {
            if (id.empty() || !derived.insert(record.outpoint).second) return false;
        }
        if (derived != undo.previous_claims) return false;
        bonds_ = undo.previous_bonds;
        claims_ = undo.previous_claims;
        tip_ = undo.previous_tip;
        last_height_ = undo.previous_height;
        initialized_ = undo.previous_initialized;
        return true;
    }

    bool IsLocked(const StakeOutpoint& outpoint) const { return claims_.count(outpoint) != 0; }
    bool IsBonded(const std::string& id) const
    {
        const auto it = bonds_.find(id);
        return it != bonds_.end() && it->second.phase == BondPhase::BONDED;
    }
    bool CanWithdraw(const std::string& id, uint32_t height) const
    {
        const auto it = bonds_.find(id);
        return it != bonds_.end() && it->second.phase == BondPhase::EXIT_PENDING &&
               height >= it->second.withdraw_height;
    }

    // Export experimental staking ledger state.
    HeightStakeSnapshot Snapshot() const
    {
        HeightStakeSnapshot snapshot;
        snapshot.tip = tip_;
        snapshot.height = last_height_;
        snapshot.initialized = initialized_;
        snapshot.bonds = bonds_;
        snapshot.claims = claims_;
        return snapshot;
    }


    // Experimental restoration of trusted staking snapshots.
    // Structural validation does not establish chain authenticity.
    bool Restore(const HeightStakeSnapshot& snapshot)
    {
        if (!snapshot.initialized || snapshot.tip.IsNull())
            return false;

        std::set<StakeOutpoint> derived;

        for (const auto& [id, bond] : snapshot.bonds) {
            if (id.empty() ||
                bond.outpoint.txid.IsNull() ||
                bond.committed < MINIMUM_STAKE ||
                bond.committed > MAX_MONEY ||
                bond.accrued < 0 || bond.accrued > MAX_MONEY ||
                (bond.phase == BondPhase::PENDING && bond.accrued != 0) ||
                !derived.insert(bond.outpoint).second)
                return false;

            switch (bond.phase) {
            case BondPhase::PENDING:
                if (bond.eligible_height <= snapshot.height ||
                    bond.eligible_height - snapshot.height >
                        PROPOSED_MIN_CONFIRMATIONS ||
                    bond.withdraw_height != 0)
                    return false;
                break;

            case BondPhase::BONDED:
                if (bond.eligible_height > snapshot.height ||
                    bond.withdraw_height != 0)
                    return false;
                break;

            case BondPhase::EXIT_PENDING: {
                if (bond.eligible_height > snapshot.height ||
                    bond.withdraw_height < PROPOSED_UNBONDING_BLOCKS)
                    return false;

                const uint32_t exit_height =
                    bond.withdraw_height - PROPOSED_UNBONDING_BLOCKS;

                if (exit_height <= bond.eligible_height ||
                    exit_height > snapshot.height)
                    return false;

                break;
            }

            default:
                return false;
            }
        }

        if (derived != snapshot.claims)
            return false;

        auto bonds = snapshot.bonds;
        auto claims = snapshot.claims;

        bonds_.swap(bonds);
        claims_.swap(claims);
        tip_ = snapshot.tip;
        last_height_ = snapshot.height;
        initialized_ = true;

        return true;
    }

    const uint256& Tip() const { return tip_; }
    const std::map<std::string, HeightBond>& Records() const { return bonds_; }

private:
    uint256 tip_;
    uint32_t last_height_{0};
    bool initialized_{false};
    std::map<std::string, HeightBond> bonds_;
    std::set<StakeOutpoint> claims_;
};
} // namespace Consensus::Hybrid
#endif
