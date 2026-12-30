# iOS porting map — Cool Coin Galactic Wallet

This branch contains the native iOS project scaffold and its desktop-porting reference. The desktop implementation remains the source of truth; this branch does not modify desktop, Android, node, or mining code.

## Desktop reference

- Qt wallet UI: `CoolWallet-v2/src/mainwindow.cpp`, `mainwindow.h`, and `mainwindow.ui`.
- Desktop CLI bridge: `runCoolCoinCli()` in `mainwindow.cpp`, which invokes the local `bin/coolcoin-cli` with the desktop data directory/config and the `coolwallet` wallet.
- Existing mining launcher: `CoolWallet-v2/scripts/start-mining.sh`. Mining must remain an explicit user action on iOS; never start mining automatically or assume iPhone mining is viable.
- Existing daemon RPC reference: `doc/JSON-RPC-interface.md`.

## iOS parity targets

| Desktop capability | iPhone implementation target | Port status |
|---|---|---|
| Overview, COOL balance, pending/immature amounts | SwiftUI dashboard backed by authenticated Cool Coin data | Scaffold only |
| Send | Native address/amount/fee confirmation and locally signed COOL transaction | Not implemented |
| Receive | Generate/display COOL receive address and shareable QR | Not implemented |
| Scan | Camera-based QR scanner restricted to COOL address/request formats | Not implemented |
| Swap | Cool Coin swap workflow, only if the existing supported swap service/protocol is identified | Not implemented |
| Mine | Display mining/network information and expose only a safe, explicit supported action; no automatic mining | Not implemented |
| Transactions | Confirmed, pending, sent, received, and mined transaction history | Placeholder only |
| Wallet Security | iOS-protected key storage, wallet lock/unlock, recovery and backup flow | Not implemented |
| Network/sync | Blockchain height, peer count, sync state and connection health | Scaffold only |

## Required porting rules

1. Reuse Cool Coin's actual consensus parameters, address encoding, transaction formats, RPC semantics and test vectors. Do not substitute Bitcoin/Dogecoin defaults.
2. Never ship desktop RPC username/password, wallet files, private keys, seed phrases, or local config in the iOS app or GitHub.
3. Never expose node RPC directly to the public internet. Design a narrowly scoped authenticated TLS service or a validated client-side/light-client path.
4. Private keys must be generated and used on-device, protected with iOS Keychain/Secure Enclave capabilities where appropriate. Transaction signing must happen locally.
5. Verify address validation, fee calculation, serialization, signing, broadcast, recovery and chain/network identity against Cool Coin test vectors before any real-funds feature is enabled.
6. Preserve the desktop wallet and server as-is. This is a separate iOS application and separate branch.

## Next engineering sequence

1. Document the exact desktop RPC calls and data models used by each feature.
2. Define the safe iOS-to-node API boundary without exposing RPC credentials.
3. Port COOL address/key/transaction primitives and test vectors.
4. Implement secure wallet lifecycle, receive/QR, send/sign/broadcast, and transaction history.
5. Add swap, security UI and any supported mining visibility/actions after their existing desktop/server contracts are confirmed.
6. Build and test with Xcode on macOS/iOS Simulator, then test on a physical iPhone before handling real funds.
