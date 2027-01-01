#ifndef BITCOIN_CHAINPARAMSSEEDS_H
#define BITCOIN_CHAINPARAMSSEEDS_H
/**
 * List of fixed seed nodes for the Cool Coin network
 * Maintained by hand. Do not regenerate from Bitcoin seed lists: those
 * nodes are on a different network and can never serve Cool Coin blocks.
 *
 * Each line contains a BIP155 serialized (networkID, addr, port) tuple.
 */
static const uint8_t chainparams_seed_main[] = {
    0x01,0x04,0x46,0xbb,0x79,0xf9,0x19,0x40, // 70.187.121.249:6464
};
#endif // BITCOIN_CHAINPARAMSSEEDS_H
