# Cool Coin Galactic Wallet (iOS)

A separate native iPhone wallet project for **COOL COIN only**. It is not the Android multi-coin CoolWallet.

## Design reference
The dashboard follows the Ubuntu Cool Coin desktop wallet's black background, bright green accents, Cool Coin branding, balance presentation, network/sync panels, and transaction history, adapted to a phone layout.

## Current state
- SwiftUI iPhone interface scaffold.
- Overview, Send, Receive, and Activity navigation.
- No fake balance, price, sync, or transaction data.
- Send/receive are intentionally non-operational until the Cool Coin mobile wallet protocol, local key management, and transaction signing are implemented and tested.

## Build
This project uses XcodeGen. On macOS, install XcodeGen, run xcodegen generate, then build with xcodebuild for iphonesimulator with CODE_SIGNING_ALLOWED=NO.

## Security requirements before real funds
- Generate and store keys on-device using a vetted implementation.
- Keep seed/private keys in iOS Keychain/Secure Enclave-backed protection where appropriate.
- Never expose node RPC credentials or wallet private keys to a public endpoint.
- Connect through a narrowly scoped authenticated TLS API or a validated light-client design.
- Verify COOL address encoding, transaction serialization, signing, fee calculation, and broadcast against Cool Coin test vectors before enabling sends.
