# Cool Coin Mobile API Contract (Draft v1)

This document defines the boundary between the Cool Coin-only iOS wallet and a separate mobile API service. It is a design contract, not evidence that the API is deployed or that any wallet feature is operational.

## Security boundary

- The iOS app communicates only with this narrowly scoped HTTPS API.
- The service reads public chain and mempool data from the local Cool Coin node and submits fully signed raw transactions.
- The service never accepts, stores, requests, or handles seed phrases, private keys, wallet passphrases, or unsigned transaction instructions.
- Node JSON-RPC remains bound to loopback and is never exposed to the public Internet. The service accesses it locally using server-side credentials held outside the repository.
- The service must not offer a generic RPC proxy, shell, wallet-unlock, wallet-sign, wallet-import, or arbitrary method execution endpoint.
- Every request uses TLS, authenticated device-scoped credentials, strict request-size/time limits, input validation, rate limiting, and audit logging that excludes secrets and sensitive payloads.
- API responses identify Cool Coin mainnet explicitly. The app rejects wrong-network responses.
- The iOS app derives and stores keys locally. Transaction construction and signing happen on the iPhone. Only the resulting signed raw transaction is sent to broadcast.

## Proposed endpoints

All paths are under /v1. All endpoints require an authenticated device session except the health check, which should be private to monitoring and must not disclose infrastructure details publicly.

### GET /v1/network/status

Returns a minimal public-chain snapshot:
- network: fixed identifier coolcoin-main
- chain: expected chain name
- height: best known active-chain height
- headers: best known header height
- best_block_hash
- initial_block_download
- peer_count
- observed_at: server timestamp

The app displays stale/unavailable status rather than inventing values. The API must not claim the node is synced unless the node reports it is not in initial block download and its chain tip is current under the project's validated sync policy.

### POST /v1/wallet/addresses/lookup

Accepts a bounded list of public Cool Coin addresses derived by the app. Returns confirmed, unconfirmed and immature balance components plus per-address scan height and freshness metadata. This endpoint validates every address against Cool Coin mainnet rules and does not accept private keys, seed phrases, descriptors containing private material, or arbitrary RPC parameters.

Address-based lookup can reveal wallet ownership and is sensitive. Minimize retention, do not log address lists, and document the privacy implications in the app before enabling it.

### GET /v1/wallet/transactions

Accepts validated pagination and a bounded list of public addresses registered for the current device session. Returns normalized transaction records with txid, signed amount in integer base units, timestamp, confirmations, category, and status. The service must not return fabricated or incomplete history as complete; include scan coverage and freshness metadata.

### GET /v1/fees

Returns fee estimates in integer base units per kilobyte (or another unit only after it is confirmed against Cool Coin RPC semantics), with target confirmation estimates, source and timestamp. If fee estimation is unavailable or stale, report that explicitly; do not silently substitute an unverified fee.

### POST /v1/transactions/broadcast

Accepts only a size-limited, hex-encoded, fully signed raw Cool Coin transaction. The service validates hex and transaction size, checks expected mainnet identity, submits it through the local node's broadcast method, and returns the resulting txid or a structured rejection. It does not sign, modify, or construct transactions.

## Required response and error behavior

- Use JSON with stable, versioned field names.
- Amounts are integer base units, never floating-point coin values. The app formats COOL using verified network precision.
- Include request_id, observed_at, and a structured error code where appropriate.
- Distinguish invalid address, wrong network, stale data, unavailable node, insufficient fee, rejected transaction, rate limit, and expired/invalid device credential.
- Never echo credentials, raw authorization headers, passphrases, seeds, private keys, or sensitive request bodies in errors or logs.
- The client fails closed on TLS errors, unexpected network identifiers, malformed responses, and unsupported API versions.

## Device authentication and deployment prerequisites

Before public deployment, choose and implement a reviewed device-enrollment and token-rotation design. Tokens must be revocable, scoped to this app, stored in iOS Keychain, and never embedded as shared constants in the app binary or repository. Add abuse controls and monitoring.

The mobile API needs a dedicated DNS name and valid TLS certificate. The existing Cool Coin RPC port must remain loopback-only. No firewall, node, mining, pool, or existing website changes are authorized by this contract.

## Mainnet protocol facts to enforce

The iOS client must use Cool Coin's own parameters, not Bitcoin or Dogecoin defaults:
- P2PKH prefix: 28
- P2SH prefix: 50
- WIF prefix: 156
- Bech32 HRP: cc
- Mainnet SegWit: disabled

These values alone are not sufficient to enable spending. Address validation, key derivation, transaction format, script support, fee policy, signing, recovery and broadcast must all be verified against actual Cool Coin source and test vectors.

## Release gates

Do not enable real-fund sends or publish an iPhone download until:
1. The API implementation and deployment have passed security and integration tests.
2. Cool Coin key derivation, address encoding, transaction building, signing and recovery pass deterministic test vectors.
3. Balance, UTXO/coin selection, fee and history semantics are validated against the node.
4. Signed transaction broadcast and rejection cases are tested on the correct network.
5. Key backup/restore and wallet lock/unlock have been tested on a physical iPhone.
6. The release build is installable by the intended testers and its signing/distribution method is verified.
