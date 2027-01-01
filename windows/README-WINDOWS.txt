CoolWallet v27.3.4 — Windows x86-64 testing candidate

Extract the ZIP into a permanent, user-writable folder. Run START-COOLWALLET.bat.
STOP-COOLWALLET.bat stops the local node. Wallet data is in data/.

UPDATING: back up your wallet, run STOP-COOLWALLET.bat in the old folder and wait a
minute, then replace this folder's "data" folder with a copy of the old one. Keep the
old folder until you have checked your balance. Never run both versions at once.

IMPORTANT: staking is not active. Versions before 27.3.4 turn it on at block 50,000,
so every node, pool and miner must be updated before that block.

The official gold Cool Coin icon, native daemon, CLI, Qt GUI, and CPUminer are included.
Pool mining requires explicitly selecting a valid payout address. Local solo mining
requires a compatible external CKPool server on 127.0.0.1:3334; native CKPool
is not included in this Windows package.
No mining begins automatically. Independent audit and physical-machine runtime
and mining validation remain pending. Do not use with real funds.
