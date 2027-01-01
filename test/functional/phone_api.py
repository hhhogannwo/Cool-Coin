#!/usr/bin/env python3
# Copyright (c) 2026 The CoolCoin developers
# Distributed under the MIT software license, see the accompanying
# file COPYING or http://www.opensource.org/licenses/mit-license.php.
"""Serve the phone wallets' API from a private regtest chain.

Not part of the automatic test suite. Run it, then point a phone wallet's
staking test at the printed address. Two extra calls drive the chain:
  POST /test/mine/{count}            mine blocks the way a pool does
  POST /test/fund/{address}/{coins}  pay `coins` separate 40 COOL coins
  POST /test/stop                    shut down
"""

from decimal import Decimal
from http.server import BaseHTTPRequestHandler, HTTPServer
import json

from test_framework.authproxy import JSONRPCException
from test_framework.segwit_addr import decode_segwit_address, encode_segwit_address
from test_framework.test_framework import BitcoinTestFramework


class PhoneApi(BitcoinTestFramework):
    def add_options(self, parser):
        self.add_wallet_options(parser, legacy=False)
        parser.add_argument("--api-port", type=int, default=8899)

    def set_test_params(self):
        self.num_nodes = 1
        self.setup_clean_chain = True
        self.extra_args = [["-fallbackfee=0.0001"]]

    def skip_test_if_missing_module(self):
        self.skip_if_no_wallet()

    def local(self, address):
        """Phones use live-chain addresses; the same key has another prefix here."""
        version, program = decode_segwit_address("cc", address)
        if version is None:
            raise ValueError("bad address")
        return encode_segwit_address(self.prefix, version, program)

    def handle(self, method, path, body):
        node = self.nodes[0]
        p = path.split("?")[0].strip("/").split("/")
        if p[:2] == ["api", "status"]:
            return {"online": True, "chain": "main", "blockHeight": node.getblockcount()}
        if p[:2] == ["api", "staking"]:
            return node.getstakinginfo(self.local(p[2]))
        if p[:2] == ["api", "address"] and p[3] == "utxos":
            scan = node.scantxoutset("start", [f"addr({self.local(p[2])})"])
            return {
                "success": True, "address": p[2], "totalAmount": scan["total_amount"],
                "height": scan["height"], "bestBlock": scan["bestblock"],
                "utxos": [{
                    "txid": u["txid"], "vout": u["vout"], "scriptPubKey": u["scriptPubKey"], "amount": u["amount"],
                    "height": u["height"], "blockHash": node.getblockhash(u["height"]), "confirmations": scan["height"] - u["height"] + 1,
                } for u in scan["unspents"]],
            }
        if p == ["api", "transaction", "test"]:
            r = node.testmempoolaccept([body["rawTransaction"]])[0]
            return {"txid": r["txid"], "allowed": r["allowed"], "rejectReason": r.get("reject-reason")}
        if p == ["api", "transaction", "broadcast"]:
            return {"success": True, "txid": node.sendrawtransaction(body["rawTransaction"])}
        if p[:2] == ["test", "mine"]:
            self.generatetoaddress(node, int(p[2]), self.miner)
            return {"height": node.getblockcount(), "waiting": len(node.getrawmempool())}
        if p[:2] == ["test", "fund"]:
            outputs = [{self.local(p[2]): 40} for _ in range(int(p[3]))]
            for output in outputs:
                node.sendtoaddress(*list(output.items())[0])
            self.generatetoaddress(node, 1, self.miner)
            return {}
        if p == ["test", "stop"]:
            self.done = True
            return {}
        return None

    def run_test(self):
        node = self.nodes[0]
        self.miner = node.getnewaddress()
        self.prefix = self.miner.split("1")[0]
        self.generatetoaddress(node, 260, self.miner)
        test = self

        class Handler(BaseHTTPRequestHandler):
            def reply(self, method):
                body = self.rfile.read(int(self.headers.get("Content-Length") or 0))
                try:
                    result, code = test.handle(method, self.path, json.loads(body) if body else {}), 200
                    if result is None:
                        result, code = {"detail": "Not Found"}, 404
                except JSONRPCException as e:
                    result, code = {"detail": e.error["message"]}, 400
                data = json.dumps(result, default=lambda d: float(d) if isinstance(d, Decimal) else str(d)).encode()
                self.send_response(code)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)

            def do_GET(self):
                self.reply("GET")

            def do_POST(self):
                self.reply("POST")

            def log_message(self, *args):
                pass

        self.done = False
        server = HTTPServer(("127.0.0.1", self.options.api_port), Handler)
        self.log.info(f"READY http://127.0.0.1:{self.options.api_port}/")
        while not self.done:
            server.handle_request()
        server.server_close()


if __name__ == "__main__":
    PhoneApi().main()
