# Staking: test chain and phone wallet API

Staking is off on the live chain (`nHybridActivationHeight = -1`). On regtest it starts at block 150.

## Node

    test/functional/feature_staking.py --descriptors

## Phone wallets against a private chain

    test/functional/phone_api.py --descriptors        # waits on http://127.0.0.1:8899/
    COOL_TEST_CHAIN=http://127.0.0.1:8899/ swift test                         # CoolWallet-iOS
    COOL_TEST_CHAIN=http://127.0.0.1:8899/ ./gradlew testDebugUnitTest        # CoolWallet-Android

Stop it with `curl -X POST http://127.0.0.1:8899/test/stop`.

## What the live wallet API must add

`GET /api/staking/{address}` returns the node's `getstakinginfo "address"` result unchanged, as JSON.
Until it exists, or while `active` is false, the wallets say "Staking isn't on yet".
