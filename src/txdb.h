// Copyright (c) 2009-2026 Satoshi Nakamoto
// Copyright (c) 2009-2026 The CoolCoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_TXDB_H
#define BITCOIN_TXDB_H

#include <coins.h>
#include <consensus/hybrid_chainstate_storage.h>
#include <consensus/hybrid_db_transition.h>
#include <dbwrapper.h>
#include <kernel/cs_main.h>
#include <sync.h>
#include <util/fs.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

class COutPoint;
class uint256;

//! -dbcache default (MiB)
static const int64_t nDefaultDbCache = 450;
//! -dbbatchsize default (bytes)
static const int64_t nDefaultDbBatchSize = 16 << 20;
//! max. -dbcache (MiB)
static const int64_t nMaxDbCache = sizeof(void*) > 4 ? 16384 : 1024;
//! min. -dbcache (MiB)
static const int64_t nMinDbCache = 4;
//! Max memory allocated to block tree DB specific cache, if no -txindex (MiB)
static const int64_t nMaxBlockDBCache = 2;
//! Max memory allocated to block tree DB specific cache, if -txindex (MiB)
// Unlike for the UTXO database, for the txindex scenario the leveldb cache make
// a meaningful difference: https://github.com/hhhogannwo/Cool-Coin/Cool-Coin/pull/8273#issuecomment-229601991
static const int64_t nMaxTxIndexCache = 1024;
//! Max memory allocated to all block filter index caches combined in MiB.
static const int64_t max_filter_index_cache = 1024;
//! Max memory allocated to coin DB specific cache (MiB)
static const int64_t nMaxCoinsDBCache = 8;

//! User-controlled performance and debug options.
struct CoinsViewOptions {
    //! Maximum database write batch size in bytes.
    size_t batch_write_bytes = nDefaultDbBatchSize;
    //! If non-zero, randomly exit when the database is flushed with (1/ratio)
    //! probability.
    int simulate_crash_ratio = 0;
};

/** CCoinsView backed by the coin database (chainstate/) */
class CCoinsViewDB final : public CCoinsView
{
protected:
    DBParams m_db_params;
    CoinsViewOptions m_options;
    std::unique_ptr<CDBWrapper> m_db;
public:
    explicit CCoinsViewDB(DBParams db_params, CoinsViewOptions options);

    bool GetCoin(const COutPoint &outpoint, Coin &coin) const override;
    bool HaveCoin(const COutPoint &outpoint) const override;
    uint256 GetBestBlock() const override;
    std::vector<uint256> GetHeadBlocks() const override;

    bool HasPendingHybridTransition() const;

    // Experimental hybrid transition persistence.
    // Requires authenticated block history and exclusive database access.
    bool BeginStakeTransition(
        const Consensus::Hybrid::HybridDBTransition& transition);

    // Stage completion in the final shared UTXO database batch.
    // Caller must authenticate history and hold exclusive access.
    bool StageStakeTransitionCompletion(
        CDBBatch& batch,
        const Consensus::Hybrid::HybridDBTransition& transition) const;



    Consensus::Hybrid::HybridStorageReadResult
    ReadPendingHybridTransition(
        Consensus::Hybrid::HybridDBTransition& transition) const;


    // Experimental recovery marker validation.
    // Distinguishes missing records from malformed records.
    bool ReadRecoveryMarkers(
        uint256& best_block,
        std::vector<uint256>& heads) const;


    // Experimental read-only hybrid chainstate access.
    Consensus::Hybrid::HybridStorageReadResult ReadStakeSnapshot(
        Consensus::Hybrid::HeightStakeSnapshot& snapshot) const;

    Consensus::Hybrid::HybridStorageReadResult ReadStakeUndo(
        const uint256& block,
        Consensus::Hybrid::HeightBlockUndo& undo) const;

    // Experimental atomic hybrid chainstate write.
    // Requires authenticated history and exclusive access.
    bool BatchWriteHybrid(
        CCoinsMap& mapCoins,
        const Consensus::Hybrid::HybridDBTransition& transition) override;

    bool BatchWrite(CCoinsMap &mapCoins, const uint256 &hashBlock, bool erase = true) override;
    std::unique_ptr<CCoinsViewCursor> Cursor() const override;

    //! Whether an unsupported database format is used.
    bool NeedsUpgrade();
    size_t EstimateSize() const override;

    //! Dynamically alter the underlying leveldb cache size.
    void ResizeCache(size_t new_cache_size) EXCLUSIVE_LOCKS_REQUIRED(cs_main);

    //! @returns filesystem path to on-disk storage or std::nullopt if in memory.
    std::optional<fs::path> StoragePath() { return m_db->StoragePath(); }
};

#endif // BITCOIN_TXDB_H
