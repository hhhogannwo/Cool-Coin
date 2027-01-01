CoolWallet v27.3.4 - Linux x86-64 testing release

Works on desktop Linux with glibc 2.35 or newer (Ubuntu 22.04, Debian 12 or later).
The Qt, SQLite and jq files it needs are included.

START
  Extract to a permanent folder and run ./START-COOLWALLET.sh
  For a desktop icon run ./INSTALL-DESKTOP-SHORTCUT.sh
  Stop the node with ./STOP-COOLWALLET.sh

UPDATING FROM AN OLDER VERSION
  1. Back up your wallet.
  2. Close the old wallet and stop its node.
  3. Copy the old "data" folder into this folder, then start this version.
  Keep the old folder until you have checked your balance. Never run both at once.

IMPORTANT
  Staking is not active. Versions before 27.3.4 turn it on at block 50,000,
  so every node, pool and miner must be updated before that block.
  Mining starts only when you ask for it.

An independent security audit is still pending.
