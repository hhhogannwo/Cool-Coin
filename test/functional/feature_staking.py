#!/usr/bin/env python3
# Copyright (c) 2026 The CoolCoin developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Test the staking life cycle end to end, including attempts to cheat."""

from decimal import Decimal

from test_framework.blocktools import add_witness_commitment, script_BIP34_coinbase_height
from test_framework.messages import CBlock, COIN, COutPoint, CTransaction, CTxIn, CTxOut, tx_from_hex
from test_framework.script import CScript, OP_TRUE
from test_framework.test_framework import BitcoinTestFramework
from test_framework.util import assert_equal, assert_greater_than, assert_raises_rpc_error

ACTIVATION = 150
MATURITY = 100
UNBONDING = 144


class StakingTest(BitcoinTestFramework):
    def add_options(self, parser):
        self.add_wallet_options(parser, legacy=False)

    def set_test_params(self):
        self.num_nodes = 2
        self.setup_clean_chain = True
        # Node 1 stands in for a pool: it mines, and never creates a stake.
        self.extra_args = [["-fallbackfee=0.0001"], ["-fallbackfee=0.0001"]]

    def skip_test_if_missing_module(self):
        self.skip_if_no_wallet()

    def mine(self, count=1, node=None):
        return self.generatetoaddress(node or self.nodes[1], count, self.pool_address)

    def submit(self, extra=0, txs=(), empty=False):
        """Mine the way ordinary pool software does: pay coinbasevalue to the
        pool and include every transaction from the template."""
        node = self.nodes[1]
        t = node.getblocktemplate({"rules": ["segwit"]})
        if empty or txs:
            extra -= sum(tx["fee"] for tx in t["transactions"])
        else:
            txs = [tx_from_hex(tx["data"]) for tx in t["transactions"]]
        coinbase = CTransaction()
        coinbase.vin = [CTxIn(COutPoint(0, 0xffffffff), script_BIP34_coinbase_height(t["height"]), 0xffffffff)]
        coinbase.vout = [CTxOut(t["coinbasevalue"] + extra, CScript([OP_TRUE]))]
        block = CBlock()
        block.nVersion = t["version"]
        block.hashPrevBlock = int(t["previousblockhash"], 16)
        block.nTime = t["curtime"]
        block.nBits = int(t["bits"], 16)
        coinbase.rehash()
        block.vtx = [coinbase]
        if txs:
            block.vtx += list(txs)
            for tx in block.vtx:
                tx.rehash()
            add_witness_commitment(block)
        block.hashMerkleRoot = block.calc_merkle_root()
        block.solve()
        result = node.submitblock(block.serialize().hex())
        if result is None:
            self.sync_blocks()
        return result

    def same_state(self):
        self.sync_blocks()
        a, b = (n.getstakinginfo() for n in self.nodes)
        assert_equal(a, b)
        return a

    def run_test(self):
        wallet, pool = self.nodes
        self.pool_address = pool.getnewaddress()
        self.generatetoaddress(wallet, 90, wallet.getnewaddress())
        self.mine(ACTIVATION - 92)
        info = self.same_state()
        assert_equal((info["height"], info["active"]), (148, False))
        assert_raises_rpc_error(-1, "Staking is not active", wallet.preparestake, 1000)
        self.mine()
        assert self.same_state()["active"]

        self.log.info("Blocks with nobody staking pay the miner only its share")
        assert_equal(self.submit(extra=32 * COIN), "bad-hybrid-coinbase-rewards")
        assert_equal(self.submit(), None)

        self.log.info("Prepare and start a stake")
        assert_raises_rpc_error(-8, "smallest stake", wallet.preparestake, 999)
        d = wallet.preparestake(1000)
        self.sync_mempools()
        assert_raises_rpc_error(-8, "of 100 confirmations", wallet.startstake, d["txid"], d["vout"])
        self.mine(MATURITY - 1)
        assert_raises_rpc_error(-8, "99 of 100", wallet.startstake, d["txid"], d["vout"])
        self.mine()
        outpoint = {"txid": d["txid"], "vout": d["vout"]}

        self.log.info("A request still works if other blocks arrive before it is mined")
        bond = wallet.startstake(**outpoint)
        self.sync_mempools()
        for _ in range(3):
            assert_equal(self.submit(empty=True), None)
        assert bond in pool.getrawmempool()
        assert_equal(self.submit(), None)
        assert_equal(pool.getrawmempool(), [])
        stake, = self.same_state()["stakes"]
        assert_equal((stake["address"], stake["amount"], stake["status"], stake["rewards"]), (d["address"], 1000, "starting", 0))
        assert_equal(pool.getstakinginfo(d["address"])["stakes"], [stake])
        assert_equal(pool.getstakinginfo(pool.getnewaddress())["stakes"], [])
        assert_equal(pool.liststakes(), [])
        assert_raises_rpc_error(-8, "already staking", wallet.startstake, **outpoint)
        assert_raises_rpc_error(-8, "still starting", wallet.stopstake, d["address"])

        self.log.info("Locked coins cannot be spent, in the mempool or in a block")
        assert_equal(wallet.listlockunspent(), [outpoint])
        raw = wallet.createrawtransaction([outpoint], {wallet.getnewaddress(): Decimal("999.999")})
        theft = wallet.signrawtransactionwithwallet(raw)["hex"]
        rejected = wallet.testmempoolaccept([theft])[0]
        assert_equal(rejected["allowed"], False)
        self.log.info(f"  mempool: {rejected['reject-reason']}")
        result = self.submit(txs=[tx_from_hex(theft)])
        assert result is not None
        self.log.info(f"  block: {result}")

        self.log.info("Rewards build up, and ordinary pool blocks stay valid")
        self.mine(stake["earning_from"] - pool.getblockcount() - 1)
        stake, = self.same_state()["stakes"]
        assert_equal((stake["status"], stake["rewards"]), ("earning", 0))
        expected = Decimal(0)
        for _ in range(3):
            expected += pool.getstakinginfo()["reward_per_block"]
            assert_equal(self.submit(), None)
            assert_equal(self.same_state()["stakes"][0]["rewards"], expected)
        assert_greater_than(expected, 0)
        assert_equal(self.submit(extra=1), "bad-hybrid-coinbase-rewards")
        assert_equal(wallet.liststakes()[0]["rewards"], expected)

        self.log.info("A second staker shares rewards in proportion")
        d2 = wallet.preparestake(3000)
        self.sync_mempools()
        self.mine(MATURITY)
        wallet.startstake(d2["txid"], d2["vout"])
        self.sync_mempools()
        self.mine(MATURITY + 1)
        before = {s["address"]: s for s in self.same_state()["stakes"]}
        assert_equal({s["status"] for s in before.values()}, {"earning"})
        share = pool.getstakinginfo()["reward_per_block"] / 4
        assert_greater_than(share, 0)
        self.mine()
        after = {s["address"]: s for s in self.same_state()["stakes"]}
        assert_equal(after[d["address"]]["rewards"] - before[d["address"]]["rewards"], share)
        assert_equal(after[d2["address"]]["rewards"] - before[d2["address"]]["rewards"], 3 * share)

        self.log.info("State survives a restart and a crash")
        state = self.same_state()
        self.restart_node(0)
        assert_equal(self.nodes[0].getstakinginfo(), state)
        self.nodes[0].process.kill()
        self.nodes[0].process.wait()
        assert self.nodes[0].is_node_stopped(expected_ret_code=-9)
        self.start_node(0)
        self.connect_nodes(0, 1)
        assert_equal(self.same_state(), state)
        assert_equal(len(wallet.listlockunspent()), 2)

        self.log.info("A reorganization moves every reward back and forward exactly")
        history = [state]
        for _ in range(5):
            self.mine()
            history.append(self.same_state())
        tip = pool.getbestblockhash()
        fork = pool.getblockhash(state["height"] + 1)
        for n in self.nodes:
            n.invalidateblock(fork)
        assert_equal(self.same_state(), state)
        for n in self.nodes:
            n.reconsiderblock(fork)
        assert_equal(pool.getbestblockhash(), tip)
        assert_equal(self.same_state(), history[-1])

        self.log.info("A real fork between nodes ends with one agreed state")
        self.disconnect_nodes(0, 1)
        self.generatetoaddress(wallet, 2, wallet.getnewaddress(), sync_fun=self.no_op)
        self.generatetoaddress(pool, 4, self.pool_address, sync_fun=self.no_op)
        self.connect_nodes(0, 1)
        self.same_state()

        self.log.info("Stop a stake: no further rewards, still locked")
        assert_raises_rpc_error(-8, "Use stopstake first", wallet.withdrawstake, d["address"])
        wallet.stopstake(d["address"])
        self.sync_mempools()
        self.mine()
        stake, = pool.getstakinginfo(d["address"])["stakes"]
        assert_equal(stake["status"], "stopping")
        self.mine(5)
        assert_equal(pool.getstakinginfo(d["address"])["stakes"][0]["rewards"], stake["rewards"])
        assert_raises_rpc_error(-8, "can be withdrawn after block", wallet.withdrawstake, d["address"])
        self.mine(stake["withdraw_from"] - pool.getblockcount() - 2)
        assert_raises_rpc_error(-8, "can be withdrawn after block", wallet.withdrawstake, d["address"])
        self.mine()
        assert_equal(pool.getstakinginfo(d["address"])["stakes"][0]["status"], "withdrawable")

        self.log.info("Withdraw: nobody can claim more than was earned")
        balance = wallet.getbalance()
        w = wallet.withdrawstake(d["address"])
        assert_equal(w["rewards"], stake["rewards"])
        assert_equal(w["amount"], 1000 + w["rewards"] - w["fee"])
        assert_greater_than(Decimal("0.01"), w["fee"])
        self.sync_mempools()
        good = tx_from_hex(wallet.gettransaction(w["txid"])["hex"])
        for excess in (1, 32 * COIN):
            greedy = tx_from_hex(good.serialize().hex())
            greedy.vout[0].nValue += int(w["fee"] * COIN) + excess
            greedy.wit.vtxinwit = []
            greedy = tx_from_hex(wallet.signrawtransactionwithwallet(greedy.serialize().hex())["hex"])
            assert_equal(self.submit(txs=[greedy]), "bad-txns-in-belowout")

        self.log.info("A waiting withdrawal survives a reorganization without breaking mining")
        tip = pool.getbestblockhash()
        for n in self.nodes:
            n.invalidateblock(tip)
        pool.getblocktemplate({"rules": ["segwit"]})
        for n in self.nodes:
            n.reconsiderblock(tip)
        assert_equal(pool.getbestblockhash(), tip)
        if w["txid"] not in pool.getrawmempool():
            # Dropped while it was not yet allowed. The wallet must send it again.
            self.log.info("  it left the mempool and is sent again")
            pool.sendrawtransaction(good.serialize().hex())
        self.mine()
        assert w["txid"] in pool.getblock(pool.getbestblockhash())["tx"]
        # Explorers read blocks this way. Rewards make this payment larger than what it spends.
        paid = next(tx for tx in pool.getblock(pool.getbestblockhash(), 3)["tx"] if tx["txid"] == w["txid"])
        assert "fee" not in paid
        assert_equal(pool.getblockstats(pool.getbestblockhash())["txs"], 2)
        assert_equal(pool.getstakinginfo(d["address"])["stakes"], [])
        assert_equal(wallet.gettransaction(w["txid"])["confirmations"], 1)
        assert_greater_than(wallet.getbalance(), balance)
        assert_equal(wallet.gettxout(w["txid"], 0)["value"], w["amount"])
        assert_raises_rpc_error(-8, "No stake found", wallet.withdrawstake, d["address"])

        self.log.info("Undoing the withdrawal restores the stake and its rewards")
        final = self.same_state()
        tip = pool.getbestblockhash()
        for n in self.nodes:
            n.invalidateblock(tip)
        assert_equal(self.same_state()["stakers"], 2)
        for n in self.nodes:
            n.reconsiderblock(tip)
        assert_equal(self.same_state(), final)

        self.log.info("The chain keeps running, and a full recheck from disk agrees")
        for _ in range(5):
            assert_equal(self.submit(), None)
        final = self.same_state()
        assert pool.verifychain(4, 50)
        self.restart_node(1, extra_args=self.extra_args[1] + ["-reindex"])
        self.wait_until(lambda: pool.getblockcount() == final["height"])
        assert_equal(pool.getstakinginfo(), final)


if __name__ == '__main__':
    StakingTest().main()
