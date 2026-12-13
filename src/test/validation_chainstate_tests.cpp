// Copyright (c) 2020-2022 The CoolCoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.
//
#include <chainparams.h>
#include <consensus/hybrid_db_journal.h>
#include <consensus/validation.h>
#include <random.h>
#include <rpc/blockchain.h>
#include <sync.h>
#include <test/util/chainstate.h>
#include <test/util/coins.h>
#include <test/util/random.h>
#include <test/util/setup_common.h>
#include <uint256.h>
#include <validation.h>
#include <txdb.h>

#include <vector>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(validation_chainstate_tests, ChainTestingSetup)

//! Test resizing coins-related Chainstate caches during runtime.
//!
BOOST_AUTO_TEST_CASE(validation_chainstate_resize_caches)
{
    ChainstateManager& manager = *Assert(m_node.chainman);
    CTxMemPool& mempool = *Assert(m_node.mempool);
    Chainstate& c1 = WITH_LOCK(cs_main, return manager.InitializeChainstate(&mempool));
    c1.InitCoinsDB(
        /*cache_size_bytes=*/1 << 23, /*in_memory=*/true, /*should_wipe=*/false);
    WITH_LOCK(::cs_main, c1.InitCoinsCache(1 << 23));
    BOOST_REQUIRE(c1.LoadGenesisBlock()); // Need at least one block loaded to be able to flush caches

    // Add a coin to the in-memory cache, upsize once, then downsize.
    {
        LOCK(::cs_main);
        const auto outpoint = AddTestCoin(c1.CoinsTip());

        // Set a meaningless bestblock value in the coinsview cache - otherwise we won't
        // flush during ResizecoinsCaches() and will subsequently hit an assertion.
        c1.CoinsTip().SetBestBlock(InsecureRand256());

        BOOST_CHECK(c1.CoinsTip().HaveCoinInCache(outpoint));

        c1.ResizeCoinsCaches(
            1 << 24,  // upsizing the coinsview cache
            1 << 22  // downsizing the coinsdb cache
        );

        // View should still have the coin cached, since we haven't destructed the cache on upsize.
        BOOST_CHECK(c1.CoinsTip().HaveCoinInCache(outpoint));

        c1.ResizeCoinsCaches(
            1 << 22,  // downsizing the coinsview cache
            1 << 23  // upsizing the coinsdb cache
        );

        // The view cache should be empty since we had to destruct to downsize.
        BOOST_CHECK(!c1.CoinsTip().HaveCoinInCache(outpoint));
    }
}

//! Test UpdateTip behavior for both active and background chainstates.
//!
//! When run on the background chainstate, UpdateTip should do a subset
//! of what it does for the active chainstate.
BOOST_FIXTURE_TEST_CASE(chainstate_update_tip, TestChain100Setup)
{
    ChainstateManager& chainman = *Assert(m_node.chainman);
    uint256 curr_tip = ::g_best_block;

    // Mine 10 more blocks, putting at us height 110 where a valid assumeutxo value can
    // be found.
    mineBlocks(10);

    // After adding some blocks to the tip, best block should have changed.
    BOOST_CHECK(::g_best_block != curr_tip);

    // Grab block 1 from disk; we'll add it to the background chain later.
    std::shared_ptr<CBlock> pblockone = std::make_shared<CBlock>();
    {
        LOCK(::cs_main);
        chainman.m_blockman.ReadBlockFromDisk(*pblockone, *chainman.ActiveChain()[1]);
    }

    BOOST_REQUIRE(CreateAndActivateUTXOSnapshot(
        this, NoMalleation, /*reset_chainstate=*/ true));

    // Ensure our active chain is the snapshot chainstate.
    BOOST_CHECK(WITH_LOCK(::cs_main, return chainman.IsSnapshotActive()));

    curr_tip = ::g_best_block;

    // Mine a new block on top of the activated snapshot chainstate.
    mineBlocks(1);  // Defined in TestChain100Setup.

    // After adding some blocks to the snapshot tip, best block should have changed.
    BOOST_CHECK(::g_best_block != curr_tip);

    curr_tip = ::g_best_block;

    BOOST_CHECK_EQUAL(chainman.GetAll().size(), 2);

    Chainstate& background_cs{*[&] {
        for (Chainstate* cs : chainman.GetAll()) {
            if (cs != &chainman.ActiveChainstate()) {
                return cs;
            }
        }
        assert(false);
    }()};

    // Append the first block to the background chain.
    BlockValidationState state;
    CBlockIndex* pindex = nullptr;
    const CChainParams& chainparams = Params();
    bool newblock = false;

    // TODO: much of this is inlined from ProcessNewBlock(); just reuse PNB()
    // once it is changed to support multiple chainstates.
    {
        LOCK(::cs_main);
        bool checked = CheckBlock(*pblockone, state, chainparams.GetConsensus());
        BOOST_CHECK(checked);
        bool accepted = chainman.AcceptBlock(
            pblockone, state, &pindex, true, nullptr, &newblock, true);
        BOOST_CHECK(accepted);
    }

    // UpdateTip is called here
    bool block_added = background_cs.ActivateBestChain(state, pblockone);

    // Ensure tip is as expected
    BOOST_CHECK_EQUAL(background_cs.m_chain.Tip()->GetBlockHash(), pblockone->GetHash());

    // g_best_block should be unchanged after adding a block to the background
    // validation chain.
    BOOST_CHECK(block_added);
    BOOST_CHECK_EQUAL(curr_tip, ::g_best_block);
}


BOOST_AUTO_TEST_CASE(hybrid_production_recovery_security)
{
    ChainstateManager& manager = *Assert(m_node.chainman);
    CTxMemPool& mempool = *Assert(m_node.mempool);

    Chainstate& chainstate = WITH_LOCK(
        cs_main, return manager.InitializeChainstate(&mempool));

    chainstate.InitCoinsDB(
        /*cache_size_bytes=*/1 << 23,
        /*in_memory=*/true,
        /*should_wipe=*/false);

    // A fresh database must allow ordinary startup.
    BOOST_REQUIRE(chainstate.ReplayBlocks());

    uint256 tip;
    tip.SetHex("123456");

    {
        LOCK(cs_main);

        CCoinsViewCache cache(&chainstate.CoinsDB());

        cache.SetBestBlock(tip);

        BOOST_REQUIRE(cache.Flush());

        BOOST_CHECK(
            chainstate.CoinsDB().GetBestBlock() == tip);

        BOOST_CHECK(
            !chainstate.CoinsDB().HasPendingHybridTransition());
    }

    // A clean database must allow ordinary recovery.
    BOOST_REQUIRE(chainstate.ReplayBlocks());

    {
        LOCK(cs_main);

        BOOST_CHECK(
            chainstate.CoinsDB().GetBestBlock() == tip);

        BOOST_CHECK(
            chainstate.CoinsDB().GetHeadBlocks().empty());
    }
}

BOOST_AUTO_TEST_CASE(hybrid_production_recovery_rejection)
{
    using namespace Consensus::Hybrid;

    ChainstateManager& manager = *Assert(m_node.chainman);
    CTxMemPool& mempool = *Assert(m_node.mempool);

    Chainstate& chainstate = WITH_LOCK(
        cs_main, return manager.InitializeChainstate(&mempool));

    const fs::path db_name{"hybrid-recovery-rejection"};

    const auto reopen = [&]() {
        LOCK(cs_main);
        chainstate.ResetCoinsViews();
        chainstate.InitCoinsDB(
            1 << 23, false, false, db_name);
    };

    reopen();

    BOOST_REQUIRE(chainstate.ReplayBlocks());

    const auto path = WITH_LOCK(
        cs_main, return chainstate.CoinsDB().StoragePath());

    BOOST_REQUIRE(path.has_value());

    DBParams params{
        .path = *path,
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = true
    };

    constexpr uint8_t BEST{'B'};
    constexpr uint8_t HEADS{'H'};

    uint256 old_tip;
    uint256 new_tip;

    old_tip.SetHex("49999");
    new_tip.SetHex("50000");

    const auto close = [&]() {
        LOCK(cs_main);
        chainstate.ResetCoinsViews();
    };

    HybridDBTransition transition;
    transition.old_tip = old_tip;
    transition.new_tip = new_tip;

    BOOST_REQUIRE(ValidateHybridDBTransition(transition));

    // Valid pending journal must block ordinary recovery.
    close();

    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Write(BEST, old_tip, true));
        BOOST_REQUIRE(BeginHybridTransition(db, transition));
    }

    reopen();

    BOOST_CHECK(!chainstate.ReplayBlocks());

    // Rejected recovery must preserve the journal.
    close();

    {
        CDBWrapper db(params);

        HybridDBTransition stored;

        BOOST_REQUIRE(
            ReadHybridTransition(db, stored) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(stored.old_tip == old_tip);
        BOOST_CHECK(stored.new_tip == new_tip);

        uint256 best;
        BOOST_REQUIRE(db.ReadExact(BEST, best));
        BOOST_CHECK(best == old_tip);

        // Replace with a deliberately truncated journal.
        BOOST_REQUIRE(db.Write(
            DB_HYBRID_TRANSITION, uint8_t{1}, true));
    }

    reopen();

    BOOST_CHECK(!chainstate.ReplayBlocks());

    close();

    {
        CDBWrapper db(params);

        uint8_t corrupted{0};

        BOOST_REQUIRE(db.ReadExact(
            DB_HYBRID_TRANSITION, corrupted));

        BOOST_CHECK_EQUAL(corrupted, 1);

        // Remove journal only inside this isolated test.
        BOOST_REQUIRE(db.Erase(
            DB_HYBRID_TRANSITION, true));

        // Conflicting recovery markers.
        BOOST_REQUIRE(db.Write(
            HEADS,
            std::vector<uint256>{new_tip, old_tip},
            true));
    }

    reopen();

    BOOST_CHECK(!chainstate.ReplayBlocks());

    close();

    {
        CDBWrapper db(params);

        BOOST_CHECK(db.Exists(BEST));
        BOOST_CHECK(db.Exists(HEADS));

        BOOST_REQUIRE(db.Erase(BEST, true));

        // Malformed recovery marker.
        BOOST_REQUIRE(db.Write(
            HEADS, uint8_t{1}, true));
    }

    reopen();

    BOOST_CHECK(!chainstate.ReplayBlocks());

    close();

    {
        CDBWrapper db(params);

        uint8_t corrupted{0};

        BOOST_REQUIRE(db.ReadExact(HEADS, corrupted));
        BOOST_CHECK_EQUAL(corrupted, 1);

        BOOST_REQUIRE(db.Erase(HEADS, true));
        BOOST_REQUIRE(db.Write(BEST, old_tip, true));
    }

    reopen();

    // Ordinary recovery works again after restoring
    // the clean test database.
    BOOST_REQUIRE(chainstate.ReplayBlocks());

    {
        LOCK(cs_main);

        BOOST_CHECK(
            chainstate.CoinsDB().GetBestBlock() == old_tip);

        BOOST_CHECK(
            !chainstate.CoinsDB().HasPendingHybridTransition());

        BOOST_CHECK(
            chainstate.CoinsDB().GetHeadBlocks().empty());
    }
}

BOOST_AUTO_TEST_SUITE_END()
