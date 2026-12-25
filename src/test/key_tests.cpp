#include <policy/feerate.h>
#include <policy/policy.h>
#include <consensus/hybrid_chainstate_commit.h>
#include <consensus/hybrid_block_db_transition.h>
#include <consensus/hybrid_block_auth.h>
#include <consensus/hybrid_authenticated_transition.h>
#include <consensus/hybrid_recovery_content.h>
#include <consensus/hybrid_recovery_history.h>
#include <consensus/hybrid_utxo_journal.h>
#include <consensus/hybrid_db_journal.h>
#include <consensus/hybrid_db_transition.h>
#include <txdb.h>
#include <consensus/hybrid_chainstate_storage.h>
#include <consensus/hybrid_db_recovery.h>
#include <consensus/hybrid_db_consistency.h>
#include <consensus/hybrid_activation_transition.h>
#include <consensus/params.h>

#ifndef WIN32
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <consensus/hybrid_stake_db.h>
// Copyright (c) 2012-2022 The CoolCoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <key.h>
#include <consensus/hybrid_auth.h>
#include <consensus/hybrid_admission.h>
#include <consensus/hybrid_utxo.h>
#include <consensus/hybrid_spend_guard.h>
#include <consensus/hybrid_lifecycle.h>
#include <consensus/hybrid_owner_proof.h>
#include <consensus/hybrid_state_undo.h>
#include <consensus/hybrid_replay.h>
#include <consensus/hybrid_state_commitment.h>
#include <consensus/hybrid_height_ledger.h>
#include <consensus/hybrid_height_replay.h>
#include <consensus/hybrid_event_envelope.h>
#include <consensus/hybrid_tx_intent.h>
#include <consensus/hybrid_bond_auth.h>
#include <consensus/hybrid_exit_auth.h>
#include <consensus/hybrid_bond_preflight.h>
#include <consensus/hybrid_tx_auth.h>
#include <consensus/hybrid_withdraw_preflight.h>
#include <consensus/hybrid_subsidy_schedule.h>
#include <consensus/hybrid_reward_math.h>
#include <consensus/hybrid_ledger_rewards.h>
#include <consensus/hybrid_reward_payments.h>
#include <consensus/hybrid_validator_payout.h>
#include <consensus/hybrid_coinbase_payouts.h>

#include <common/system.h>
#include <key_io.h>
#include <streams.h>
#include <test/util/random.h>
#include <test/util/setup_common.h>
#include <uint256.h>
#include <util/strencodings.h>
#include <util/string.h>

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

static const std::string strSecret1 = "6EPMsREoTcUAKX6BS7gje5TWnvUFviiyKZsmPvYPW7SaLFJfWe1";
static const std::string strSecret2 = "6FcubER7bpwQoDYgmGW5CBoPfZniH3MBUFxvqyY4qqT5mgQVVzD";
static const std::string strSecret1C = "Q65h7Xyv4TYt8jos3rWPCeg2Vh1Jt7AFax74xBKYKVRt7kD6wDWa";
static const std::string strSecret2C = "QBXV86DS8ibA2zNrWPRKWNfm3DimBoN5DK3rfAY7xYr83oUS4kan";
static const std::string addr1 = "CfijQPpGx8Y1wXCezKDVtiVSPrYs1TqKcS";
static const std::string addr2 = "CWYreGRKEf45tmDJru2G9zG5fPSN7JN6T1";
static const std::string addr1C = "CeGCRrDwqS9rZLCKzGmys6FLUede24ZV4o";
static const std::string addr2C = "CTtcbLKQtFW3tR4x2ADdqrbiJVfZQD9cFm";

static const std::string strAddressBad = "1HV9Lc3sNHZxwj4Zk6fB38tEmBryq2cBiF";


BOOST_FIXTURE_TEST_SUITE(key_tests, BasicTestingSetup)

BOOST_AUTO_TEST_CASE(key_test1)
{
    CKey key1  = DecodeSecret(strSecret1);
    BOOST_REQUIRE(key1.IsValid() && !key1.IsCompressed());
    CKey key2  = DecodeSecret(strSecret2);
    BOOST_REQUIRE(key2.IsValid() && !key2.IsCompressed());
    CKey key1C = DecodeSecret(strSecret1C);
    BOOST_REQUIRE(key1C.IsValid() && key1C.IsCompressed());
    CKey key2C = DecodeSecret(strSecret2C);
    BOOST_REQUIRE(key2C.IsValid() && key2C.IsCompressed());
    CKey bad_key = DecodeSecret(strAddressBad);
    BOOST_CHECK(!bad_key.IsValid());

    CPubKey pubkey1  = key1. GetPubKey();
    CPubKey pubkey2  = key2. GetPubKey();
    CPubKey pubkey1C = key1C.GetPubKey();
    CPubKey pubkey2C = key2C.GetPubKey();

    BOOST_CHECK(key1.VerifyPubKey(pubkey1));
    BOOST_CHECK(!key1.VerifyPubKey(pubkey1C));
    BOOST_CHECK(!key1.VerifyPubKey(pubkey2));
    BOOST_CHECK(!key1.VerifyPubKey(pubkey2C));

    BOOST_CHECK(!key1C.VerifyPubKey(pubkey1));
    BOOST_CHECK(key1C.VerifyPubKey(pubkey1C));
    BOOST_CHECK(!key1C.VerifyPubKey(pubkey2));
    BOOST_CHECK(!key1C.VerifyPubKey(pubkey2C));

    BOOST_CHECK(!key2.VerifyPubKey(pubkey1));
    BOOST_CHECK(!key2.VerifyPubKey(pubkey1C));
    BOOST_CHECK(key2.VerifyPubKey(pubkey2));
    BOOST_CHECK(!key2.VerifyPubKey(pubkey2C));

    BOOST_CHECK(!key2C.VerifyPubKey(pubkey1));
    BOOST_CHECK(!key2C.VerifyPubKey(pubkey1C));
    BOOST_CHECK(!key2C.VerifyPubKey(pubkey2));
    BOOST_CHECK(key2C.VerifyPubKey(pubkey2C));

    BOOST_CHECK(DecodeDestination(addr1)  == CTxDestination(PKHash(pubkey1)));
    BOOST_CHECK(DecodeDestination(addr2)  == CTxDestination(PKHash(pubkey2)));
    BOOST_CHECK(DecodeDestination(addr1C) == CTxDestination(PKHash(pubkey1C)));
    BOOST_CHECK(DecodeDestination(addr2C) == CTxDestination(PKHash(pubkey2C)));

    for (int n=0; n<16; n++)
    {
        std::string strMsg = strprintf("Very secret message %i: 11", n);
        uint256 hashMsg = Hash(strMsg);

        // normal signatures

        std::vector<unsigned char> sign1, sign2, sign1C, sign2C;

        BOOST_CHECK(key1.Sign (hashMsg, sign1));
        BOOST_CHECK(key2.Sign (hashMsg, sign2));
        BOOST_CHECK(key1C.Sign(hashMsg, sign1C));
        BOOST_CHECK(key2C.Sign(hashMsg, sign2C));

        BOOST_CHECK( pubkey1.Verify(hashMsg, sign1));
        BOOST_CHECK(!pubkey1.Verify(hashMsg, sign2));
        BOOST_CHECK( pubkey1.Verify(hashMsg, sign1C));
        BOOST_CHECK(!pubkey1.Verify(hashMsg, sign2C));

        BOOST_CHECK(!pubkey2.Verify(hashMsg, sign1));
        BOOST_CHECK( pubkey2.Verify(hashMsg, sign2));
        BOOST_CHECK(!pubkey2.Verify(hashMsg, sign1C));
        BOOST_CHECK( pubkey2.Verify(hashMsg, sign2C));

        BOOST_CHECK( pubkey1C.Verify(hashMsg, sign1));
        BOOST_CHECK(!pubkey1C.Verify(hashMsg, sign2));
        BOOST_CHECK( pubkey1C.Verify(hashMsg, sign1C));
        BOOST_CHECK(!pubkey1C.Verify(hashMsg, sign2C));

        BOOST_CHECK(!pubkey2C.Verify(hashMsg, sign1));
        BOOST_CHECK( pubkey2C.Verify(hashMsg, sign2));
        BOOST_CHECK(!pubkey2C.Verify(hashMsg, sign1C));
        BOOST_CHECK( pubkey2C.Verify(hashMsg, sign2C));

        // compact signatures (with key recovery)

        std::vector<unsigned char> csign1, csign2, csign1C, csign2C;

        BOOST_CHECK(key1.SignCompact (hashMsg, csign1));
        BOOST_CHECK(key2.SignCompact (hashMsg, csign2));
        BOOST_CHECK(key1C.SignCompact(hashMsg, csign1C));
        BOOST_CHECK(key2C.SignCompact(hashMsg, csign2C));

        CPubKey rkey1, rkey2, rkey1C, rkey2C;

        BOOST_CHECK(rkey1.RecoverCompact (hashMsg, csign1));
        BOOST_CHECK(rkey2.RecoverCompact (hashMsg, csign2));
        BOOST_CHECK(rkey1C.RecoverCompact(hashMsg, csign1C));
        BOOST_CHECK(rkey2C.RecoverCompact(hashMsg, csign2C));

        BOOST_CHECK(rkey1  == pubkey1);
        BOOST_CHECK(rkey2  == pubkey2);
        BOOST_CHECK(rkey1C == pubkey1C);
        BOOST_CHECK(rkey2C == pubkey2C);
    }

    // test deterministic signing

    std::vector<unsigned char> detsig, detsigc;
    std::string strMsg = "Very deterministic message";
    uint256 hashMsg = Hash(strMsg);
    BOOST_CHECK(key1.Sign(hashMsg, detsig));
    BOOST_CHECK(key1C.Sign(hashMsg, detsigc));
    BOOST_CHECK(detsig == detsigc);
    BOOST_CHECK(detsig == ParseHex("304402205dbbddda71772d95ce91cd2d14b592cfbc1dd0aabd6a394b6c2d377bbe59d31d022014ddda21494a4e221f0824f0b8b924c43fa43c0ad57dccdaa11f81a6bd4582f6"));
    BOOST_CHECK(key2.Sign(hashMsg, detsig));
    BOOST_CHECK(key2C.Sign(hashMsg, detsigc));
    BOOST_CHECK(detsig == detsigc);
    BOOST_CHECK(detsig == ParseHex("3044022052d8a32079c11e79db95af63bb9600c5b04f21a9ca33dc129c2bfa8ac9dc1cd5022061d8ae5e0f6c1a16bde3719c64c2fd70e404b6428ab9a69566962e8771b5944d"));
    BOOST_CHECK(key1.SignCompact(hashMsg, detsig));
    BOOST_CHECK(key1C.SignCompact(hashMsg, detsigc));
    BOOST_CHECK(detsig == ParseHex("1c5dbbddda71772d95ce91cd2d14b592cfbc1dd0aabd6a394b6c2d377bbe59d31d14ddda21494a4e221f0824f0b8b924c43fa43c0ad57dccdaa11f81a6bd4582f6"));
    BOOST_CHECK(detsigc == ParseHex("205dbbddda71772d95ce91cd2d14b592cfbc1dd0aabd6a394b6c2d377bbe59d31d14ddda21494a4e221f0824f0b8b924c43fa43c0ad57dccdaa11f81a6bd4582f6"));
    BOOST_CHECK(key2.SignCompact(hashMsg, detsig));
    BOOST_CHECK(key2C.SignCompact(hashMsg, detsigc));
    BOOST_CHECK(detsig == ParseHex("1c52d8a32079c11e79db95af63bb9600c5b04f21a9ca33dc129c2bfa8ac9dc1cd561d8ae5e0f6c1a16bde3719c64c2fd70e404b6428ab9a69566962e8771b5944d"));
    BOOST_CHECK(detsigc == ParseHex("2052d8a32079c11e79db95af63bb9600c5b04f21a9ca33dc129c2bfa8ac9dc1cd561d8ae5e0f6c1a16bde3719c64c2fd70e404b6428ab9a69566962e8771b5944d"));
}

BOOST_AUTO_TEST_CASE(key_signature_tests)
{
    // When entropy is specified, we should see at least one high R signature within 20 signatures
    CKey key = DecodeSecret(strSecret1);
    std::string msg = "A message to be signed";
    uint256 msg_hash = Hash(msg);
    std::vector<unsigned char> sig;
    bool found = false;

    for (int i = 1; i <=20; ++i) {
        sig.clear();
        BOOST_CHECK(key.Sign(msg_hash, sig, false, i));
        found = sig[3] == 0x21 && sig[4] == 0x00;
        if (found) {
            break;
        }
    }
    BOOST_CHECK(found);

    // When entropy is not specified, we should always see low R signatures that are less than or equal to 70 bytes in 256 tries
    // The low R signatures should always have the value of their "length of R" byte less than or equal to 32
    // We should see at least one signature that is less than 70 bytes.
    bool found_small = false;
    bool found_big = false;
    bool bad_sign = false;
    for (int i = 0; i < 256; ++i) {
        sig.clear();
        std::string msg = "A message to be signed" + ToString(i);
        msg_hash = Hash(msg);
        if (!key.Sign(msg_hash, sig)) {
            bad_sign = true;
            break;
        }
        // sig.size() > 70 implies sig[3] > 32, because S is always low.
        // But check both conditions anyway, just in case this implication is broken for some reason
        if (sig[3] > 32 || sig.size() > 70) {
            found_big = true;
            break;
        }
        found_small |= sig.size() < 70;
    }
    BOOST_CHECK(!bad_sign);
    BOOST_CHECK(!found_big);
    BOOST_CHECK(found_small);
}

BOOST_AUTO_TEST_CASE(key_key_negation)
{
    // create a dummy hash for signature comparison
    unsigned char rnd[8];
    std::string str = "CoolCoin key verification\n";
    GetRandBytes(rnd);
    uint256 hash{Hash(str, rnd)};

    // import the static test key
    CKey key = DecodeSecret(strSecret1C);

    // create a signature
    std::vector<unsigned char> vch_sig;
    std::vector<unsigned char> vch_sig_cmp;
    key.Sign(hash, vch_sig);

    // negate the key twice
    BOOST_CHECK(key.GetPubKey().data()[0] == 0x03);
    key.Negate();
    // after the first negation, the signature must be different
    key.Sign(hash, vch_sig_cmp);
    BOOST_CHECK(vch_sig_cmp != vch_sig);
    BOOST_CHECK(key.GetPubKey().data()[0] == 0x02);
    key.Negate();
    // after the second negation, we should have the original key and thus the
    // same signature
    key.Sign(hash, vch_sig_cmp);
    BOOST_CHECK(vch_sig_cmp == vch_sig);
    BOOST_CHECK(key.GetPubKey().data()[0] == 0x03);
}

static CPubKey UnserializePubkey(const std::vector<uint8_t>& data)
{
    DataStream stream{};
    stream << data;
    CPubKey pubkey;
    stream >> pubkey;
    return pubkey;
}

static unsigned int GetLen(unsigned char chHeader)
{
    if (chHeader == 2 || chHeader == 3)
        return CPubKey::COMPRESSED_SIZE;
    if (chHeader == 4 || chHeader == 6 || chHeader == 7)
        return CPubKey::SIZE;
    return 0;
}

static void CmpSerializationPubkey(const CPubKey& pubkey)
{
    DataStream stream{};
    stream << pubkey;
    CPubKey pubkey2;
    stream >> pubkey2;
    BOOST_CHECK(pubkey == pubkey2);
}

BOOST_AUTO_TEST_CASE(pubkey_unserialize)
{
    for (uint8_t i = 2; i <= 7; ++i) {
        CPubKey key = UnserializePubkey({0x02});
        BOOST_CHECK(!key.IsValid());
        CmpSerializationPubkey(key);
        key = UnserializePubkey(std::vector<uint8_t>(GetLen(i), i));
        CmpSerializationPubkey(key);
        if (i == 5) {
            BOOST_CHECK(!key.IsValid());
        } else {
            BOOST_CHECK(key.IsValid());
        }
    }
}

BOOST_AUTO_TEST_CASE(bip340_test_vectors)
{
    static const std::vector<std::pair<std::array<std::string, 3>, bool>> VECTORS = {
        {{"F9308A019258C31049344F85F89D5229B531C845836F99B08601F113BCE036F9", "0000000000000000000000000000000000000000000000000000000000000000", "E907831F80848D1069A5371B402410364BDF1C5F8307B0084C55F1CE2DCA821525F66A4A85EA8B71E482A74F382D2CE5EBEEE8FDB2172F477DF4900D310536C0"}, true},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "6896BD60EEAE296DB48A229FF71DFE071BDE413E6D43F917DC8DCF8C78DE33418906D11AC976ABCCB20B091292BFF4EA897EFCB639EA871CFA95F6DE339E4B0A"}, true},
        {{"DD308AFEC5777E13121FA72B9CC1B7CC0139715309B086C960E18FD969774EB8", "7E2D58D8B3BCDF1ABADEC7829054F90DDA9805AAB56C77333024B9D0A508B75C", "5831AAEED7B44BB74E5EAB94BA9D4294C49BCF2A60728D8B4C200F50DD313C1BAB745879A5AD954A72C45A91C3A51D3C7ADEA98D82F8481E0E1E03674A6F3FB7"}, true},
        {{"25D1DFF95105F5253C4022F628A996AD3A0D95FBF21D468A1B33F8C160D8F517", "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF", "7EB0509757E246F19449885651611CB965ECC1A187DD51B64FDA1EDC9637D5EC97582B9CB13DB3933705B32BA982AF5AF25FD78881EBB32771FC5922EFC66EA3"}, true},
        {{"D69C3509BB99E412E68B0FE8544E72837DFA30746D8BE2AA65975F29D22DC7B9", "4DF3C3F68FCC83B27E9D42C90431A72499F17875C81A599B566C9889B9696703", "00000000000000000000003B78CE563F89A0ED9414F5AA28AD0D96D6795F9C6376AFB1548AF603B3EB45C9F8207DEE1060CB71C04E80F593060B07D28308D7F4"}, true},
        {{"EEFDEA4CDB677750A420FEE807EACF21EB9898AE79B9768766E4FAA04A2D4A34", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "6CFF5C3BA86C69EA4B7376F31A9BCB4F74C1976089B2D9963DA2E5543E17776969E89B4C5564D00349106B8497785DD7D1D713A8AE82B32FA79D5F7FC407D39B"}, false},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "FFF97BD5755EEEA420453A14355235D382F6472F8568A18B2F057A14602975563CC27944640AC607CD107AE10923D9EF7A73C643E166BE5EBEAFA34B1AC553E2"}, false},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "1FA62E331EDBC21C394792D2AB1100A7B432B013DF3F6FF4F99FCB33E0E1515F28890B3EDB6E7189B630448B515CE4F8622A954CFE545735AAEA5134FCCDB2BD"}, false},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "6CFF5C3BA86C69EA4B7376F31A9BCB4F74C1976089B2D9963DA2E5543E177769961764B3AA9B2FFCB6EF947B6887A226E8D7C93E00C5ED0C1834FF0D0C2E6DA6"}, false},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "0000000000000000000000000000000000000000000000000000000000000000123DDA8328AF9C23A94C1FEECFD123BA4FB73476F0D594DCB65C6425BD186051"}, false},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "00000000000000000000000000000000000000000000000000000000000000017615FBAF5AE28864013C099742DEADB4DBA87F11AC6754F93780D5A1837CF197"}, false},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "4A298DACAE57395A15D0795DDBFD1DCB564DA82B0F269BC70A74F8220429BA1D69E89B4C5564D00349106B8497785DD7D1D713A8AE82B32FA79D5F7FC407D39B"}, false},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFC2F69E89B4C5564D00349106B8497785DD7D1D713A8AE82B32FA79D5F7FC407D39B"}, false},
        {{"DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "6CFF5C3BA86C69EA4B7376F31A9BCB4F74C1976089B2D9963DA2E5543E177769FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEBAAEDCE6AF48A03BBFD25E8CD0364141"}, false},
        {{"FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFEFFFFFC30", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "6CFF5C3BA86C69EA4B7376F31A9BCB4F74C1976089B2D9963DA2E5543E17776969E89B4C5564D00349106B8497785DD7D1D713A8AE82B32FA79D5F7FC407D39B"}, false}
    };

    for (const auto& test : VECTORS) {
        auto pubkey = ParseHex(test.first[0]);
        auto msg = ParseHex(test.first[1]);
        auto sig = ParseHex(test.first[2]);
        BOOST_CHECK_EQUAL(XOnlyPubKey(pubkey).VerifySchnorr(uint256(msg), sig), test.second);
    }

    static const std::vector<std::array<std::string, 5>> SIGN_VECTORS = {
        {{"0000000000000000000000000000000000000000000000000000000000000003", "F9308A019258C31049344F85F89D5229B531C845836F99B08601F113BCE036F9", "0000000000000000000000000000000000000000000000000000000000000000", "0000000000000000000000000000000000000000000000000000000000000000", "E907831F80848D1069A5371B402410364BDF1C5F8307B0084C55F1CE2DCA821525F66A4A85EA8B71E482A74F382D2CE5EBEEE8FDB2172F477DF4900D310536C0"}},
        {{"B7E151628AED2A6ABF7158809CF4F3C762E7160F38B4DA56A784D9045190CFEF", "DFF1D77F2A671C5F36183726DB2341BE58FEAE1DA2DECED843240F7B502BA659", "0000000000000000000000000000000000000000000000000000000000000001", "243F6A8885A308D313198A2E03707344A4093822299F31D0082EFA98EC4E6C89", "6896BD60EEAE296DB48A229FF71DFE071BDE413E6D43F917DC8DCF8C78DE33418906D11AC976ABCCB20B091292BFF4EA897EFCB639EA871CFA95F6DE339E4B0A"}},
        {{"C90FDAA22168C234C4C6628B80DC1CD129024E088A67CC74020BBEA63B14E5C9", "DD308AFEC5777E13121FA72B9CC1B7CC0139715309B086C960E18FD969774EB8", "C87AA53824B4D7AE2EB035A2B5BBBCCC080E76CDC6D1692C4B0B62D798E6D906", "7E2D58D8B3BCDF1ABADEC7829054F90DDA9805AAB56C77333024B9D0A508B75C", "5831AAEED7B44BB74E5EAB94BA9D4294C49BCF2A60728D8B4C200F50DD313C1BAB745879A5AD954A72C45A91C3A51D3C7ADEA98D82F8481E0E1E03674A6F3FB7"}},
        {{"0B432B2677937381AEF05BB02A66ECD012773062CF3FA2549E44F58ED2401710", "25D1DFF95105F5253C4022F628A996AD3A0D95FBF21D468A1B33F8C160D8F517", "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF", "FFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFFF", "7EB0509757E246F19449885651611CB965ECC1A187DD51B64FDA1EDC9637D5EC97582B9CB13DB3933705B32BA982AF5AF25FD78881EBB32771FC5922EFC66EA3"}},
    };

    for (const auto& [sec_hex, pub_hex, aux_hex, msg_hex, sig_hex] : SIGN_VECTORS) {
        auto sec = ParseHex(sec_hex);
        auto pub = ParseHex(pub_hex);
        uint256 aux256(ParseHex(aux_hex));
        uint256 msg256(ParseHex(msg_hex));
        auto sig = ParseHex(sig_hex);
        unsigned char sig64[64];

        // Run the untweaked test vectors above, comparing with exact expected signature.
        CKey key;
        key.Set(sec.begin(), sec.end(), true);
        XOnlyPubKey pubkey(key.GetPubKey());
        BOOST_CHECK(std::equal(pubkey.begin(), pubkey.end(), pub.begin(), pub.end()));
        bool ok = key.SignSchnorr(msg256, sig64, nullptr, aux256);
        BOOST_CHECK(ok);
        BOOST_CHECK(std::vector<unsigned char>(sig64, sig64 + 64) == sig);
        // Verify those signatures for good measure.
        BOOST_CHECK(pubkey.VerifySchnorr(msg256, sig64));

        // Do 10 iterations where we sign with a random Merkle root to tweak,
        // and compare against the resulting tweaked keys, with random aux.
        // In iteration i=0 we tweak with empty Merkle tree.
        for (int i = 0; i < 10; ++i) {
            uint256 merkle_root;
            if (i) merkle_root = InsecureRand256();
            auto tweaked = pubkey.CreateTapTweak(i ? &merkle_root : nullptr);
            BOOST_CHECK(tweaked);
            XOnlyPubKey tweaked_key = tweaked->first;
            aux256 = InsecureRand256();
            bool ok = key.SignSchnorr(msg256, sig64, &merkle_root, aux256);
            BOOST_CHECK(ok);
            BOOST_CHECK(tweaked_key.VerifySchnorr(msg256, sig64));
        }
    }
}

BOOST_AUTO_TEST_CASE(key_ellswift)
{
    for (const auto& secret : {strSecret1, strSecret2, strSecret1C, strSecret2C}) {
        CKey key = DecodeSecret(secret);
        BOOST_CHECK(key.IsValid());

        uint256 ent32 = InsecureRand256();
        auto ellswift = key.EllSwiftCreate(AsBytes(Span{ent32}));

        CPubKey decoded_pubkey = ellswift.Decode();
        if (!key.IsCompressed()) {
            // The decoding constructor returns a compressed pubkey. If the
            // original was uncompressed, we must decompress the decoded one
            // to compare.
            decoded_pubkey.Decompress();
        }
        BOOST_CHECK(key.GetPubKey() == decoded_pubkey);
    }
}


// Development-only hybrid PoS authentication checks. Uses ephemeral keys,
// not the legacy Bitcoin-format WIF fixtures or any wallet secrets.
BOOST_AUTO_TEST_CASE(hybrid_validator_authentication)
{
    CKey signer;
    signer.MakeNewKey(true);
    CKey impostor;
    impostor.MakeNewKey(true);
    const CPubKey validator_key = signer.GetPubKey();
    const CPubKey wrong_key = impostor.GetPubKey();

    uint256 genesis;
    genesis.begin()[0] = 0x42;
    uint256 stake_txid;
    stake_txid.begin()[0] = 0x24;
    uint256 nonce;
    nonce.begin()[0] = 0x11;

    const CAmount amount = 1000 * COIN;
    const uint256 digest = Consensus::Hybrid::RegistrationDigest(
        genesis, validator_key, stake_txid, 0, amount, 50000, nonce);

    std::vector<unsigned char> signature;
    BOOST_REQUIRE(signer.Sign(digest, signature));
    BOOST_REQUIRE(!signature.empty());
    BOOST_CHECK(Consensus::Hybrid::VerifyRegistrationKeyProof(validator_key, digest, signature));
    BOOST_CHECK(!Consensus::Hybrid::VerifyRegistrationKeyProof(wrong_key, digest, signature));

    // Each changed field must alter the signed digest, invalidating the proof.
    const auto altered_amount = Consensus::Hybrid::RegistrationDigest(
        genesis, validator_key, stake_txid, 0, amount + COIN, 50000, nonce);
    BOOST_CHECK(!Consensus::Hybrid::VerifyRegistrationKeyProof(validator_key, altered_amount, signature));
    const auto altered_vout = Consensus::Hybrid::RegistrationDigest(
        genesis, validator_key, stake_txid, 1, amount, 50000, nonce);
    BOOST_CHECK(!Consensus::Hybrid::VerifyRegistrationKeyProof(validator_key, altered_vout, signature));
    uint256 next_nonce = nonce;
    next_nonce.begin()[0] ^= 1;
    const auto altered_nonce = Consensus::Hybrid::RegistrationDigest(
        genesis, validator_key, stake_txid, 0, amount, 50000, next_nonce);
    BOOST_CHECK(!Consensus::Hybrid::VerifyRegistrationKeyProof(validator_key, altered_nonce, signature));
    const auto altered_chain = Consensus::Hybrid::RegistrationDigest(
        uint256{}, validator_key, stake_txid, 0, amount, 50000, nonce);
    BOOST_CHECK(!Consensus::Hybrid::VerifyRegistrationKeyProof(validator_key, altered_chain, signature));

    signature[signature.size() / 2] ^= 1;
    BOOST_CHECK(!Consensus::Hybrid::VerifyRegistrationKeyProof(validator_key, digest, signature));
}


BOOST_AUTO_TEST_CASE(hybrid_stake_admission_bookkeeping)
{
    using namespace Consensus::Hybrid;
    StakeAdmissionBook registry;
    uint256 txid;
    txid.begin()[0] = 42;
    uint256 nonce;
    nonce.begin()[0] = 7;
    ValidatedStakeEvidence evidence;
    evidence.outpoint = StakeOutpoint{txid, 0};
    evidence.amount = 1000 * COIN;
    evidence.confirmations = PROPOSED_MIN_CONFIRMATIONS;
    evidence.unspent = true;
    evidence.owner_authorized = true;
    evidence.lock_enforced = true;

    BOOST_CHECK(registry.Register("alice", evidence, nonce));
    BOOST_CHECK(registry.IsCommitted(evidence.outpoint));
    BOOST_CHECK(!registry.Register("alice", evidence, nonce));
    BOOST_CHECK(!registry.Register("bob", evidence, nonce));
    BOOST_CHECK(registry.Unregister("alice"));
    BOOST_CHECK(!registry.IsCommitted(evidence.outpoint));
    // Used nonce remains consumed even after unregistering.
    BOOST_CHECK(!registry.Register("alice", evidence, nonce));
    nonce.begin()[0] = 8;
    BOOST_CHECK(registry.Register("alice", evidence, nonce));

    StakeAdmissionBook invalid;
    uint256 fresh_nonce;
    fresh_nonce.begin()[0] = 10;
    auto probe = evidence;
    probe.unspent = false;
    BOOST_CHECK(!invalid.Register("bob", probe, fresh_nonce));
    probe = evidence;
    probe.owner_authorized = false;
    BOOST_CHECK(!invalid.Register("bob", probe, fresh_nonce));
    probe = evidence;
    probe.lock_enforced = false;
    BOOST_CHECK(!invalid.Register("bob", probe, fresh_nonce));
    probe = evidence;
    probe.confirmations = PROPOSED_MIN_CONFIRMATIONS - 1;
    BOOST_CHECK(!invalid.Register("bob", probe, fresh_nonce));
    probe = evidence;
    probe.amount = MINIMUM_STAKE - 1;
    BOOST_CHECK(!invalid.Register("bob", probe, fresh_nonce));
    probe = evidence;
    probe.amount = MAX_MONEY + 1;
    BOOST_CHECK(!invalid.Register("bob", probe, fresh_nonce));
    BOOST_CHECK(invalid.Register("bob", evidence, fresh_nonce));
}


BOOST_AUTO_TEST_CASE(hybrid_utxo_inspection)
{
    using namespace Consensus::Hybrid;
    CCoinsView base;
    CCoinsViewCache cache(&base);
    uint256 txid;
    txid.begin()[0] = 51;
    const StakeOutpoint stake{txid, 0};
    const COutPoint outpoint{Txid::FromUint256(txid), 0};

    auto missing = InspectStakeOutpoint(cache, stake, 200);
    BOOST_CHECK(!missing.unspent);
    BOOST_CHECK(!missing.owner_authorized);
    BOOST_CHECK(!missing.lock_enforced);

    CTxOut output;
    output.nValue = 2000 * COIN;
    output.scriptPubKey = CScript() << OP_TRUE;
    cache.AddCoin(outpoint, Coin(std::move(output), 100, false), false);

    auto evidence = InspectStakeOutpoint(cache, stake, 199);
    BOOST_CHECK(evidence.unspent);
    BOOST_CHECK_EQUAL(evidence.amount, 2000 * COIN);
    BOOST_CHECK_EQUAL(evidence.confirmations, 100U);
    BOOST_CHECK(!evidence.owner_authorized);
    BOOST_CHECK(!evidence.lock_enforced);
    StakeAdmissionBook book;
    uint256 nonce;
    nonce.begin()[0] = 4;
    BOOST_CHECK(!book.Register("validator", evidence, nonce));

    auto premature = InspectStakeOutpoint(cache, stake, 99);
    BOOST_CHECK(!premature.unspent);
    auto age_one = InspectStakeOutpoint(cache, stake, 100);
    BOOST_CHECK_EQUAL(age_one.confirmations, 1U);

    // Provably unspendable outputs, empty scripts and insufficient value
    // must never be interpreted as eligible staking deposits.
    uint256 bad_txid = txid;
    bad_txid.begin()[0] = 52;
    COutPoint bad_outpoint{Txid::FromUint256(bad_txid), 0};
    CTxOut bad_output;
    bad_output.nValue = 2000 * COIN;
    bad_output.scriptPubKey = CScript() << OP_RETURN;
    cache.AddCoin(bad_outpoint, Coin(std::move(bad_output), 101, false), false);
    BOOST_CHECK(!InspectStakeOutpoint(cache, StakeOutpoint{bad_txid, 0}, 200).unspent);

    bad_txid.begin()[0] = 53;
    bad_outpoint = COutPoint{Txid::FromUint256(bad_txid), 0};
    CTxOut low_output;
    low_output.nValue = MINIMUM_STAKE - 1;
    low_output.scriptPubKey = CScript() << OP_TRUE;
    cache.AddCoin(bad_outpoint, Coin(std::move(low_output), 101, false), false);
    BOOST_CHECK(!InspectStakeOutpoint(cache, StakeOutpoint{bad_txid, 0}, 200).unspent);

    uint256 minted_txid = txid;
    minted_txid.begin()[0] = 54;
    const COutPoint minted_outpoint{Txid::FromUint256(minted_txid), 0};
    CTxOut minted_output;
    minted_output.nValue = 2000 * COIN;
    minted_output.scriptPubKey = CScript() << OP_TRUE;
    cache.AddCoin(minted_outpoint, Coin(std::move(minted_output), 100, true), false);
    BOOST_CHECK(!InspectStakeOutpoint(cache, StakeOutpoint{minted_txid, 0}, 198).unspent);
    auto mature = InspectStakeOutpoint(cache, StakeOutpoint{minted_txid, 0}, 199);
    BOOST_CHECK(mature.unspent);
    BOOST_CHECK_EQUAL(mature.confirmations, 100U);

    cache.SpendCoin(outpoint);
    auto spent = InspectStakeOutpoint(cache, stake, 200);
    BOOST_CHECK(!spent.unspent);
}


BOOST_AUTO_TEST_CASE(hybrid_stake_spend_conflict)
{
    using namespace Consensus::Hybrid;
    StakeAdmissionBook book;
    uint256 txid;
    txid.begin()[0] = 0x67;
    uint256 nonce;
    nonce.begin()[0] = 0x21;
    ValidatedStakeEvidence proof;
    proof.outpoint = StakeOutpoint{txid, 2};
    proof.amount = 1500 * COIN;
    proof.confirmations = PROPOSED_MIN_CONFIRMATIONS;
    proof.unspent = true;
    proof.owner_authorized = true; // SIMULATED evidence only; not mainnet-safe.
    proof.lock_enforced = true; // SIMULATED evidence only.
    BOOST_REQUIRE(book.Register("validator-A", proof, nonce));

    CMutableTransaction ordinary;
    ordinary.vin.emplace_back(COutPoint{Txid::FromUint256(txid), 3});
    BOOST_CHECK(!SpendsCommittedStake(CTransaction(ordinary), book));
    ordinary.vin.emplace_back(COutPoint{Txid::FromUint256(txid), 2});
    BOOST_CHECK(SpendsCommittedStake(CTransaction(ordinary), book));
    BOOST_CHECK(book.Unregister("validator-A"));
    BOOST_CHECK(!SpendsCommittedStake(CTransaction(ordinary), book));
}


BOOST_AUTO_TEST_CASE(hybrid_bond_lifecycle)
{
    using namespace Consensus::Hybrid;
    BondLifecycle lifecycle;
    uint256 txid;
    txid.begin()[0] = 0x42;
    const StakeOutpoint bond{txid, 1};
    BOOST_CHECK(lifecycle.Bond("A", bond, 100, 100));
    BOOST_CHECK(lifecycle.IsLocked(bond));
    BOOST_CHECK(!lifecycle.IsEligible("A"));
    BOOST_CHECK(!lifecycle.Bond("B", bond, 100, 100));
    BOOST_CHECK(!lifecycle.Withdraw("A", 200));
    BOOST_CHECK(!lifecycle.RequestExit("A", 190, 50));
    BOOST_CHECK(!lifecycle.Bond("A", StakeOutpoint{txid, 2}, 120, 100));
    BOOST_CHECK(!lifecycle.Activate("A", 199));
    BOOST_CHECK(lifecycle.Activate("A", 200));
    BOOST_CHECK(lifecycle.IsEligible("A"));
    BOOST_CHECK(!lifecycle.RequestExit("A", 200, UINT32_MAX));
    BOOST_CHECK(!lifecycle.RequestExit("A", 201, 143));
    BOOST_CHECK(lifecycle.RequestExit("A", 201, PROPOSED_UNBONDING_BLOCKS));
    BOOST_CHECK(!lifecycle.Activate("A", 300));
    BOOST_CHECK(!lifecycle.RequestExit("A", 202, 50));
    BOOST_CHECK(!lifecycle.IsEligible("A"));
    BOOST_CHECK(lifecycle.IsLocked(bond));
    BOOST_CHECK(!lifecycle.Withdraw("A", 344));
    BOOST_CHECK(lifecycle.Withdraw("A", 345));
    BOOST_CHECK(!lifecycle.IsLocked(bond));
    BOOST_CHECK(!lifecycle.Withdraw("A", 300));
    BOOST_CHECK(lifecycle.Bond("B", bond, 300, 100));
    BOOST_CHECK(!lifecycle.Bond("C", StakeOutpoint{txid, 2}, UINT32_MAX, 1));
}


BOOST_AUTO_TEST_CASE(hybrid_p2wpkh_owner_proof)
{
    using namespace Consensus::Hybrid;
    CKey owner;
    owner.MakeNewKey(true);
    const CPubKey pub = owner.GetPubKey();
    const uint160 keyhash = Hash160(pub);
    CTxOut deposit;
    deposit.nValue = 2000 * COIN;
    deposit.scriptPubKey = CScript() << OP_0 <<
        std::vector<unsigned char>(keyhash.begin(), keyhash.end());
    uint256 genesis;
    genesis.begin()[0] = 1;
    uint256 txid;
    txid.begin()[0] = 2;
    uint256 nonce;
    nonce.begin()[0] = 3;
    const uint256 digest = RegistrationDigest(genesis, pub, txid, 0, deposit.nValue, 50000, nonce);
    std::vector<unsigned char> signature;
    BOOST_REQUIRE(owner.Sign(digest, signature));
    BOOST_CHECK(VerifyP2WPKHRegistration(deposit, pub, digest, signature));

    CKey attacker;
    attacker.MakeNewKey(true);
    BOOST_CHECK(!VerifyP2WPKHRegistration(deposit, attacker.GetPubKey(), digest, signature));
    uint256 wrong_digest = digest;
    wrong_digest.begin()[0] ^= 1;
    BOOST_CHECK(!VerifyP2WPKHRegistration(deposit, pub, wrong_digest, signature));
    // The signature binds chain, outpoint, amount, height and nonce.
    uint256 foreign_genesis = genesis;
    foreign_genesis.begin()[0] ^= 1;
    BOOST_CHECK(!VerifyP2WPKHRegistration(deposit, pub,
        RegistrationDigest(foreign_genesis, pub, txid, 0, deposit.nValue, 50000, nonce), signature));
    uint256 different_txid = txid;
    different_txid.begin()[0] ^= 1;
    BOOST_CHECK(!VerifyP2WPKHRegistration(deposit, pub,
        RegistrationDigest(genesis, pub, different_txid, 0, deposit.nValue, 50000, nonce), signature));
    BOOST_CHECK(!VerifyP2WPKHRegistration(deposit, pub,
        RegistrationDigest(genesis, pub, txid, 1, deposit.nValue, 50000, nonce), signature));
    BOOST_CHECK(!VerifyP2WPKHRegistration(deposit, pub,
        RegistrationDigest(genesis, pub, txid, 0, deposit.nValue + 1, 50000, nonce), signature));
    BOOST_CHECK(!VerifyP2WPKHRegistration(deposit, pub,
        RegistrationDigest(genesis, pub, txid, 0, deposit.nValue, 50001, nonce), signature));
    uint256 another_nonce = nonce;
    another_nonce.begin()[0] ^= 1;
    BOOST_CHECK(!VerifyP2WPKHRegistration(deposit, pub,
        RegistrationDigest(genesis, pub, txid, 0, deposit.nValue, 50000, another_nonce), signature));
    CTxOut wrong_script = deposit;
    wrong_script.scriptPubKey = CScript() << OP_TRUE;
    BOOST_CHECK(!VerifyP2WPKHRegistration(wrong_script, pub, digest, signature));
}


BOOST_AUTO_TEST_CASE(hybrid_stake_block_undo)
{
    using namespace Consensus::Hybrid;
    StakeStateUndoPrototype state;
    uint256 txid; txid.begin()[0] = 44;
    const StakeOutpoint stake{txid, 0};
    uint256 first; first.begin()[0] = 1;
    uint256 second; second.begin()[0] = 2;
    uint256 third; third.begin()[0] = 3;
    StakeBlockUndo undo1, undo2;
    BOOST_REQUIRE(state.ApplyBlock(uint256{}, first,
        {{StakeEventType::BOND, "A", stake, 1000 * COIN}}, undo1));
    BOOST_CHECK(state.IsBonded("A"));
    BOOST_CHECK(state.IsClaimed(stake));
    BOOST_CHECK(!state.ApplyBlock(first, second,
        {{StakeEventType::BOND, "B", stake, 1000 * COIN}}, undo2));
    BOOST_CHECK(state.Tip() == first);
    BOOST_CHECK(!state.ApplyBlock(first, second,
        {{StakeEventType::EXIT, "A", stake},
         {StakeEventType::BOND, "B", stake, 1000 * COIN}}, undo2));
    BOOST_CHECK(state.IsBonded("A"));
    BOOST_REQUIRE(state.ApplyBlock(first, second,
        {{StakeEventType::EXIT, "A", stake}}, undo2));
    BOOST_CHECK(!state.IsBonded("A"));
    BOOST_CHECK(state.IsClaimed(stake));
    BOOST_CHECK(!state.DisconnectBlock(undo1));
    BOOST_REQUIRE(state.DisconnectBlock(undo2));
    BOOST_CHECK(state.IsBonded("A"));
    BOOST_CHECK(state.Tip() == first);
    BOOST_CHECK(!state.ApplyBlock(first, third,
        {{StakeEventType::EXIT, "A", stake},
         {StakeEventType::WITHDRAW, "A", stake}}, undo2));
    BOOST_CHECK(state.IsBonded("A"));
    BOOST_CHECK(state.IsClaimed(stake));
    BOOST_REQUIRE(state.ApplyBlock(first, third,
        {{StakeEventType::EXIT, "A", stake}}, undo2));
    uint256 fourth; fourth.begin()[0] = 4;
    StakeBlockUndo undo3;
    BOOST_REQUIRE(state.ApplyBlock(third, fourth,
        {{StakeEventType::WITHDRAW, "A", stake}}, undo3));
    BOOST_CHECK(!state.IsClaimed(stake));
    BOOST_REQUIRE(state.DisconnectBlock(undo3));
    BOOST_CHECK(state.IsClaimed(stake));
    BOOST_REQUIRE(state.DisconnectBlock(undo2));
    BOOST_CHECK(state.IsBonded("A"));
    BOOST_REQUIRE(state.DisconnectBlock(undo1));
    BOOST_CHECK(!state.IsBonded("A"));
    BOOST_CHECK(!state.IsClaimed(stake));
    BOOST_CHECK(state.Tip().IsNull());
}


BOOST_AUTO_TEST_CASE(hybrid_stake_replay)
{
    using namespace Consensus::Hybrid;
    uint256 txid; txid.begin()[0] = 55;
    const StakeOutpoint stake{txid, 0};
    uint256 a; a.begin()[0] = 11;
    uint256 b; b.begin()[0] = 12;
    uint256 c; c.begin()[0] = 13;
    const std::vector<StakeReplayBlock> history{
        {uint256{}, a, {{StakeEventType::BOND, "A", stake, 1000 * COIN}}},
        {a, b, {{StakeEventType::EXIT, "A", stake}}},
        {b, c, {{StakeEventType::WITHDRAW, "A", stake}}}
    };
    StakeStateUndoPrototype before_restart;
    BOOST_REQUIRE(ReplayStakeBlocks(history, before_restart));
    BOOST_CHECK(before_restart.Tip() == c);
    BOOST_CHECK(!before_restart.IsClaimed(stake));
    StakeStateUndoPrototype reconstructed;
    BOOST_REQUIRE(ReplayStakeBlocks(history, reconstructed));
    BOOST_CHECK(reconstructed.Tip() == before_restart.Tip());
    BOOST_CHECK(!reconstructed.IsClaimed(stake));
    const std::vector<StakeReplayBlock> bad_history{
        {uint256{}, a, {{StakeEventType::BOND, "A", stake, 1000 * COIN}}},
        {c, b, {{StakeEventType::EXIT, "A", stake}}}
    };
    BOOST_CHECK(!ReplayStakeBlocks(bad_history, reconstructed));
    BOOST_CHECK(reconstructed.Tip() == c);
    BOOST_CHECK(!reconstructed.IsClaimed(stake));
}


BOOST_AUTO_TEST_CASE(hybrid_stake_state_commitment)
{
    using namespace Consensus::Hybrid;
    uint256 txid1; txid1.begin()[0] = 1;
    uint256 txid2; txid2.begin()[0] = 2;
    const StakeStateRecord one{StakeOutpoint{txid1, 0}, false};
    const StakeStateRecord two{StakeOutpoint{txid2, 1}, false};
    std::map<std::string, StakeStateRecord> a, b;
    a.emplace("Alice", one); a.emplace("Bob", two);
    b.emplace("Bob", two); b.emplace("Alice", one);
    const uint256 commitment = StakeStateCommitment(a);
    BOOST_CHECK(commitment == StakeStateCommitment(b));
    b["Bob"].exiting = true;
    BOOST_CHECK(commitment != StakeStateCommitment(b));
    b["Bob"].exiting = false;
    b["Bob"].outpoint.vout = 2;
    BOOST_CHECK(commitment != StakeStateCommitment(b));
    BOOST_CHECK(StakeStateCommitment(a) != StakeStateCommitment({}));
}


BOOST_AUTO_TEST_CASE(hybrid_state_commitment_reorg)
{
    using namespace Consensus::Hybrid;
    uint256 txid1; txid1.begin()[0] = 61;
    uint256 txid2; txid2.begin()[0] = 62;
    const StakeOutpoint one{txid1, 0};
    const StakeOutpoint two{txid2, 1};
    uint256 a; a.begin()[0] = 21;
    uint256 b; b.begin()[0] = 22;
    uint256 alternate; alternate.begin()[0] = 23;

    // Construct a canonical expected state for each branch.
    const std::map<std::string, StakeStateRecord> only_alice{
        {"Alice", StakeStateRecord{one, false}}};
    const std::map<std::string, StakeStateRecord> original_branch{
        {"Alice", StakeStateRecord{one, true}}};
    const std::map<std::string, StakeStateRecord> alternate_branch{
        {"Alice", StakeStateRecord{one, false}},
        {"Bob", StakeStateRecord{two, false}}};

    StakeStateUndoPrototype state;
    StakeBlockUndo undo_a, undo_b, undo_alt;
    BOOST_REQUIRE(state.ApplyBlock(uint256{}, a,
        {{StakeEventType::BOND, "Alice", one, 1000 * COIN}}, undo_a));
    BOOST_CHECK(state.Tip() == a);
    BOOST_CHECK(StakeStateCommitment(state.Records()) == StakeStateCommitment(only_alice));

    BOOST_REQUIRE(state.ApplyBlock(a, b,
        {{StakeEventType::EXIT, "Alice", one}}, undo_b));
    BOOST_CHECK(!state.IsBonded("Alice"));
    BOOST_CHECK(StakeStateCommitment(state.Records()) == StakeStateCommitment(original_branch));
    BOOST_CHECK(StakeStateCommitment(original_branch) != StakeStateCommitment(only_alice));

    BOOST_REQUIRE(state.DisconnectBlock(undo_b));
    BOOST_CHECK(state.Tip() == a);
    BOOST_CHECK(state.IsBonded("Alice"));
    BOOST_CHECK(StakeStateCommitment(state.Records()) == StakeStateCommitment(only_alice));

    BOOST_REQUIRE(state.ApplyBlock(a, alternate,
        {{StakeEventType::BOND, "Bob", two, 1000 * COIN}}, undo_alt));
    BOOST_CHECK(state.Tip() == alternate);
    BOOST_CHECK(state.IsBonded("Alice"));
    BOOST_CHECK(state.IsBonded("Bob"));
    BOOST_CHECK(StakeStateCommitment(state.Records()) == StakeStateCommitment(alternate_branch));
    BOOST_CHECK(StakeStateCommitment(alternate_branch) != StakeStateCommitment(original_branch));

    // Reconstruct the competing branch from a fresh empty state.
    StakeStateUndoPrototype rebuilt;
    BOOST_REQUIRE(ReplayStakeBlocks({
        {uint256{}, a, {{StakeEventType::BOND, "Alice", one, 1000 * COIN}}},
        {a, alternate, {{StakeEventType::BOND, "Bob", two, 1000 * COIN}}}
    }, rebuilt));
    BOOST_CHECK(rebuilt.Tip() == state.Tip());
    BOOST_CHECK(StakeStateCommitment(rebuilt.Records()) == StakeStateCommitment(state.Records()));
    BOOST_CHECK(rebuilt.IsBonded("Alice") == state.IsBonded("Alice"));
    BOOST_CHECK(rebuilt.IsBonded("Bob") == state.IsBonded("Bob"));
}


BOOST_AUTO_TEST_CASE(hybrid_height_ledger_withdrawal)
{
    using namespace Consensus::Hybrid;
    HeightStakeLedger ledger;
    uint256 txid; txid.begin()[0] = 81;
    const StakeOutpoint stake{txid, 0};
    uint256 current; current.begin()[0] = 10;
    HeightBlockUndo bond_undo;
    BOOST_REQUIRE(ledger.Apply(uint256{}, current, 100,
        {{StakeEventType::BOND, "A", stake, 1000 * COIN}}, bond_undo));
    BOOST_CHECK(ledger.IsLocked(stake));
    BOOST_CHECK(!ledger.IsBonded("A"));
    BOOST_CHECK(!ledger.Apply(current, txid, 102, {}, bond_undo));
    BOOST_CHECK(ledger.Tip() == current);

    uint256 next;
    for (uint32_t height = 101; height <= 200; ++height) {
        next.SetNull();
        next.begin()[0] = 11;
        next.begin()[1] = static_cast<unsigned char>(height);
        HeightBlockUndo undo;
        BOOST_REQUIRE(ledger.Apply(current, next, height, {}, undo));
        current = next;
        BOOST_CHECK(ledger.IsBonded("A") == (height >= 200));
    }
    uint256 exit_block; exit_block.begin()[0] = 12;
    HeightBlockUndo exit_undo;
    BOOST_REQUIRE(ledger.Apply(current, exit_block, 201,
        {{StakeEventType::EXIT, "A", stake}}, exit_undo));
    BOOST_CHECK(!ledger.IsBonded("A"));
    BOOST_CHECK(ledger.IsLocked(stake));
    BOOST_CHECK(!ledger.CanWithdraw("A", 344));
    BOOST_CHECK(ledger.CanWithdraw("A", 345));
    uint256 invalid; invalid.begin()[0] = 13;
    HeightBlockUndo withdrawal_undo;
    BOOST_CHECK(!ledger.Apply(exit_block, invalid, 202,
        {{StakeEventType::WITHDRAW, "A", stake}}, withdrawal_undo));
    BOOST_CHECK(ledger.Tip() == exit_block);
    BOOST_CHECK(ledger.IsLocked(stake));
    // Invalid attempts must not poison the next valid block.
    BOOST_CHECK(!ledger.Apply(exit_block, invalid, 202,
        {{StakeEventType::BOND, "B", stake, 1000 * COIN}}, withdrawal_undo));

    // Reaching the withdrawal height must be represented by contiguous blocks.
    current = exit_block;
    for (uint32_t height = 202; height <= 344; ++height) {
        next.SetNull();
        next.begin()[0] = 14;
        next.begin()[1] = static_cast<unsigned char>(height);
        HeightBlockUndo undo;
        BOOST_REQUIRE(ledger.Apply(current, next, height, {}, undo));
        current = next;
    }
    uint256 final_block; final_block.begin()[0] = 15;
    HeightBlockUndo final_undo;
    BOOST_REQUIRE(ledger.Apply(current, final_block, 345,
        {{StakeEventType::WITHDRAW, "A", stake}}, final_undo));
    BOOST_CHECK(!ledger.IsLocked(stake));
    // A fabricated or inconsistent snapshot must not be accepted as undo.
    HeightBlockUndo forged = final_undo;
    forged.previous_claims.clear();
    BOOST_CHECK(!ledger.Disconnect(forged));
    BOOST_CHECK(ledger.Tip() == final_block);
    forged = final_undo;
    forged.previous_height = 100;
    BOOST_CHECK(!ledger.Disconnect(forged));
    BOOST_CHECK(ledger.Tip() == final_block);
    BOOST_REQUIRE(ledger.Disconnect(final_undo));
    BOOST_CHECK(ledger.IsLocked(stake));
    BOOST_CHECK(ledger.Tip() == current);
    // Undo must restore the pending exit, allowing a different block at 345.
    uint256 alt; alt.begin()[0] = 16;
    HeightBlockUndo alternate_undo;
    BOOST_REQUIRE(ledger.Apply(current, alt, 345, {}, alternate_undo));
    BOOST_CHECK(ledger.IsLocked(stake));
    BOOST_CHECK(ledger.CanWithdraw("A", 345));
    BOOST_REQUIRE(ledger.Disconnect(alternate_undo));
    BOOST_CHECK(ledger.Tip() == current);
}


BOOST_AUTO_TEST_CASE(hybrid_height_replay_atomicity)
{
    using namespace Consensus::Hybrid;
    uint256 txid; txid.begin()[0] = 91;
    const StakeOutpoint stake{txid, 0};
    uint256 a; a.begin()[0] = 31;
    uint256 last = a;
    std::vector<HeightStakeReplayBlock> history{
        {uint256{}, a, 100, {{StakeEventType::BOND, "A", stake, 1000 * COIN}}}
    };
    // 100 confirmation blocks followed by the exit and unbonding interval.
    for (uint32_t height = 101; height <= 345; ++height) {
        uint256 block;
        block.begin()[0] = 32;
        block.begin()[1] = static_cast<unsigned char>(height);
        const std::vector<StakeEvent> events = height == 201 ?
            std::vector<StakeEvent>{{StakeEventType::EXIT, "A", stake}} :
            (height == 345 ? std::vector<StakeEvent>{{StakeEventType::WITHDRAW, "A", stake}} :
                             std::vector<StakeEvent>{});
        history.push_back({last, block, height, events});
        last = block;
    }
    HeightStakeLedger state;
    BOOST_REQUIRE(ReplayHeightStakeBlocks(history, state));
    BOOST_CHECK(state.Tip() == last);
    BOOST_CHECK(!state.IsLocked(stake));

    auto corrupt = history;
    corrupt[3].height += 1; // Discontinuous block heights.
    BOOST_CHECK(!ReplayHeightStakeBlocks(corrupt, state));
    BOOST_CHECK(state.Tip() == last);
    BOOST_CHECK(!state.IsLocked(stake));

    corrupt = history;
    // Move the exit to height 202: a withdrawal at 345 is now too early.
    corrupt[101].events.clear();
    corrupt[102].events = {{StakeEventType::EXIT, "A", stake}};
    BOOST_CHECK(!ReplayHeightStakeBlocks(corrupt, state));
    BOOST_CHECK(state.Tip() == last);

    corrupt = history;
    corrupt[2].parent.SetNull(); // Broken parent chain.
    BOOST_CHECK(!ReplayHeightStakeBlocks(corrupt, state));
    BOOST_CHECK(state.Tip() == last);
}


BOOST_AUTO_TEST_CASE(hybrid_height_spend_guard)
{
    using namespace Consensus::Hybrid;
    HeightStakeLedger ledger;
    uint256 txid; txid.begin()[0] = 104;
    const StakeOutpoint stake{txid, 1};
    uint256 a; a.begin()[0] = 105;
    HeightBlockUndo bond_undo;
    BOOST_REQUIRE(ledger.Apply(uint256{}, a, 100,
        {{StakeEventType::BOND, "A", stake, 1000 * COIN}}, bond_undo));

    CMutableTransaction spending;
    spending.vin.emplace_back(COutPoint{Txid::FromUint256(txid), 0});
    BOOST_CHECK(!SpendsHeightLockedStake(CTransaction(spending), ledger));
    spending.vin.emplace_back(COutPoint{Txid::FromUint256(txid), 1});
    BOOST_CHECK(SpendsHeightLockedStake(CTransaction(spending), ledger));

    uint256 parent = a;
    for (uint32_t height = 101; height <= 200; ++height) {
        uint256 block;
        block.begin()[0] = 106;
        block.begin()[1] = static_cast<unsigned char>(height);
        HeightBlockUndo undo;
        BOOST_REQUIRE(ledger.Apply(parent, block, height, {}, undo));
        parent = block;
    }
    uint256 exit; exit.begin()[0] = 107;
    HeightBlockUndo exit_undo;
    BOOST_REQUIRE(ledger.Apply(parent, exit, 201,
        {{StakeEventType::EXIT, "A", stake}}, exit_undo));
    BOOST_CHECK(SpendsHeightLockedStake(CTransaction(spending), ledger));
    BOOST_REQUIRE(ledger.Disconnect(exit_undo));
    BOOST_CHECK(SpendsHeightLockedStake(CTransaction(spending), ledger));
    BOOST_REQUIRE(ledger.Disconnect(bond_undo) == false); // Not the current tip.
}


BOOST_AUTO_TEST_CASE(hybrid_block_spend_guard)
{
    using namespace Consensus::Hybrid;
    HeightStakeLedger ledger;
    uint256 stake_id; stake_id.begin()[0] = 111;
    uint256 other_id; other_id.begin()[0] = 112;
    const StakeOutpoint stake{stake_id, 0};
    const StakeOutpoint other{other_id, 1};
    CMutableTransaction spend;
    spend.vin.emplace_back(COutPoint{Txid::FromUint256(stake_id), 0});
    const std::vector<CTransactionRef> transactions{MakeTransactionRef(spend)};
    BOOST_CHECK(!BlockSpendsBondedStake(transactions, {}, ledger));
    BOOST_CHECK(BlockSpendsBondedStake(transactions,
        {{StakeEventType::BOND, "A", stake, 1000 * COIN}}, ledger));
    BOOST_CHECK(!BlockSpendsBondedStake(transactions,
        {{StakeEventType::BOND, "B", other}}, ledger));
    BOOST_CHECK(BlockSpendsBondedStake({CTransactionRef{}}, {}, ledger));

    uint256 block; block.begin()[0] = 113;
    HeightBlockUndo undo;
    BOOST_REQUIRE(ledger.Apply(uint256{}, block, 100,
        {{StakeEventType::BOND, "A", stake, 1000 * COIN}}, undo));
    BOOST_CHECK(BlockSpendsBondedStake(transactions, {}, ledger));
    BOOST_CHECK(BlockSpendsBondedStake(transactions,
        {{StakeEventType::WITHDRAW, "A", stake}}, ledger));
    BOOST_REQUIRE(ledger.Disconnect(undo));
    BOOST_CHECK(!BlockSpendsBondedStake(transactions, {}, ledger));
}


BOOST_AUTO_TEST_CASE(hybrid_stake_envelope)
{
    using namespace Consensus::Hybrid;
    StakeEnvelope original;
    original.intent = StakeIntent::BOND;
    original.outpoint.txid.begin()[0] = 0xab;
    original.outpoint.txid.begin()[31] = 0xcd;
    original.outpoint.vout = 0x12345678;
    original.validator_id.begin()[0] = 0xef;

    const CScript encoded = EncodeStakeEnvelope(original);
    StakeEnvelope decoded;
    BOOST_REQUIRE(DecodeStakeEnvelope(encoded, decoded));
    BOOST_CHECK(decoded.intent == original.intent);
    BOOST_CHECK(decoded.outpoint == original.outpoint);
    BOOST_CHECK(decoded.validator_id == original.validator_id);

    for (const StakeIntent intent : {StakeIntent::EXIT, StakeIntent::WITHDRAW}) {
        original.intent = intent;
        BOOST_REQUIRE(DecodeStakeEnvelope(EncodeStakeEnvelope(original), decoded));
        BOOST_CHECK(decoded.intent == intent);
    }
    BOOST_CHECK(!DecodeStakeEnvelope(CScript() << OP_TRUE, decoded));

    // A second opcode or alternate push encoding is not canonical.
    const CScript trailing = EncodeStakeEnvelope(original) << OP_TRUE;
    BOOST_CHECK(!DecodeStakeEnvelope(trailing, decoded));

    // Wrong version, opcode or magic fail closed.
    std::vector<unsigned char> payload;
    opcodetype opcode;
    CScript::const_iterator cursor = encoded.begin();
    BOOST_REQUIRE(encoded.GetOp(cursor, opcode));
    BOOST_REQUIRE(encoded.GetOp(cursor, opcode, payload));
    payload[4] = 2;
    BOOST_CHECK(!DecodeStakeEnvelope(CScript() << OP_RETURN << payload, decoded));
    payload[4] = 1;
    payload[5] = 4;
    BOOST_CHECK(!DecodeStakeEnvelope(CScript() << OP_RETURN << payload, decoded));
    payload[5] = 1;
    payload[0] = 'X';
    BOOST_CHECK(!DecodeStakeEnvelope(CScript() << OP_RETURN << payload, decoded));
    payload[0] = 'C';
    payload.pop_back();
    BOOST_CHECK(!DecodeStakeEnvelope(CScript() << OP_RETURN << payload, decoded));
}


BOOST_AUTO_TEST_CASE(hybrid_transaction_intent_scan)
{
    using namespace Consensus::Hybrid;
    StakeEnvelope event;
    event.outpoint.txid.begin()[0] = 44;
    event.outpoint.vout = 3;
    event.validator_id.begin()[0] = 77;
    CMutableTransaction mtx;
    mtx.vout.emplace_back(0, EncodeStakeEnvelope(event));
    StakeEnvelope output;
    BOOST_CHECK(ScanStakeIntent(CTransaction(mtx), output) == StakeIntentScanResult::ONE);
    BOOST_CHECK(output.outpoint == event.outpoint);
    BOOST_CHECK(output.validator_id == event.validator_id);

    mtx.vout.emplace_back(0, EncodeStakeEnvelope(event));
    BOOST_CHECK(ScanStakeIntent(CTransaction(mtx), output) == StakeIntentScanResult::INVALID);
    mtx.vout.pop_back();
    mtx.vout[0].nValue = 1;
    BOOST_CHECK(ScanStakeIntent(CTransaction(mtx), output) == StakeIntentScanResult::INVALID);
    mtx.vout[0].nValue = 0;
    const CScript valid = mtx.vout[0].scriptPubKey;
    CScript with_trailing_opcode = valid;
    with_trailing_opcode << OP_TRUE;
    mtx.vout[0].scriptPubKey = with_trailing_opcode;
    BOOST_CHECK(ScanStakeIntent(CTransaction(mtx), output) == StakeIntentScanResult::INVALID);

    mtx.vout[0].scriptPubKey = CScript() << OP_RETURN <<
        std::vector<unsigned char>{'N','O','T','S','T','A','K','E'};
    BOOST_CHECK(ScanStakeIntent(CTransaction(mtx), output) == StakeIntentScanResult::NONE);
    mtx.vout[0].scriptPubKey = valid;
    BOOST_CHECK(ScanStakeIntent(CTransaction(mtx), output) == StakeIntentScanResult::ONE);
}


BOOST_AUTO_TEST_CASE(hybrid_bond_parent_utxo_owner)
{
    using namespace Consensus::Hybrid;
    CCoinsView base;
    CCoinsViewCache cache(&base);
    CKey key;
    key.MakeNewKey(true);
    const CPubKey pub = key.GetPubKey();
    const uint160 owner = Hash160(pub);
    StakeEnvelope intent;
    intent.intent = StakeIntent::BOND;
    intent.validator_id = owner;
    intent.outpoint.txid.begin()[0] = 0xa1;
    intent.outpoint.vout = 2;
    const COutPoint outpoint{Txid::FromUint256(intent.outpoint.txid), intent.outpoint.vout};
    CTxOut deposit;
    deposit.nValue = 2000 * COIN;
    deposit.scriptPubKey = CScript() << OP_0 <<
        std::vector<unsigned char>(owner.begin(), owner.end());
    cache.AddCoin(outpoint, Coin(std::move(deposit), 100, false), false);
    uint256 genesis; genesis.begin()[0] = 0x42;
    uint256 nonce; nonce.begin()[0] = 0x54;
    const auto digest = RegistrationDigest(genesis, pub, intent.outpoint.txid,
        intent.outpoint.vout, 2000 * COIN, 200, nonce);
    std::vector<unsigned char> signature;
    BOOST_REQUIRE(key.Sign(digest, signature));
    BOOST_CHECK(VerifyBondIntentOwner(cache, intent, pub, signature,
        genesis, nonce, 199, 200));
    BOOST_CHECK(!VerifyBondIntentOwner(cache, intent, pub, signature,
        genesis, nonce, 198, 199));
    uint256 wrong = genesis;
    wrong.begin()[0] ^= 0x01;
    BOOST_CHECK(!VerifyBondIntentOwner(cache, intent, pub, signature,
        wrong, nonce, 199, 200));
    intent.validator_id.begin()[0] ^= 0x01;
    BOOST_CHECK(!VerifyBondIntentOwner(cache, intent, pub, signature,
        genesis, nonce, 199, 200));
    intent.validator_id = owner;
    intent.intent = StakeIntent::EXIT;
    BOOST_CHECK(!VerifyBondIntentOwner(cache, intent, pub, signature,
        genesis, nonce, 199, 200));
}



BOOST_AUTO_TEST_CASE(hybrid_height_block_undo_serialization)
{
    using namespace Consensus::Hybrid;

    HeightBlockUndo original;
    original.previous_tip.begin()[0] = 0x11;
    original.block.begin()[0] = 0x22;
    original.previous_height = 50000;
    original.previous_initialized = true;

    HeightBond bond;
    bond.outpoint.txid.begin()[0] = 0x33;
    bond.outpoint.vout = 7;
    bond.phase = BondPhase::BONDED;
    bond.eligible_height = 50000;
    bond.withdraw_height = 50144;
    bond.committed = 1000 * COIN;

    original.previous_bonds.emplace("validator-A", bond);
    original.previous_claims.insert(bond.outpoint);

    DataStream stream{};
    stream << original;

    HeightBlockUndo restored;
    stream >> restored;

    BOOST_CHECK(restored.previous_tip == original.previous_tip);
    BOOST_CHECK(restored.block == original.block);
    BOOST_CHECK_EQUAL(restored.previous_height, original.previous_height);
    BOOST_CHECK_EQUAL(restored.previous_initialized, original.previous_initialized);

    BOOST_REQUIRE_EQUAL(restored.previous_bonds.size(), 1U);
    const auto it = restored.previous_bonds.find("validator-A");
    BOOST_REQUIRE(it != restored.previous_bonds.end());

    BOOST_CHECK(it->second.outpoint == bond.outpoint);
    BOOST_CHECK(it->second.phase == bond.phase);
    BOOST_CHECK_EQUAL(it->second.eligible_height, bond.eligible_height);
    BOOST_CHECK_EQUAL(it->second.withdraw_height, bond.withdraw_height);
    BOOST_CHECK_EQUAL(it->second.committed, bond.committed);

    BOOST_REQUIRE_EQUAL(restored.previous_claims.size(), 1U);
    BOOST_CHECK(restored.previous_claims.count(bond.outpoint) == 1);
    BOOST_CHECK(stream.empty());
}

BOOST_AUTO_TEST_CASE(hybrid_height_bond_all_phases)
{
    using namespace Consensus::Hybrid;

    for (const BondPhase phase : {
             BondPhase::PENDING,
             BondPhase::BONDED,
             BondPhase::EXIT_PENDING}) {
        HeightBond original;
        original.outpoint.txid.begin()[0] = 0xA5;
        original.outpoint.vout = 3;
        original.phase = phase;
        original.eligible_height = 50000;
        original.withdraw_height = 50144;
        original.committed = 1000 * COIN;

        DataStream stream{};
        stream << original;

        HeightBond restored;
        stream >> restored;

        BOOST_CHECK(restored.outpoint.txid == original.outpoint.txid);
        BOOST_CHECK_EQUAL(restored.outpoint.vout, original.outpoint.vout);
        BOOST_CHECK(restored.phase == phase);
        BOOST_CHECK_EQUAL(restored.eligible_height, original.eligible_height);
        BOOST_CHECK_EQUAL(restored.withdraw_height, original.withdraw_height);
        BOOST_CHECK_EQUAL(restored.committed, original.committed);
        BOOST_CHECK(stream.empty());
    }
}

BOOST_AUTO_TEST_CASE(hybrid_height_bond_invalid_phase)
{
    using namespace Consensus::Hybrid;

    HeightBond original;
    original.outpoint.txid.begin()[0] = 0xA5;
    original.outpoint.vout = 3;
    original.phase = static_cast<BondPhase>(255);
    original.eligible_height = 50000;
    original.withdraw_height = 50144;
    original.committed = 1000 * COIN;

    DataStream stream{};
    stream << original;

    HeightBond restored;
    BOOST_CHECK_THROW(stream >> restored, std::ios_base::failure);
}

BOOST_AUTO_TEST_CASE(hybrid_height_bond_serialization)
{
    using namespace Consensus::Hybrid;

    HeightBond original;
    original.outpoint.txid.begin()[0] = 0xA5;
    original.outpoint.vout = 3;
    original.phase = BondPhase::BONDED;
    original.eligible_height = 50000;
    original.withdraw_height = 50144;
    original.committed = 1000 * COIN;

    DataStream stream{};
    stream << original;

    HeightBond restored;
    stream >> restored;

    BOOST_CHECK(restored.outpoint.txid == original.outpoint.txid);
    BOOST_CHECK_EQUAL(restored.outpoint.vout, original.outpoint.vout);
    BOOST_CHECK(restored.phase == original.phase);
    BOOST_CHECK_EQUAL(restored.eligible_height, original.eligible_height);
    BOOST_CHECK_EQUAL(restored.withdraw_height, original.withdraw_height);
    BOOST_CHECK_EQUAL(restored.committed, original.committed);
    BOOST_CHECK(stream.empty());
}

BOOST_AUTO_TEST_CASE(hybrid_stake_outpoint_serialization)
{
    using namespace Consensus::Hybrid;

    StakeOutpoint original;
    original.txid.begin()[0] = 0xA5;
    original.txid.begin()[31] = 0x5A;
    original.vout = 42;

    DataStream stream{};
    stream << original;

    StakeOutpoint restored;
    stream >> restored;

    BOOST_CHECK(restored.txid == original.txid);
    BOOST_CHECK_EQUAL(restored.vout, original.vout);
    BOOST_CHECK(stream.empty());
}

BOOST_AUTO_TEST_CASE(hybrid_exit_ownership_security)
{
    using namespace Consensus::Hybrid;

    CCoinsView base;
    CCoinsViewCache cache(&base);

    CKey owner;
    owner.MakeNewKey(true);

    CKey attacker;
    attacker.MakeNewKey(true);

    const CPubKey owner_pub = owner.GetPubKey();
    const CPubKey attacker_pub = attacker.GetPubKey();

    StakeEnvelope intent;
    intent.intent = StakeIntent::EXIT;
    intent.validator_id = Hash160(owner_pub);
    intent.outpoint.txid.begin()[0] = 0xA7;
    intent.outpoint.vout = 0;

    const COutPoint outpoint{
        Txid::FromUint256(intent.outpoint.txid),
        intent.outpoint.vout
    };

    CTxOut deposit;
    deposit.nValue = 2000 * COIN;
    deposit.scriptPubKey = CScript() << OP_0 <<
        std::vector<unsigned char>(
            intent.validator_id.begin(),
            intent.validator_id.end());

    cache.AddCoin(
        outpoint,
        Coin(std::move(deposit), 100, false),
        false);

    uint256 genesis;
    genesis.begin()[0] = 0x41;

    uint256 tx_hash;
    tx_hash.begin()[0] = 0x52;

    uint256 nonce;
    nonce.begin()[0] = 0x63;

    const std::string validator = intent.validator_id.GetHex();

    const uint256 digest = ExitAuthorizationDigest(
        genesis,
        tx_hash,
        validator,
        intent.outpoint,
        200,
        nonce);

    std::vector<unsigned char> signature;
    BOOST_REQUIRE(owner.Sign(digest, signature));

    // Build trusted parent state: the stake is bonded at height 200.
    HeightStakeLedger parent_ledger;
    uint256 parent_block;
    uint256 bond_block;
    parent_block.SetNull();
    bond_block.begin()[0] = 0x70;

    StakeEvent bond_event;
    bond_event.type = StakeEventType::BOND;
    bond_event.validator = intent.validator_id.GetHex();
    bond_event.outpoint = intent.outpoint;
    bond_event.committed = 2000 * COIN;

    HeightBlockUndo ledger_undo;
    BOOST_REQUIRE(parent_ledger.Apply(
        parent_block, bond_block, 100, {bond_event}, ledger_undo));

    parent_block = bond_block;
    for (uint32_t height = 101; height <= 200; ++height) {
        uint256 next_block;
        next_block.begin()[0] = static_cast<unsigned char>(height & 0xff);
        next_block.begin()[1] = static_cast<unsigned char>((height >> 8) & 0xff);
        if (next_block == parent_block) next_block.begin()[2] = 0x01;

        BOOST_REQUIRE(parent_ledger.Apply(
            parent_block, next_block, height, {}, ledger_undo));
        parent_block = next_block;
    }

    BOOST_REQUIRE(parent_ledger.IsBonded(intent.validator_id.GetHex()));
    BOOST_REQUIRE(parent_ledger.IsLocked(intent.outpoint));

    // The registered owner can authorize EXIT against bonded parent state.
    BOOST_CHECK(VerifyExitIntentOwner(
        cache, parent_ledger, intent, owner_pub, signature, digest, 200));

    // Another key cannot authorize EXIT for the registered owner.
    BOOST_CHECK(!VerifyExitIntentOwner(
        cache, parent_ledger, intent, attacker_pub, signature, digest, 200));

    // A signature for another message must not be accepted.
    uint256 wrong_digest = digest;
    wrong_digest.begin()[0] ^= 0x01;

    BOOST_CHECK(!VerifyExitIntentOwner(
        cache, parent_ledger, intent, owner_pub, signature, wrong_digest, 200));

    // The validator identifier must match the owner's public key.
    intent.validator_id.begin()[0] ^= 0x01;

    BOOST_CHECK(!VerifyExitIntentOwner(
        cache, parent_ledger, intent, owner_pub, signature, digest, 200));

    intent.validator_id = Hash160(owner_pub);

    // A BOND marker cannot be used as an EXIT authorization.
    intent.intent = StakeIntent::BOND;

    BOOST_CHECK(!VerifyExitIntentOwner(
        cache, parent_ledger, intent, owner_pub, signature, digest, 200));

    intent.intent = StakeIntent::EXIT;

    // The stake must meet the minimum confirmation requirement.
    BOOST_CHECK(!VerifyExitIntentOwner(
        cache, parent_ledger, intent, owner_pub, signature, digest, 198));
}


BOOST_AUTO_TEST_CASE(hybrid_bond_transaction_preflight)
{
    using namespace Consensus::Hybrid;
    CCoinsView base;
    CCoinsViewCache cache(&base);
    CKey key;
    key.MakeNewKey(true);
    const CPubKey pub = key.GetPubKey();
    StakeEnvelope intent;
    intent.intent = StakeIntent::BOND;
    intent.validator_id = Hash160(pub);
    intent.outpoint.txid.begin()[0] = 0xb1;
    intent.outpoint.vout = 1;
    CTxOut utxo;
    utxo.nValue = 2500 * COIN;
    utxo.scriptPubKey = CScript() << OP_0 <<
        std::vector<unsigned char>(intent.validator_id.begin(), intent.validator_id.end());
    cache.AddCoin(COutPoint{Txid::FromUint256(intent.outpoint.txid), 1},
        Coin(std::move(utxo), 100, false), false);
    uint256 genesis; genesis.begin()[0] = 0x42;
    uint256 nonce; nonce.begin()[0] = 0x55;
    std::vector<unsigned char> signature;
    BOOST_REQUIRE(key.Sign(RegistrationDigest(genesis, pub, intent.outpoint.txid,
        intent.outpoint.vout, 2500 * COIN, 200, nonce), signature));

    CMutableTransaction mtx;
    mtx.vout.emplace_back(0, EncodeStakeEnvelope(intent));
    BOOST_CHECK(PreflightBondTransaction(CTransaction(mtx), cache, pub, signature,
        genesis, nonce, 199, 200));
    mtx.vin.emplace_back(COutPoint{Txid::FromUint256(intent.outpoint.txid), 1});
    BOOST_CHECK(!PreflightBondTransaction(CTransaction(mtx), cache, pub, signature,
        genesis, nonce, 199, 200));
    mtx.vin.clear();
    mtx.vout.emplace_back(0, EncodeStakeEnvelope(intent));
    BOOST_CHECK(!PreflightBondTransaction(CTransaction(mtx), cache, pub, signature,
        genesis, nonce, 199, 200));
    mtx.vout.pop_back();
    intent.intent = StakeIntent::EXIT;
    mtx.vout[0].scriptPubKey = EncodeStakeEnvelope(intent);
    BOOST_CHECK(!PreflightBondTransaction(CTransaction(mtx), cache, pub, signature,
        genesis, nonce, 199, 200));
}


BOOST_AUTO_TEST_CASE(hybrid_embedded_bond_proof)
{
    using namespace Consensus::Hybrid;
    CCoinsView base;
    CCoinsViewCache view(&base);
    CKey owner; owner.MakeNewKey(true);
    const CPubKey pub = owner.GetPubKey();
    StakeEnvelope intent;
    intent.outpoint.txid.begin()[0] = 0xd1;
    intent.outpoint.vout = 1;
    intent.validator_id = Hash160(pub);
    CTxOut deposit;
    deposit.nValue = 3000 * COIN;
    deposit.scriptPubKey = CScript() << OP_0 <<
        std::vector<unsigned char>(intent.validator_id.begin(), intent.validator_id.end());
    view.AddCoin(COutPoint{Txid::FromUint256(intent.outpoint.txid), 1},
                 Coin(std::move(deposit), 100, false), false);
    uint256 genesis; genesis.begin()[0] = 0xd2;
    uint256 nonce; nonce.begin()[0] = 0xd3;
    StakeProofCarrier proof;
    proof.owner = pub;
    proof.nonce = nonce;
    // Sign the transaction without its proof carrier to avoid circular signing.
    CMutableTransaction mtx;
    mtx.vout.emplace_back(0, EncodeStakeEnvelope(intent));

    const uint256 digest = BondTransactionDigest(
        CTransaction(mtx), intent, pub, genesis, nonce,
        3000 * COIN, 200);

    BOOST_REQUIRE(owner.Sign(digest, proof.signature));

    const CScript encoded = EncodeStakeProofCarrier(proof);
    BOOST_REQUIRE(!encoded.empty());

    StakeProofCarrier decoded;
    BOOST_CHECK(DecodeStakeProofCarrier(encoded, decoded));
    BOOST_CHECK(decoded.nonce == nonce);

    mtx.vout.emplace_back(0, encoded);
    BOOST_CHECK(PreflightEmbeddedBondTransaction(CTransaction(mtx),
        view, genesis, 199, 200));
    // SECURITY REGRESSION: modifying transaction inputs must
    // invalidate the original embedded authorization.
    CMutableTransaction altered_input = mtx;

    uint256 unrelated_txid;
    unrelated_txid.begin()[0] = 0xee;

    altered_input.vin.emplace_back(
        COutPoint{Txid::FromUint256(unrelated_txid), 0});

    BOOST_CHECK(!PreflightEmbeddedBondTransaction(
        CTransaction(altered_input),
        view, genesis, 199, 200));


    // SECURITY REGRESSION: a copied proof must not authorize a
    // different transaction with the same bond registration details.
    CMutableTransaction transplanted = mtx;
    transplanted.nLockTime = 12345;
    BOOST_CHECK(!PreflightEmbeddedBondTransaction(CTransaction(transplanted),
        view, genesis, 199, 200));

    // SECURITY REGRESSION: changing a non-proof output must
    // invalidate the original transaction-bound authorization.
    CMutableTransaction altered_output = mtx;
    altered_output.vout.emplace_back(
        1 * COIN, CScript() << OP_TRUE);

    BOOST_CHECK(!PreflightEmbeddedBondTransaction(
        CTransaction(altered_output),
        view, genesis, 199, 200));

    mtx.vout.emplace_back(0, encoded);
    BOOST_CHECK(!PreflightEmbeddedBondTransaction(CTransaction(mtx),
        view, genesis, 199, 200));
    mtx.vout.pop_back();
    mtx.vout[1].nValue = 1;
    BOOST_CHECK(!PreflightEmbeddedBondTransaction(CTransaction(mtx),
        view, genesis, 199, 200));
    mtx.vout[1].nValue = 0;
    uint256 other_genesis = genesis;
    other_genesis.begin()[0] ^= 1;
    BOOST_CHECK(!PreflightEmbeddedBondTransaction(CTransaction(mtx),
        view, other_genesis, 199, 200));
}


BOOST_AUTO_TEST_CASE(hybrid_bond_transaction_digest)
{
    using namespace Consensus::Hybrid;
    CKey owner; owner.MakeNewKey(true);
    const CPubKey pub = owner.GetPubKey();
    StakeEnvelope intent;
    intent.outpoint.txid.begin()[0] = 0xc1;
    intent.validator_id = Hash160(pub);
    uint256 genesis; genesis.begin()[0] = 0xc2;
    uint256 nonce; nonce.begin()[0] = 0xc3;
    CMutableTransaction mtx;
    mtx.vin.emplace_back(COutPoint{Txid::FromUint256(intent.outpoint.txid), 2});
    mtx.vout.emplace_back(0, EncodeStakeEnvelope(intent));
    const auto digest = [&]() {
        return BondTransactionDigest(CTransaction(mtx), intent, pub, genesis,
            nonce, 2000 * COIN, 200);
    };
    const uint256 original = digest();
    std::vector<unsigned char> signature;
    BOOST_REQUIRE(owner.Sign(original, signature));
    BOOST_CHECK(pub.Verify(digest(), signature));
    mtx.vin[0].nSequence -= 1;
    BOOST_CHECK(digest() != original);
    BOOST_CHECK(!pub.Verify(digest(), signature));
    mtx.vin[0].nSequence += 1;
    mtx.vout.emplace_back(1 * COIN, CScript() << OP_TRUE);
    BOOST_CHECK(digest() != original);
    mtx.vout.pop_back();
    BOOST_CHECK(digest() == original);
    uint256 foreign = genesis;
    foreign.begin()[0] ^= 1;
    BOOST_CHECK(BondTransactionDigest(CTransaction(mtx), intent, pub,
        foreign, nonce, 2000 * COIN, 200) != original);
}


BOOST_AUTO_TEST_CASE(hybrid_proposed_subsidy_schedule)
{
    using namespace Consensus::Hybrid;
    const auto before = ProposedSubsidySplit(ACTIVATION_HEIGHT - 1, 500000);
    BOOST_CHECK(before.pow == 64 * COIN);
    BOOST_CHECK(before.pos == 0);
    const auto at = ProposedSubsidySplit(ACTIVATION_HEIGHT, 500000);
    BOOST_CHECK(at.pow == 32 * COIN);
    BOOST_CHECK(at.pos == 32 * COIN);
    BOOST_CHECK(at.total == 64 * COIN);
    const auto half = ProposedSubsidySplit(500000, 500000);
    BOOST_CHECK(half.pow == 16 * COIN);
    BOOST_CHECK(half.pos == 16 * COIN);
    BOOST_CHECK(half.pow + half.pos == half.total);
    BOOST_CHECK(ProposedSubsidySplit(-1, 500000).total == 0);
    BOOST_CHECK(ProposedSubsidySplit(50000, 0).total == 0);
    BOOST_CHECK(EffectiveStake(999 * COIN) == 0);
    BOOST_CHECK(EffectiveStake(1000 * COIN) == 1000 * COIN);
    BOOST_CHECK(EffectiveStake(800000 * COIN) == 250000 * COIN);
}


BOOST_AUTO_TEST_CASE(hybrid_halving_aware_validator_rewards)
{
    using namespace Consensus::Hybrid;

    constexpr int halving_interval = 500000;

    const auto before = ProposedSubsidySplit(49999, halving_interval);
    BOOST_CHECK_EQUAL(before.pos, 0);

    const auto activation = ProposedSubsidySplit(50000, halving_interval);
    BOOST_CHECK_EQUAL(activation.pos, 32 * COIN);

    const auto pre_halving = ProposedSubsidySplit(499999, halving_interval);
    BOOST_CHECK_EQUAL(pre_halving.pos, 32 * COIN);

    const auto first_halving = ProposedSubsidySplit(500000, halving_interval);
    BOOST_CHECK_EQUAL(first_halving.pos, 16 * COIN);

    const auto second_halving = ProposedSubsidySplit(1000000, halving_interval);
    BOOST_CHECK_EQUAL(second_halving.pos, 8 * COIN);

    for (const auto budget : {
             activation.pos,
             first_halving.pos,
             second_halving.pos}) {
        const auto rewards = AllocateRewards(
            {1000 * COIN, 1000 * COIN}, budget);

        BOOST_REQUIRE(rewards.valid);
        BOOST_REQUIRE_EQUAL(rewards.entries.size(), 2U);

        BOOST_CHECK_EQUAL(rewards.entries[0].reward, budget / 2);
        BOOST_CHECK_EQUAL(rewards.entries[1].reward, budget / 2);
        BOOST_CHECK_EQUAL(
            rewards.distributed + rewards.undistributed,
            budget);
    }
}

BOOST_AUTO_TEST_CASE(hybrid_validator_payout_script)
{
    using namespace Consensus::Hybrid;

    uint160 validator;
    validator.begin()[0] = 0x42;

    const std::string id = validator.GetHex();

    CScript payout;
    BOOST_REQUIRE(ValidatorPayoutScript(id, payout));

    const CScript expected = CScript() << OP_0 <<
        std::vector<unsigned char>(validator.begin(), validator.end());

    BOOST_CHECK(payout == expected);

    CScript rejected;
    BOOST_CHECK(!ValidatorPayoutScript("Alice", rejected));
    BOOST_CHECK(!ValidatorPayoutScript("", rejected));
    BOOST_CHECK(!ValidatorPayoutScript(std::string(40, 'g'), rejected));
    BOOST_CHECK(!ValidatorPayoutScript(std::string(40, 'A'), rejected));

    BOOST_CHECK(rejected.empty());
}

BOOST_AUTO_TEST_CASE(hybrid_validator_payment_halving_budgets)
{
    using namespace Consensus::Hybrid;

    uint160 alice;
    alice.begin()[0] = 0x41;

    uint160 bob;
    bob.begin()[0] = 0x42;

    LedgerRewardAllocation allocation;
    allocation.valid = true;

    for (const CAmount budget : {
             32 * COIN, 16 * COIN, 8 * COIN}) {

        allocation.distributed = budget;
        allocation.undistributed = 0;

        allocation.validators = {
            {alice.GetHex(), 1000 * COIN, 1000 * COIN, budget / 2},
            {bob.GetHex(), 1000 * COIN, 1000 * COIN, budget / 2}
        };

        const auto plan = BuildValidatorPaymentPlan(
            allocation, budget);

        BOOST_REQUIRE(plan.valid);
        BOOST_REQUIRE_EQUAL(plan.payments.size(), 2U);
        BOOST_CHECK_EQUAL(plan.distributed, budget);
        BOOST_CHECK_EQUAL(plan.undistributed, 0);

        BOOST_CHECK_EQUAL(plan.payments[0].amount, budget / 2);
        BOOST_CHECK_EQUAL(plan.payments[1].amount, budget / 2);

        // The allocation cannot claim a larger budget.
        BOOST_CHECK(!BuildValidatorPaymentPlan(
            allocation, budget / 2).valid);

        // The allocation must account for the entire budget.
        allocation.undistributed = 1;
        BOOST_CHECK(!BuildValidatorPaymentPlan(
            allocation, budget).valid);
    }

    BOOST_CHECK(!BuildValidatorPaymentPlan(
        allocation, -1).valid);

    BOOST_CHECK(!BuildValidatorPaymentPlan(
        allocation, 33 * COIN).valid);

    // No eligible validators: the entire budget remains unpaid.
    allocation.validators.clear();
    allocation.distributed = 0;
    allocation.undistributed = 8 * COIN;

    const auto empty = BuildValidatorPaymentPlan(
        allocation, 8 * COIN);

    BOOST_REQUIRE(empty.valid);
    BOOST_CHECK(empty.payments.empty());
    BOOST_CHECK_EQUAL(empty.undistributed, 8 * COIN);
}

BOOST_AUTO_TEST_CASE(hybrid_coinbase_payout_verification)
{
    using namespace Consensus::Hybrid;

    uint160 alice;
    alice.begin()[0] = 0x51;

    uint160 bob;
    bob.begin()[0] = 0x52;

    LedgerRewardAllocation allocation;
    allocation.valid = true;
    allocation.distributed = 32 * COIN;
    allocation.undistributed = 0;

    allocation.validators = {
        {alice.GetHex(), 1000 * COIN, 1000 * COIN, 16 * COIN},
        {bob.GetHex(), 1000 * COIN, 1000 * COIN, 16 * COIN}
    };

    const auto plan = BuildValidatorPaymentPlan(allocation);

    BOOST_REQUIRE(plan.valid);
    BOOST_REQUIRE_EQUAL(plan.payments.size(), 2U);

    CMutableTransaction coinbase;
    coinbase.vin.resize(1);
    coinbase.vin[0].prevout.SetNull();

    coinbase.vout.resize(3);
    coinbase.vout[0].nValue = 32 * COIN;
    coinbase.vout[0].scriptPubKey = CScript() << OP_TRUE;

    for (size_t i = 0; i < plan.payments.size(); ++i) {
        coinbase.vout[i + 1].nValue = plan.payments[i].amount;
        coinbase.vout[i + 1].scriptPubKey = plan.payments[i].script;
    }

    BOOST_CHECK(VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 0));

    // A missing validator output must fail.
    coinbase.vout.pop_back();
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 0));

    // Restore the second validator payment.
    coinbase.vout.resize(3);
    coinbase.vout[2].nValue = plan.payments[1].amount;
    coinbase.vout[2].scriptPubKey = plan.payments[1].script;

    // Incorrect reward amount must fail.
    coinbase.vout[2].nValue -= 1;
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 0));

    coinbase.vout[2].nValue += 1;

    // One output cannot satisfy two expected payments.
    ValidatorPaymentPlan duplicate = plan;
    duplicate.payments[1] = duplicate.payments[0];

    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), duplicate, 32 * COIN, 32 * COIN, 0));

    // Miner cannot claim more than the PoW budget.
    coinbase.vout[0].nValue += 1;
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 0));
    coinbase.vout[0].nValue -= 1;

    // Duplicate validator output must fail.
    coinbase.vout.push_back(coinbase.vout[1]);
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 0));
    coinbase.vout.pop_back();

    // Extra miner output cannot exceed the total PoW budget.
    coinbase.vout.push_back(coinbase.vout[0]);
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 0));
    coinbase.vout.pop_back();

    // A negative output must fail.
    coinbase.vout[0].nValue = -1;
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 0));
    coinbase.vout[0].nValue = 32 * COIN;

    // Invalid subsidy budgets must fail.
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 33 * COIN, 32 * COIN, 0));

    // A valid transaction fee may increase the miner reward.
    coinbase.vout[0].nValue += 1;
    BOOST_CHECK(VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 1));
    coinbase.vout[0].nValue -= 1;

    // A non-coinbase transaction must fail.
    coinbase.vin[0].prevout.n = 0;
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, 32 * COIN, 32 * COIN, 0));
}


BOOST_AUTO_TEST_CASE(hybrid_activation_coinbase_payouts)
{
    using namespace Consensus::Hybrid;

    const auto before = ProposedSubsidySplit(49999, 500000);
    const auto active = ProposedSubsidySplit(50000, 500000);

    BOOST_CHECK_EQUAL(before.pow, 64 * COIN);
    BOOST_CHECK_EQUAL(before.pos, 0);
    BOOST_REQUIRE_EQUAL(active.pow, 32 * COIN);
    BOOST_REQUIRE_EQUAL(active.pos, 32 * COIN);

    uint160 alice;
    alice.begin()[0] = 0x61;

    uint160 bob;
    bob.begin()[0] = 0x62;

    LedgerRewardAllocation allocation;
    allocation.valid = true;
    allocation.distributed = active.pos;
    allocation.undistributed = 0;
    allocation.validators = {
        {alice.GetHex(), 1000 * COIN, 1000 * COIN, 16 * COIN},
        {bob.GetHex(), 1000 * COIN, 1000 * COIN, 16 * COIN}
    };

    const auto plan = BuildValidatorPaymentPlan(allocation, active.pos);
    BOOST_REQUIRE(plan.valid);
    BOOST_REQUIRE_EQUAL(plan.payments.size(), 2U);

    CMutableTransaction coinbase;
    coinbase.vin.resize(1);
    coinbase.vin[0].prevout.SetNull();
    coinbase.vout.resize(3);

    coinbase.vout[0].nValue = active.pow;
    coinbase.vout[0].scriptPubKey = CScript() << OP_TRUE;

    for (size_t i = 0; i < plan.payments.size(); ++i) {
        coinbase.vout[i + 1].nValue = plan.payments[i].amount;
        coinbase.vout[i + 1].scriptPubKey = plan.payments[i].script;
    }

    BOOST_CHECK(VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, active.pow, active.pos, 0));

    // The miner cannot claim the validator subsidy.
    coinbase.vout[0].nValue += 1;
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, active.pow, active.pos, 0));
    coinbase.vout[0].nValue -= 1;

    // A validator cannot claim an extra satoshi.
    coinbase.vout[1].nValue += 1;
    BOOST_CHECK(!VerifyValidatorCoinbasePayments(
        CTransaction(coinbase), plan, active.pow, active.pos, 0));
}


BOOST_AUTO_TEST_CASE(hybrid_exit_authorization_security)
{
    using namespace Consensus::Hybrid;

    CKey owner;
    owner.MakeNewKey(true);

    CKey attacker;
    attacker.MakeNewKey(true);

    const CPubKey owner_pubkey = owner.GetPubKey();
    const CPubKey attacker_pubkey = attacker.GetPubKey();

    uint256 genesis;
    genesis.begin()[0] = 0x11;

    uint256 tx_hash;
    tx_hash.begin()[0] = 0x22;

    uint256 stake_txid;
    stake_txid.begin()[0] = 0x33;

    uint256 nonce;
    nonce.begin()[0] = 0x44;

    const StakeOutpoint stake{stake_txid, 0};
    const std::string validator = "validator-alice";
    constexpr uint32_t exit_height = 50100;

    const uint256 digest = ExitAuthorizationDigest(
        genesis, tx_hash, validator, stake, exit_height, nonce);

    std::vector<unsigned char> signature;
    BOOST_REQUIRE(owner.Sign(digest, signature));

    BOOST_CHECK(VerifyExitAuthorizationSignature(
        owner_pubkey, digest, signature));

    BOOST_CHECK(!VerifyExitAuthorizationSignature(
        attacker_pubkey, digest, signature));

    uint256 other_genesis = genesis;
    other_genesis.begin()[0] ^= 1;

    uint256 other_tx = tx_hash;
    other_tx.begin()[0] ^= 1;

    uint256 other_nonce = nonce;
    other_nonce.begin()[0] ^= 1;

    const StakeOutpoint other_stake{stake_txid, 1};

    BOOST_CHECK(!VerifyExitAuthorizationSignature(
        owner_pubkey,
        ExitAuthorizationDigest(
            other_genesis, tx_hash, validator, stake, exit_height, nonce),
        signature));

    BOOST_CHECK(!VerifyExitAuthorizationSignature(
        owner_pubkey,
        ExitAuthorizationDigest(
            genesis, other_tx, validator, stake, exit_height, nonce),
        signature));

    BOOST_CHECK(!VerifyExitAuthorizationSignature(
        owner_pubkey,
        ExitAuthorizationDigest(
            genesis, tx_hash, "validator-bob", stake, exit_height, nonce),
        signature));

    BOOST_CHECK(!VerifyExitAuthorizationSignature(
        owner_pubkey,
        ExitAuthorizationDigest(
            genesis, tx_hash, validator, other_stake, exit_height, nonce),
        signature));

    BOOST_CHECK(!VerifyExitAuthorizationSignature(
        owner_pubkey,
        ExitAuthorizationDigest(
            genesis, tx_hash, validator, stake, exit_height + 1, nonce),
        signature));

    BOOST_CHECK(!VerifyExitAuthorizationSignature(
        owner_pubkey,
        ExitAuthorizationDigest(
            genesis, tx_hash, validator, stake, exit_height, other_nonce),
        signature));
}

BOOST_AUTO_TEST_CASE(hybrid_validator_payment_security)
{
    using namespace Consensus::Hybrid;

    uint160 alice;
    alice.begin()[0] = 0x31;

    uint160 bob;
    bob.begin()[0] = 0x32;

    LedgerRewardAllocation allocation;
    allocation.valid = true;
    allocation.distributed = 32 * COIN;
    allocation.undistributed = 0;

    allocation.validators = {
        {alice.GetHex(), 1000 * COIN, 1000 * COIN, 16 * COIN},
        {bob.GetHex(), 1000 * COIN, 1000 * COIN, 16 * COIN}
    };

    BOOST_CHECK(BuildValidatorPaymentPlan(allocation).valid);

    // Duplicate validator identities must be rejected.
    allocation.validators[1].validator = alice.GetHex();
    BOOST_CHECK(!BuildValidatorPaymentPlan(allocation).valid);

    allocation.validators[1].validator = bob.GetHex();

    // Distributed rewards cannot exceed the PoS budget.
    allocation.distributed = 33 * COIN;
    BOOST_CHECK(!BuildValidatorPaymentPlan(allocation).valid);

    allocation.distributed = 32 * COIN;

    // Distributed plus undistributed cannot exceed the budget.
    allocation.undistributed = COIN;
    BOOST_CHECK(!BuildValidatorPaymentPlan(allocation).valid);

    allocation.undistributed = 0;

    // Negative undistributed amounts are invalid.
    allocation.undistributed = -1;
    BOOST_CHECK(!BuildValidatorPaymentPlan(allocation).valid);

    allocation.undistributed = 0;

    // Negative validator rewards must be rejected.
    allocation.validators[0].reward = -1;
    BOOST_CHECK(!BuildValidatorPaymentPlan(allocation).valid);

    allocation.validators[0].reward = 16 * COIN;

    BOOST_CHECK(BuildValidatorPaymentPlan(allocation).valid);
}

BOOST_AUTO_TEST_CASE(hybrid_validator_reward_payments)
{
    using namespace Consensus::Hybrid;

    uint160 alice;
    alice.begin()[0] = 0x11;

    uint160 bob;
    bob.begin()[0] = 0x22;

    LedgerRewardAllocation allocation;
    allocation.valid = true;
    allocation.distributed = 32 * COIN;
    allocation.undistributed = 0;

    allocation.validators = {
        {alice.GetHex(), 1000 * COIN, 1000 * COIN, 8 * COIN},
        {bob.GetHex(), 3000 * COIN, 3000 * COIN, 24 * COIN}
    };

    const auto plan = BuildValidatorPaymentPlan(allocation);

    BOOST_REQUIRE(plan.valid);
    BOOST_REQUIRE_EQUAL(plan.payments.size(), 2U);
    BOOST_CHECK_EQUAL(plan.payments[0].amount, 8 * COIN);
    BOOST_CHECK_EQUAL(plan.payments[1].amount, 24 * COIN);
    BOOST_CHECK_EQUAL(plan.distributed, 32 * COIN);

    CScript alice_script;
    BOOST_REQUIRE(ValidatorPayoutScript(alice.GetHex(), alice_script));
    BOOST_CHECK(plan.payments[0].script == alice_script);

    allocation.validators[1].validator = "Bob";
    BOOST_CHECK(!BuildValidatorPaymentPlan(allocation).valid);

    allocation.validators[1].validator = bob.GetHex();
    allocation.validators[1].reward = 0;
    allocation.distributed = 8 * COIN;
    allocation.undistributed = 24 * COIN;

    const auto zero = BuildValidatorPaymentPlan(allocation);
    BOOST_REQUIRE(zero.valid);
    BOOST_REQUIRE_EQUAL(zero.payments.size(), 1U);

    allocation.distributed = 32 * COIN;
    BOOST_CHECK(!BuildValidatorPaymentPlan(allocation).valid);

    allocation.valid = false;
    BOOST_CHECK(!BuildValidatorPaymentPlan(allocation).valid);
}

BOOST_AUTO_TEST_CASE(hybrid_proportional_staking_rewards)
{
    using namespace Consensus::Hybrid;

    const auto none = AllocateRewards({});
    BOOST_REQUIRE(none.valid);
    BOOST_CHECK_EQUAL(none.distributed, 0);
    BOOST_CHECK_EQUAL(none.undistributed, 32 * COIN);

    const auto equal = AllocateRewards({1000 * COIN, 1000 * COIN});
    BOOST_REQUIRE(equal.valid);
    BOOST_REQUIRE_EQUAL(equal.entries.size(), 2U);
    BOOST_CHECK_EQUAL(equal.entries[0].reward, 16 * COIN);
    BOOST_CHECK_EQUAL(equal.entries[1].reward, 16 * COIN);

    const auto weighted = AllocateRewards({1000 * COIN, 3000 * COIN});
    BOOST_REQUIRE(weighted.valid);
    BOOST_REQUIRE_EQUAL(weighted.entries.size(), 2U);
    BOOST_CHECK_EQUAL(weighted.entries[0].reward, 8 * COIN);
    BOOST_CHECK_EQUAL(weighted.entries[1].reward, 24 * COIN);

    const auto minimum = AllocateRewards({999 * COIN, 1000 * COIN});
    BOOST_REQUIRE(minimum.valid);
    BOOST_REQUIRE_EQUAL(minimum.entries.size(), 2U);
    BOOST_CHECK_EQUAL(minimum.entries[0].reward, 0);
    BOOST_CHECK_EQUAL(minimum.entries[1].reward, 32 * COIN);

    const auto capped = AllocateRewards({800000 * COIN, 250000 * COIN});
    BOOST_REQUIRE(capped.valid);
    BOOST_REQUIRE_EQUAL(capped.entries.size(), 2U);
    BOOST_CHECK_EQUAL(capped.entries[0].effective_stake, 250000 * COIN);
    BOOST_CHECK_EQUAL(capped.entries[0].reward, 16 * COIN);
    BOOST_CHECK_EQUAL(capped.entries[1].reward, 16 * COIN);

    const auto rounded = AllocateRewards({1000 * COIN, 1000 * COIN}, 1);
    BOOST_REQUIRE(rounded.valid);
    BOOST_CHECK_EQUAL(rounded.distributed, 0);
    BOOST_CHECK_EQUAL(rounded.undistributed, 1);

    BOOST_CHECK(!AllocateRewards({-1}).valid);
    BOOST_CHECK(!AllocateRewards({MAX_MONEY + 1}).valid);
    BOOST_CHECK(!AllocateRewards({1000 * COIN}, -1).valid);
    BOOST_CHECK(!AllocateRewards({1000 * COIN}, TOTAL_SUBSIDY + 1).valid);
}

BOOST_AUTO_TEST_CASE(hybrid_three_validator_rounding)
{
    using namespace Consensus::Hybrid;

    const auto allocation = AllocateRewards(
        {1000 * COIN, 1000 * COIN, 1000 * COIN},
        32 * COIN);

    BOOST_REQUIRE(allocation.valid);
    BOOST_REQUIRE_EQUAL(allocation.entries.size(), 3U);

    for (const auto& entry : allocation.entries) {
        BOOST_CHECK_EQUAL(entry.reward, 1066666666);
    }

    BOOST_CHECK_EQUAL(allocation.distributed, 3199999998);
    BOOST_CHECK_EQUAL(allocation.undistributed, 2);
    BOOST_CHECK_EQUAL(
        allocation.distributed + allocation.undistributed,
        32 * COIN);
}

BOOST_AUTO_TEST_CASE(hybrid_withdraw_structure_preflight)
{
    using namespace Consensus::Hybrid;
    HeightStakeLedger ledger;
    uint160 validator;
    validator.begin()[0] = 0x61;
    const std::string id = validator.GetHex();
    uint256 txid;
    txid.begin()[0] = 0x62;
    const StakeOutpoint stake{txid, 2};
    uint256 parent;
    uint256 block;
    block.begin()[0] = 1;
    HeightBlockUndo undo;
    BOOST_REQUIRE(ledger.Apply(parent, block, 100,
        {{StakeEventType::BOND, id, stake, 1000 * COIN}}, undo));
    parent = block;
    for (uint32_t height = 101; height <= 200; ++height) {
        block.SetNull();
        block.begin()[0] = 2;
        block.begin()[1] = static_cast<unsigned char>(height);
        BOOST_REQUIRE(ledger.Apply(parent, block, height, {}, undo));
        parent = block;
    }
    block.SetNull();
    block.begin()[0] = 3;
    BOOST_REQUIRE(ledger.Apply(parent, block, 201,
        {{StakeEventType::EXIT, id, stake}}, undo));

    StakeEnvelope envelope;
    envelope.intent = StakeIntent::WITHDRAW;
    envelope.outpoint = stake;
    envelope.validator_id = validator;
    CMutableTransaction tx;
    tx.vin.emplace_back(COutPoint{Txid::FromUint256(txid), stake.vout});
    tx.vout.emplace_back(0, EncodeStakeEnvelope(envelope));
    BOOST_CHECK(!PreflightWithdrawalStructure(CTransaction(tx), ledger, 344));
    BOOST_CHECK(PreflightWithdrawalStructure(CTransaction(tx), ledger, 345));
    tx.vin.emplace_back(COutPoint{Txid::FromUint256(txid), stake.vout});
    BOOST_CHECK(!PreflightWithdrawalStructure(CTransaction(tx), ledger, 345));
    tx.vin.pop_back();
    tx.vin[0].prevout.n = 1;
    BOOST_CHECK(!PreflightWithdrawalStructure(CTransaction(tx), ledger, 345));
    tx.vin[0].prevout.n = stake.vout;
    envelope.intent = StakeIntent::EXIT;
    tx.vout[0].scriptPubKey = EncodeStakeEnvelope(envelope);
    BOOST_CHECK(!PreflightWithdrawalStructure(CTransaction(tx), ledger, 345));
}


BOOST_AUTO_TEST_CASE(hybrid_height_ledger_committed_amount)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    uint256 txid;
    txid.begin()[0] = 0x71;
    const StakeOutpoint stake{txid, 0};

    uint256 block;
    block.begin()[0] = 0x72;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 100,
        {{StakeEventType::BOND, "Alice", stake, 800000 * COIN}},
        undo));

    const auto& records = ledger.Records();
    const auto it = records.find("Alice");

    BOOST_REQUIRE(it != records.end());
    BOOST_CHECK_EQUAL(it->second.committed, 800000 * COIN);
    BOOST_CHECK_EQUAL(EffectiveStake(it->second.committed), 250000 * COIN);

    BOOST_REQUIRE(ledger.Disconnect(undo));
    BOOST_CHECK(ledger.Records().empty());
}


BOOST_AUTO_TEST_CASE(hybrid_height_ledger_stake_boundaries)
{
    using namespace Consensus::Hybrid;

    const CAmount amounts[] = {
        0,
        999 * COIN,
        1000 * COIN,
        250000 * COIN,
        800000 * COIN,
        MAX_MONEY + 1
    };

    const bool accepted[] = {
        false, false, true, true, true, false
    };

    for (size_t i = 0; i < 6; ++i) {
        HeightStakeLedger ledger;

        uint256 txid;
        txid.begin()[0] = static_cast<unsigned char>(i + 1);

        const StakeOutpoint stake{txid, 0};

        uint256 block;
        block.begin()[0] = static_cast<unsigned char>(i + 20);

        HeightBlockUndo undo;

        const bool result = ledger.Apply(
            uint256{}, block, 100,
            {{StakeEventType::BOND, "Alice", stake, amounts[i]}},
            undo);

        BOOST_CHECK_EQUAL(result, accepted[i]);

        if (accepted[i]) {
            BOOST_CHECK(ledger.IsLocked(stake));
            BOOST_CHECK_EQUAL(
                ledger.Records().at("Alice").committed,
                amounts[i]);
            BOOST_CHECK_EQUAL(
                EffectiveStake(amounts[i]),
                amounts[i] > MAXIMUM_EFFECTIVE_STAKE
                    ? MAXIMUM_EFFECTIVE_STAKE
                    : amounts[i]);
        } else {
            BOOST_CHECK(ledger.Records().empty());
            BOOST_CHECK(ledger.Tip().IsNull());
            BOOST_CHECK(!ledger.IsLocked(stake));
        }
    }
}


BOOST_AUTO_TEST_CASE(hybrid_ledger_halving_rewards)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    uint256 alice_tx;
    alice_tx.begin()[0] = 0xD1;

    uint256 bob_tx;
    bob_tx.begin()[0] = 0xD2;

    uint256 block;
    block.begin()[0] = 0xD3;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 100,
        {
            {StakeEventType::BOND, "Alice", {alice_tx, 0}, 1000 * COIN},
            {StakeEventType::BOND, "Bob", {bob_tx, 0}, 1000 * COIN}
        },
        undo));

    uint256 parent = block;

    for (uint32_t height = 101; height <= 200; ++height) {
        block.SetNull();
        block.begin()[0] = 0xD4;
        block.begin()[1] = static_cast<unsigned char>(height);

        BOOST_REQUIRE(ledger.Apply(
            parent, block, height, {}, undo));

        parent = block;
    }

    for (const int height : {50000, 500000, 1000000}) {
        const auto split = ProposedSubsidySplit(height, 500000);
        const auto rewards = AllocateLedgerRewards(ledger, split.pos);

        BOOST_REQUIRE(rewards.valid);
        BOOST_REQUIRE_EQUAL(rewards.validators.size(), 2U);

        BOOST_CHECK_EQUAL(rewards.validators[0].reward, split.pos / 2);
        BOOST_CHECK_EQUAL(rewards.validators[1].reward, split.pos / 2);

        BOOST_CHECK_EQUAL(rewards.distributed, split.pos);
        BOOST_CHECK_EQUAL(rewards.undistributed, 0);
    }
}


BOOST_AUTO_TEST_CASE(hybrid_regtest_activation_override)
{
    using namespace Consensus::Hybrid;

    constexpr int regtest_halving = 150;
    constexpr int regtest_activation = 100;

    const auto before = ProposedSubsidySplit(99, regtest_halving, regtest_activation);
    BOOST_CHECK_EQUAL(before.pow, 64 * COIN);
    BOOST_CHECK_EQUAL(before.pos, 0);
    BOOST_CHECK_EQUAL(before.total, 64 * COIN);

    const auto active = ProposedSubsidySplit(100, regtest_halving, regtest_activation);
    BOOST_CHECK_EQUAL(active.pow, 32 * COIN);
    BOOST_CHECK_EQUAL(active.pos, 32 * COIN);
    BOOST_CHECK_EQUAL(active.total, 64 * COIN);

    const auto halved = ProposedSubsidySplit(150, regtest_halving, regtest_activation);
    BOOST_CHECK_EQUAL(halved.pow, 16 * COIN);
    BOOST_CHECK_EQUAL(halved.pos, 16 * COIN);
    BOOST_CHECK_EQUAL(halved.total, 32 * COIN);

    const auto mainnet_default = ProposedSubsidySplit(100, 500000);
    BOOST_CHECK_EQUAL(mainnet_default.pow, 64 * COIN);
    BOOST_CHECK_EQUAL(mainnet_default.pos, 0);
    BOOST_CHECK_EQUAL(mainnet_default.total, 64 * COIN);
}

BOOST_AUTO_TEST_CASE(hybrid_ledger_reward_eligibility)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    uint256 txid;
    txid.begin()[0] = 0x91;
    const StakeOutpoint stake{txid, 0};

    uint256 block;
    block.begin()[0] = 0x92;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 100,
        {{StakeEventType::BOND, "Alice", stake, 1000 * COIN}},
        undo));

    const auto pending = AllocateLedgerRewards(ledger);
    BOOST_REQUIRE(pending.valid);
    BOOST_CHECK(pending.validators.empty());
    BOOST_CHECK_EQUAL(pending.distributed, 0);

    uint256 parent = block;

    for (uint32_t height = 101; height <= 200; ++height) {
        block.SetNull();
        block.begin()[0] = 0x93;
        block.begin()[1] = static_cast<unsigned char>(height);

        BOOST_REQUIRE(ledger.Apply(
            parent, block, height, {}, undo));

        parent = block;
    }

    const auto bonded = AllocateLedgerRewards(ledger);
    BOOST_REQUIRE(bonded.valid);
    BOOST_REQUIRE_EQUAL(bonded.validators.size(), 1U);
    BOOST_CHECK_EQUAL(bonded.validators[0].reward, POS_SUBSIDY);
    BOOST_CHECK_EQUAL(bonded.distributed, POS_SUBSIDY);

    block.SetNull();
    block.begin()[0] = 0x94;

    BOOST_REQUIRE(ledger.Apply(
        parent, block, 201,
        {{StakeEventType::EXIT, "Alice", stake}},
        undo));

    const auto exiting = AllocateLedgerRewards(ledger);
    BOOST_REQUIRE(exiting.valid);
    BOOST_CHECK(exiting.validators.empty());
    BOOST_CHECK_EQUAL(exiting.distributed, 0);
}


BOOST_AUTO_TEST_CASE(hybrid_ledger_multiple_validator_rewards)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    uint256 alice_tx;
    alice_tx.begin()[0] = 0xA1;

    uint256 bob_tx;
    bob_tx.begin()[0] = 0xA2;

    uint256 whale_tx;
    whale_tx.begin()[0] = 0xA3;

    uint256 block;
    block.begin()[0] = 0xB1;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 100,
        {
            {StakeEventType::BOND, "Alice", {alice_tx, 0}, 1000 * COIN},
            {StakeEventType::BOND, "Bob", {bob_tx, 0}, 3000 * COIN},
            {StakeEventType::BOND, "Whale", {whale_tx, 0}, 800000 * COIN}
        },
        undo));

    const auto pending = AllocateLedgerRewards(ledger);
    BOOST_REQUIRE(pending.valid);
    BOOST_CHECK(pending.validators.empty());
    BOOST_CHECK_EQUAL(pending.undistributed, POS_SUBSIDY);

    uint256 parent = block;

    for (uint32_t height = 101; height <= 200; ++height) {
        block.SetNull();
        block.begin()[0] = 0xB2;
        block.begin()[1] = static_cast<unsigned char>(height);

        BOOST_REQUIRE(ledger.Apply(
            parent, block, height, {}, undo));

        parent = block;
    }

    const auto rewards = AllocateLedgerRewards(ledger);

    BOOST_REQUIRE(rewards.valid);
    BOOST_REQUIRE_EQUAL(rewards.validators.size(), 3U);

    BOOST_CHECK_EQUAL(rewards.validators[0].validator, "Alice");
    BOOST_CHECK_EQUAL(rewards.validators[1].validator, "Bob");
    BOOST_CHECK_EQUAL(rewards.validators[2].validator, "Whale");

    BOOST_CHECK_EQUAL(rewards.validators[0].effective, 1000 * COIN);
    BOOST_CHECK_EQUAL(rewards.validators[1].effective, 3000 * COIN);
    BOOST_CHECK_EQUAL(rewards.validators[2].effective, 250000 * COIN);

    BOOST_CHECK_EQUAL(rewards.validators[2].committed, 800000 * COIN);

    BOOST_CHECK_EQUAL(
        rewards.distributed + rewards.undistributed,
        POS_SUBSIDY);

    BOOST_CHECK(rewards.validators[2].reward >
                rewards.validators[1].reward);

    BOOST_CHECK(rewards.validators[1].reward >
                rewards.validators[0].reward);

    BOOST_CHECK(rewards.distributed <= POS_SUBSIDY);
}


BOOST_AUTO_TEST_CASE(hybrid_ledger_reward_redistribution_after_exit)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    uint256 alice_tx;
    alice_tx.begin()[0] = 0xC1;

    uint256 bob_tx;
    bob_tx.begin()[0] = 0xC2;

    const StakeOutpoint alice{alice_tx, 0};
    const StakeOutpoint bob{bob_tx, 0};

    uint256 block;
    block.begin()[0] = 0xC3;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 100,
        {
            {StakeEventType::BOND, "Alice", alice, 1000 * COIN},
            {StakeEventType::BOND, "Bob", bob, 3000 * COIN}
        },
        undo));

    uint256 parent = block;

    for (uint32_t height = 101; height <= 200; ++height) {
        block.SetNull();
        block.begin()[0] = 0xC4;
        block.begin()[1] = static_cast<unsigned char>(height);

        BOOST_REQUIRE(ledger.Apply(
            parent, block, height, {}, undo));

        parent = block;
    }

    const auto before = AllocateLedgerRewards(ledger);

    BOOST_REQUIRE(before.valid);
    BOOST_REQUIRE_EQUAL(before.validators.size(), 2U);

    BOOST_CHECK_EQUAL(before.validators[0].validator, "Alice");
    BOOST_CHECK_EQUAL(before.validators[1].validator, "Bob");

    BOOST_CHECK_EQUAL(before.validators[0].reward, 8 * COIN);
    BOOST_CHECK_EQUAL(before.validators[1].reward, 24 * COIN);
    BOOST_CHECK_EQUAL(before.distributed, POS_SUBSIDY);
    BOOST_CHECK_EQUAL(before.undistributed, 0);

    block.SetNull();
    block.begin()[0] = 0xC5;

    BOOST_REQUIRE(ledger.Apply(
        parent, block, 201,
        {{StakeEventType::EXIT, "Bob", bob}},
        undo));

    const auto after = AllocateLedgerRewards(ledger);

    BOOST_REQUIRE(after.valid);
    BOOST_REQUIRE_EQUAL(after.validators.size(), 1U);

    BOOST_CHECK_EQUAL(after.validators[0].validator, "Alice");
    BOOST_CHECK_EQUAL(after.validators[0].reward, POS_SUBSIDY);
    BOOST_CHECK_EQUAL(after.distributed, POS_SUBSIDY);
    BOOST_CHECK_EQUAL(after.undistributed, 0);
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_undo_roundtrip)
{
    Consensus::Hybrid::HybridStakeDB db({
        .path = "hybrid-stake-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    uint256 block;
    block.SetHex("1234");

    Consensus::Hybrid::HeightBlockUndo original;
    original.block = block;
    original.previous_height = 100;
    original.previous_initialized = true;

    BOOST_CHECK(db.WriteUndo(block, original));

    Consensus::Hybrid::HeightBlockUndo restored;
    BOOST_CHECK(db.ReadUndo(block, restored));

    BOOST_CHECK(restored.block == original.block);
    BOOST_CHECK_EQUAL(restored.previous_height, 100U);
    BOOST_CHECK(restored.previous_initialized);

    BOOST_CHECK(db.EraseUndo(block));
    BOOST_CHECK(!db.ReadUndo(block, restored));
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_invalid_undo)
{
    Consensus::Hybrid::HybridStakeDB db({
        .path = "hybrid-stake-invalid-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    uint256 block;
    block.SetHex("1234");

    uint256 different_block;
    different_block.SetHex("5678");

    Consensus::Hybrid::HeightBlockUndo undo;
    undo.block = block;

    BOOST_CHECK(!db.WriteUndo(uint256{}, undo));
    BOOST_CHECK(!db.WriteUndo(different_block, undo));

    Consensus::Hybrid::HeightBlockUndo restored;
    BOOST_CHECK(!db.ReadUndo(block, restored));
    BOOST_CHECK(!db.ReadUndo(different_block, restored));

    BOOST_CHECK(db.WriteUndo(block, undo));
    BOOST_CHECK(db.ReadUndo(block, restored));
    BOOST_CHECK(restored.block == block);

    BOOST_CHECK(db.EraseUndo(block));
    BOOST_CHECK(!db.ReadUndo(block, restored));
}

BOOST_AUTO_TEST_SUITE_END()


BOOST_AUTO_TEST_CASE(hybrid_height_stake_snapshot_serialization)
{
    Consensus::Hybrid::HeightStakeSnapshot original;

    original.tip.SetHex("1234");
    original.height = 50000;
    original.initialized = true;

    Consensus::Hybrid::StakeOutpoint outpoint;
    outpoint.txid.SetHex("5678");
    outpoint.vout = 2;

    Consensus::Hybrid::HeightBond bond;
    bond.outpoint = outpoint;
    bond.phase = Consensus::Hybrid::BondPhase::BONDED;
    bond.eligible_height = 49900;
    bond.withdraw_height = 0;
    bond.committed = 1000 * COIN;

    original.bonds.emplace("validator-test", bond);
    original.claims.insert(outpoint);

    DataStream stream{};
    stream << original;

    Consensus::Hybrid::HeightStakeSnapshot restored;
    stream >> restored;

    BOOST_CHECK(restored.tip == original.tip);
    BOOST_CHECK_EQUAL(restored.height, original.height);
    BOOST_CHECK(restored.initialized);
    BOOST_CHECK_EQUAL(restored.bonds.size(), 1U);
    BOOST_CHECK_EQUAL(restored.claims.size(), 1U);

    const auto& recovered = restored.bonds.at("validator-test");

    BOOST_CHECK(recovered.outpoint == outpoint);
    BOOST_CHECK(recovered.phase == Consensus::Hybrid::BondPhase::BONDED);
    BOOST_CHECK_EQUAL(recovered.eligible_height, 49900U);
    BOOST_CHECK_EQUAL(recovered.committed, 1000 * COIN);
    BOOST_CHECK(restored.claims.count(outpoint) == 1);
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_snapshot_roundtrip)
{
    using namespace Consensus::Hybrid;

    HybridStakeDB db({
        .path = "hybrid-snapshot-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    HeightStakeSnapshot original;
    original.tip.SetHex("1234");
    original.height = 50000;
    original.initialized = true;

    StakeOutpoint outpoint;
    outpoint.txid.SetHex("5678");
    outpoint.vout = 2;

    HeightBond bond;
    bond.outpoint = outpoint;
    bond.phase = BondPhase::BONDED;
    bond.eligible_height = 49900;
    bond.committed = 1000 * COIN;

    original.bonds.emplace("validator-test", bond);
    original.claims.insert(outpoint);

    HeightStakeSnapshot restored;

    BOOST_CHECK(!db.ReadSnapshot(restored));
    BOOST_REQUIRE(db.WriteSnapshot(original));
    BOOST_REQUIRE(db.ReadSnapshot(restored));

    BOOST_CHECK(restored.tip == original.tip);
    BOOST_CHECK_EQUAL(restored.height, 50000U);
    BOOST_CHECK(restored.initialized);
    BOOST_REQUIRE_EQUAL(restored.bonds.size(), 1U);
    BOOST_CHECK_EQUAL(restored.claims.size(), 1U);

    const auto& recovered = restored.bonds.at("validator-test");

    BOOST_CHECK(recovered.outpoint == outpoint);
    BOOST_CHECK(recovered.phase == BondPhase::BONDED);
    BOOST_CHECK_EQUAL(recovered.committed, 1000 * COIN);
    BOOST_CHECK_EQUAL(recovered.eligible_height, 49900U);
    BOOST_CHECK_EQUAL(recovered.withdraw_height, 0U);
    BOOST_CHECK_EQUAL(restored.claims.count(outpoint), 1U);

    BOOST_CHECK(db.EraseSnapshot());
    BOOST_CHECK(!db.ReadSnapshot(restored));
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_invalid_snapshot)
{
    using namespace Consensus::Hybrid;

    HybridStakeDB db({
        .path = "hybrid-invalid-snapshot-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    HeightStakeSnapshot invalid;
    HeightStakeSnapshot restored;

    BOOST_CHECK(!db.WriteSnapshot(invalid));
    BOOST_CHECK(!db.ReadSnapshot(restored));

    invalid.initialized = true;
    BOOST_CHECK(!db.WriteSnapshot(invalid));

    invalid.tip.SetHex("1234");
    invalid.initialized = false;
    BOOST_CHECK(!db.WriteSnapshot(invalid));

    HeightStakeSnapshot valid;
    valid.tip.SetHex("5678");
    valid.height = 50000;
    valid.initialized = true;

    BOOST_REQUIRE(db.WriteSnapshot(valid));

    BOOST_CHECK(!db.WriteSnapshot(invalid));

    invalid.initialized = true;
    invalid.tip.SetNull();

    BOOST_CHECK(!db.WriteSnapshot(invalid));

    BOOST_REQUIRE(db.ReadSnapshot(restored));
    BOOST_CHECK(restored.tip == valid.tip);
    BOOST_CHECK_EQUAL(restored.height, 50000U);
    BOOST_CHECK(restored.initialized);

    BOOST_CHECK(db.EraseSnapshot());
    BOOST_CHECK(!db.ReadSnapshot(restored));
}


BOOST_AUTO_TEST_CASE(hybrid_height_ledger_snapshot_export)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    const auto initial = ledger.Snapshot();

    BOOST_CHECK(initial.tip.IsNull());
    BOOST_CHECK_EQUAL(initial.height, 0U);
    BOOST_CHECK(!initial.initialized);
    BOOST_CHECK(initial.bonds.empty());
    BOOST_CHECK(initial.claims.empty());

    uint256 block;
    block.SetHex("1234");

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(uint256{}, block, 50000, {}, undo));

    const auto active = ledger.Snapshot();

    BOOST_CHECK(active.tip == block);
    BOOST_CHECK_EQUAL(active.height, 50000U);
    BOOST_CHECK(active.initialized);
    BOOST_CHECK(active.bonds.empty());
    BOOST_CHECK(active.claims.empty());

    BOOST_REQUIRE(ledger.Disconnect(undo));

    const auto restored = ledger.Snapshot();

    BOOST_CHECK(restored.tip.IsNull());
    BOOST_CHECK_EQUAL(restored.height, 0U);
    BOOST_CHECK(!restored.initialized);
    BOOST_CHECK(restored.bonds.empty());
    BOOST_CHECK(restored.claims.empty());
}


BOOST_AUTO_TEST_CASE(hybrid_height_ledger_snapshot_bonded)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    uint256 block;
    block.SetHex("1234");

    StakeOutpoint outpoint;
    outpoint.txid.SetHex("5678");
    outpoint.vout = 1;

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "snapshot-validator";
    event.outpoint = outpoint;
    event.committed = 1000 * COIN;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {event}, undo));

    const auto snapshot = ledger.Snapshot();

    BOOST_CHECK(snapshot.initialized);
    BOOST_CHECK(snapshot.tip == block);
    BOOST_CHECK_EQUAL(snapshot.height, 50000U);
    BOOST_REQUIRE_EQUAL(snapshot.bonds.size(), 1U);
    BOOST_CHECK_EQUAL(snapshot.claims.size(), 1U);

    const auto& bond =
        snapshot.bonds.at("snapshot-validator");

    BOOST_CHECK(bond.outpoint == outpoint);
    BOOST_CHECK_EQUAL(bond.committed, 1000 * COIN);
    BOOST_CHECK_EQUAL(bond.eligible_height,
        50000U + PROPOSED_MIN_CONFIRMATIONS);
    BOOST_CHECK_EQUAL(bond.withdraw_height, 0U);
    BOOST_CHECK_EQUAL(snapshot.claims.count(outpoint), 1U);
    BOOST_CHECK(ledger.IsLocked(outpoint));

    BOOST_REQUIRE(ledger.Disconnect(undo));

    BOOST_CHECK(ledger.Snapshot().bonds.empty());
    BOOST_CHECK(ledger.Snapshot().claims.empty());
    BOOST_CHECK(!ledger.IsLocked(outpoint));
}


BOOST_AUTO_TEST_CASE(hybrid_height_snapshot_restore)
{
    using namespace Consensus::Hybrid;

    HeightStakeSnapshot original;
    original.tip.SetHex("1234");
    original.height = 50000;
    original.initialized = true;

    StakeOutpoint outpoint;
    outpoint.txid.SetHex("5678");
    outpoint.vout = 2;

    HeightBond bond;
    bond.outpoint = outpoint;
    bond.phase = BondPhase::BONDED;
    bond.eligible_height = 49900;
    bond.withdraw_height = 0;
    bond.committed = 1000 * COIN;

    original.bonds.emplace("validator-test", bond);
    original.claims.insert(outpoint);

    HeightStakeLedger ledger;

    BOOST_REQUIRE(ledger.Restore(original));
    BOOST_CHECK(ledger.Tip() == original.tip);
    BOOST_CHECK(ledger.IsLocked(outpoint));
    BOOST_CHECK(ledger.IsBonded("validator-test"));
    BOOST_CHECK(!ledger.CanWithdraw("validator-test", 50000));

    const auto restored = ledger.Snapshot();

    BOOST_CHECK(restored.initialized);
    BOOST_CHECK(restored.tip == original.tip);
    BOOST_CHECK_EQUAL(restored.height, 50000U);
    BOOST_REQUIRE_EQUAL(restored.bonds.size(), 1U);
    BOOST_CHECK(restored.claims == original.claims);

    const auto& recovered = restored.bonds.at("validator-test");

    BOOST_CHECK(recovered.outpoint == outpoint);
    BOOST_CHECK(recovered.phase == BondPhase::BONDED);
    BOOST_CHECK_EQUAL(recovered.committed, 1000 * COIN);
    BOOST_CHECK_EQUAL(recovered.eligible_height, 49900U);
    BOOST_CHECK_EQUAL(recovered.withdraw_height, 0U);

    uint256 next_block;
    next_block.SetHex("9999");

    HeightBlockUndo undo;

    BOOST_CHECK(!ledger.Apply(original.tip, next_block,
                             50002, {}, undo));

    BOOST_REQUIRE(ledger.Apply(original.tip, next_block,
                              50001, {}, undo));

    BOOST_CHECK_EQUAL(ledger.Snapshot().height, 50001U);
    BOOST_CHECK(ledger.Tip() == next_block);
    BOOST_CHECK(ledger.IsLocked(outpoint));

    BOOST_REQUIRE(ledger.Disconnect(undo));
    BOOST_CHECK(ledger.Tip() == original.tip);
    BOOST_CHECK_EQUAL(ledger.Snapshot().height, 50000U);
    BOOST_CHECK(ledger.IsBonded("validator-test"));
}


BOOST_AUTO_TEST_CASE(hybrid_height_snapshot_restore_atomicity)
{
    using namespace Consensus::Hybrid;

    HeightStakeSnapshot valid;
    valid.tip.SetHex("1234");
    valid.height = 50000;
    valid.initialized = true;

    StakeOutpoint outpoint;
    outpoint.txid.SetHex("5678");
    outpoint.vout = 2;

    HeightBond bond;
    bond.outpoint = outpoint;
    bond.phase = BondPhase::BONDED;
    bond.eligible_height = 49900;
    bond.committed = 1000 * COIN;

    valid.bonds.emplace("validator-test", bond);
    valid.claims.insert(outpoint);

    HeightStakeLedger ledger;
    BOOST_REQUIRE(ledger.Restore(valid));

    DataStream baseline{};
    baseline << ledger.Snapshot();

    auto reject = [&](const HeightStakeSnapshot& invalid) {
        BOOST_CHECK(!ledger.Restore(invalid));

        DataStream current{};
        current << ledger.Snapshot();

        BOOST_CHECK_EQUAL_COLLECTIONS(
            baseline.begin(), baseline.end(),
            current.begin(), current.end());

        BOOST_CHECK(ledger.IsLocked(outpoint));
        BOOST_CHECK(ledger.IsBonded("validator-test"));
    };

    auto invalid = valid;
    invalid.initialized = false;
    reject(invalid);

    invalid = valid;
    invalid.tip.SetNull();
    reject(invalid);

    invalid = valid;
    invalid.claims.clear();
    reject(invalid);

    invalid = valid;
    invalid.bonds.at("validator-test").committed = 999 * COIN;
    reject(invalid);

    invalid = valid;
    invalid.bonds.emplace("duplicate-validator", bond);
    reject(invalid);

    invalid = valid;
    invalid.bonds.at("validator-test").eligible_height = 50001;
    reject(invalid);

    invalid = valid;
    invalid.bonds.at("validator-test").withdraw_height = 50144;
    reject(invalid);

    invalid = valid;
    invalid.bonds.at("validator-test").phase =
        static_cast<BondPhase>(255);
    reject(invalid);

    invalid = valid;
    invalid.bonds.at("validator-test").outpoint.txid.SetNull();
    reject(invalid);

    invalid = valid;
    invalid.bonds.clear();
    invalid.bonds.emplace("", bond);
    reject(invalid);
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_collateral_security)
{
    using namespace Consensus::Hybrid;

    HybridStakeDB db({
        .path = "hybrid-collateral-security-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    HeightStakeSnapshot valid;
    valid.tip.SetHex("1234");
    valid.height = 50000;
    valid.initialized = true;

    StakeOutpoint outpoint;
    outpoint.txid.SetHex("5678");
    outpoint.vout = 2;

    HeightBond bond;
    bond.outpoint = outpoint;
    bond.phase = BondPhase::BONDED;
    bond.eligible_height = 49900;
    bond.committed = 1000 * COIN;

    valid.bonds.emplace("validator-test", bond);
    valid.claims.insert(outpoint);

    BOOST_REQUIRE(db.WriteSnapshot(valid));

    // Reject missing collateral.
    auto invalid = valid;
    invalid.claims.clear();
    BOOST_CHECK(!db.WriteSnapshot(invalid));

    // Reject insufficient stake.
    invalid = valid;
    invalid.bonds.at("validator-test").committed = 999 * COIN;
    BOOST_CHECK(!db.WriteSnapshot(invalid));

    // Reject duplicate collateral.
    invalid = valid;
    invalid.bonds.emplace("duplicate-validator", bond);
    BOOST_CHECK(!db.WriteSnapshot(invalid));

    // Reject an invalid validator identity.
    invalid = valid;
    invalid.bonds.clear();
    invalid.bonds.emplace("", bond);
    BOOST_CHECK(!db.WriteSnapshot(invalid));

    // Confirm the original database state remains intact.
    HeightStakeSnapshot restored;
    BOOST_REQUIRE(db.ReadSnapshot(restored));

    DataStream expected{};
    DataStream actual{};

    expected << valid;
    actual << restored;

    BOOST_REQUIRE_EQUAL(expected.size(), actual.size());
    BOOST_CHECK_EQUAL_COLLECTIONS(
        expected.begin(), expected.end(),
        actual.begin(), actual.end());
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_atomic_roundtrip)
{
    using namespace Consensus::Hybrid;

    HybridStakeDB db({
        .path = "hybrid-atomic-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    HeightStakeLedger ledger;

    uint256 block;
    block.SetHex("1234");

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "atomic-validator";
    event.outpoint.txid.SetHex("5678");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {event}, undo));

    const auto snapshot = ledger.Snapshot();

    HeightStakeSnapshot recovered;
    HeightBlockUndo recovered_undo;

    BOOST_CHECK(!db.ReadSnapshot(recovered));
    BOOST_CHECK(!db.ReadUndo(block, recovered_undo));

    BOOST_REQUIRE(db.WriteBlockState(snapshot, undo));

    BOOST_REQUIRE(db.ReadSnapshot(recovered));
    BOOST_REQUIRE(db.ReadUndo(block, recovered_undo));

    BOOST_CHECK(recovered.tip == block);
    BOOST_CHECK_EQUAL(recovered.height, 50000U);
    BOOST_CHECK(recovered.initialized);
    BOOST_REQUIRE_EQUAL(recovered.bonds.size(), 1U);
    BOOST_CHECK_EQUAL(recovered.claims.size(), 1U);

    BOOST_CHECK(recovered_undo.block == block);
    BOOST_CHECK(recovered_undo.previous_tip.IsNull());
    BOOST_CHECK(!recovered_undo.previous_initialized);

    HeightStakeLedger restored;

    BOOST_REQUIRE(restored.Restore(recovered));
    BOOST_CHECK(restored.IsLocked(event.outpoint));

    BOOST_REQUIRE(restored.Disconnect(recovered_undo));
    BOOST_CHECK(restored.Tip().IsNull());
    BOOST_CHECK(!restored.IsLocked(event.outpoint));
    BOOST_CHECK(restored.Records().empty());
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_atomic_rejection)
{
    using namespace Consensus::Hybrid;

    HybridStakeDB db({
        .path = "hybrid-atomic-rejection-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    HeightStakeLedger ledger;

    uint256 first;
    first.SetHex("1234");

    uint256 second;
    second.SetHex("5678");

    HeightBlockUndo first_undo;
    HeightBlockUndo second_undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, first, 50000, {}, first_undo));

    const auto original = ledger.Snapshot();

    BOOST_REQUIRE(db.WriteBlockState(original, first_undo));

    BOOST_REQUIRE(ledger.Apply(
        first, second, 50001, {}, second_undo));

    const auto next = ledger.Snapshot();

    // Reject mismatched block identity.
    auto invalid_undo = second_undo;
    invalid_undo.block = first;
    BOOST_CHECK(!db.WriteBlockState(next, invalid_undo));

    // Reject incorrect previous height.
    invalid_undo = second_undo;
    invalid_undo.previous_height = 49999;
    BOOST_CHECK(!db.WriteBlockState(next, invalid_undo));

    // Reject invalid previous state.
    invalid_undo = second_undo;
    invalid_undo.previous_tip.SetNull();
    BOOST_CHECK(!db.WriteBlockState(next, invalid_undo));

    // Reject invalid snapshot.
    auto invalid_snapshot = next;
    invalid_snapshot.initialized = false;
    BOOST_CHECK(!db.WriteBlockState(
        invalid_snapshot, second_undo));

    // Verify original database state remains intact.
    HeightStakeSnapshot recovered;
    HeightBlockUndo recovered_undo;

    BOOST_REQUIRE(db.ReadSnapshot(recovered));
    BOOST_CHECK(recovered.tip == first);
    BOOST_CHECK_EQUAL(recovered.height, 50000U);
    BOOST_CHECK(recovered.bonds.empty());
    BOOST_CHECK(recovered.claims.empty());

    BOOST_REQUIRE(db.ReadUndo(first, recovered_undo));
    BOOST_CHECK(recovered_undo.block == first);
    BOOST_CHECK(!db.ReadUndo(second, recovered_undo));

    // Verify a valid subsequent update succeeds.
    BOOST_REQUIRE(db.WriteBlockState(next, second_undo));
    BOOST_REQUIRE(db.ReadSnapshot(recovered));
    BOOST_CHECK(recovered.tip == second);
    BOOST_CHECK_EQUAL(recovered.height, 50001U);

    BOOST_REQUIRE(db.ReadUndo(second, recovered_undo));
    BOOST_CHECK(recovered_undo.previous_tip == first);
}


BOOST_FIXTURE_TEST_CASE(hybrid_stake_db_disk_reopen, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    const auto path = m_path_root / "hybrid-stake-disk-test";
    fs::create_directories(path);

    const DBParams params{
        .path = path,
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    HeightStakeLedger ledger;

    uint256 block;
    block.SetHex("1234");

    StakeOutpoint outpoint;
    outpoint.txid.SetHex("5678");
    outpoint.vout = 1;

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "disk-validator";
    event.outpoint = outpoint;
    event.committed = 1000 * COIN;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {event}, undo));

    const auto snapshot = ledger.Snapshot();

    {
        HybridStakeDB db(params);
        BOOST_REQUIRE(db.WriteBlockState(snapshot, undo));
    }

    {
        HybridStakeDB db(params);

        HeightStakeSnapshot restored;
        HeightBlockUndo restored_undo;

        BOOST_REQUIRE(db.ReadSnapshot(restored));
        BOOST_REQUIRE(db.ReadUndo(block, restored_undo));

        DataStream expected{};
        DataStream actual{};

        expected << snapshot;
        actual << restored;

        BOOST_REQUIRE_EQUAL(expected.size(), actual.size());

        BOOST_CHECK_EQUAL_COLLECTIONS(
            expected.begin(), expected.end(),
            actual.begin(), actual.end());

        DataStream expected_undo{};
        DataStream actual_undo{};

        expected_undo << undo;
        actual_undo << restored_undo;

        BOOST_REQUIRE_EQUAL(
            expected_undo.size(), actual_undo.size());

        BOOST_CHECK_EQUAL_COLLECTIONS(
            expected_undo.begin(), expected_undo.end(),
            actual_undo.begin(), actual_undo.end());

        HeightStakeLedger recovered;

        BOOST_REQUIRE(recovered.Restore(restored));
        BOOST_CHECK(recovered.IsLocked(outpoint));
        BOOST_REQUIRE(recovered.Disconnect(restored_undo));
        BOOST_CHECK(!recovered.IsLocked(outpoint));
    }
}


BOOST_FIXTURE_TEST_CASE(hybrid_stake_db_disk_restart, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    const fs::path path = m_path_root / "hybrid-stake-restart";
    fs::create_directories(path);

    const DBParams params{
        .path = path,
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    HeightStakeLedger ledger;

    uint256 block;
    block.SetHex("1234");

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "restart-validator";
    event.outpoint.txid.SetHex("5678");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {event}, undo));

    const auto snapshot = ledger.Snapshot();

    {
        HybridStakeDB db(params);
        BOOST_REQUIRE(db.WriteBlockState(snapshot, undo));
    }

    // Reopen the database after destroying the original instance.
    {
        HybridStakeDB db(params);

        HeightStakeSnapshot recovered;
        HeightBlockUndo recovered_undo;

        BOOST_REQUIRE(db.ReadSnapshot(recovered));
        BOOST_REQUIRE(db.ReadUndo(block, recovered_undo));

        BOOST_CHECK(recovered.tip == block);
        BOOST_CHECK_EQUAL(recovered.height, 50000U);
        BOOST_CHECK(recovered.initialized);

        BOOST_REQUIRE_EQUAL(recovered.bonds.size(), 1U);
        BOOST_CHECK_EQUAL(recovered.claims.size(), 1U);

        const auto& bond = recovered.bonds.at("restart-validator");

        BOOST_CHECK_EQUAL(bond.committed, 1000 * COIN);
        BOOST_CHECK(bond.outpoint == event.outpoint);
        BOOST_CHECK(recovered_undo.block == block);

        HeightStakeLedger restored;

        BOOST_REQUIRE(restored.Restore(recovered));
        BOOST_CHECK(restored.IsLocked(event.outpoint));

        BOOST_REQUIRE(restored.Disconnect(recovered_undo));
        BOOST_CHECK(restored.Tip().IsNull());
        BOOST_CHECK(restored.Records().empty());
        BOOST_CHECK(!restored.IsLocked(event.outpoint));
    }
}


BOOST_FIXTURE_TEST_CASE(hybrid_stake_db_corrupted_snapshot, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    const fs::path path = m_path_root / "hybrid-corrupted-snapshot";
    fs::create_directories(path);

    const DBParams params{
        .path = path,
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    HeightStakeSnapshot valid;
    valid.tip.SetHex("1234");
    valid.height = 50000;
    valid.initialized = true;

    {
        HybridStakeDB db(params);
        BOOST_REQUIRE(db.WriteSnapshot(valid));
    }

    HeightStakeSnapshot output;

    {
        HybridStakeDB db(params);
        BOOST_REQUIRE(db.ReadSnapshot(output));
    }

    DataStream expected{};
    expected << output;

    auto invalid = valid;
    invalid.tip.SetNull();

    {
        CDBWrapper raw(params);
        BOOST_REQUIRE(raw.Write(uint8_t{'s'}, invalid, true));
    }

    {
        HybridStakeDB db(params);
        BOOST_CHECK(!db.ReadSnapshot(output));
    }

    DataStream actual{};
    actual << output;

    BOOST_REQUIRE_EQUAL(expected.size(), actual.size());

    BOOST_CHECK_EQUAL_COLLECTIONS(
        expected.begin(), expected.end(),
        actual.begin(), actual.end());

    {
        CDBWrapper raw(params);
        BOOST_REQUIRE(raw.Write(uint8_t{'s'}, uint8_t{1}, true));
    }

    {
        HybridStakeDB db(params);
        BOOST_CHECK(!db.ReadSnapshot(output));
    }

    DataStream after{};
    after << output;

    BOOST_REQUIRE_EQUAL(expected.size(), after.size());

    BOOST_CHECK_EQUAL_COLLECTIONS(
        expected.begin(), expected.end(),
        after.begin(), after.end());

    {
        HybridStakeDB db(params);
        BOOST_REQUIRE(db.WriteSnapshot(valid));
        BOOST_REQUIRE(db.ReadSnapshot(output));
        BOOST_CHECK(output.tip == valid.tip);
    }
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_parent_security)
{
    using namespace Consensus::Hybrid;

    HybridStakeDB db({
        .path = "hybrid-parent-security-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    HeightStakeLedger ledger;

    uint256 first, second, third;
    first.SetHex("1001");
    second.SetHex("1002");
    third.SetHex("1003");

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "parent-validator";
    event.outpoint.txid.SetHex("2001");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    HeightBlockUndo undo1, undo2, undo3;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, first, 50000, {event}, undo1));

    const auto snapshot1 = ledger.Snapshot();

    BOOST_REQUIRE(db.WriteBlockState(snapshot1, undo1));

    // Reject duplicate initialization.
    BOOST_CHECK(!db.WriteBlockState(snapshot1, undo1));

    BOOST_REQUIRE(ledger.Apply(
        first, second, 50001, {}, undo2));

    const auto snapshot2 = ledger.Snapshot();

    // Reject altered parent collateral.
    auto forged = undo2;
    forged.previous_bonds.at(
        "parent-validator").committed += COIN;

    BOOST_CHECK(!db.WriteBlockState(snapshot2, forged));

    HeightStakeSnapshot recovered;
    HeightBlockUndo recovered_undo;

    BOOST_REQUIRE(db.ReadSnapshot(recovered));
    BOOST_CHECK(recovered.tip == first);
    BOOST_CHECK(!db.ReadUndo(second, recovered_undo));

    // Accept the legitimate update.
    BOOST_REQUIRE(db.WriteBlockState(snapshot2, undo2));

    // Reject replay of older states.
    BOOST_CHECK(!db.WriteBlockState(snapshot1, undo1));
    BOOST_CHECK(!db.WriteBlockState(snapshot2, undo2));

    BOOST_REQUIRE(ledger.Apply(
        second, third, 50002, {}, undo3));

    const auto snapshot3 = ledger.Snapshot();

    BOOST_REQUIRE(db.WriteBlockState(snapshot3, undo3));

    BOOST_REQUIRE(db.ReadSnapshot(recovered));
    BOOST_CHECK(recovered.tip == third);
    BOOST_CHECK_EQUAL(recovered.height, 50002U);
    BOOST_CHECK_EQUAL(recovered.bonds.at(
        "parent-validator").committed, 1000 * COIN);

    BOOST_REQUIRE(db.ReadUndo(second, recovered_undo));
    BOOST_CHECK(recovered_undo.previous_tip == first);
}


BOOST_AUTO_TEST_CASE(hybrid_stake_db_persistent_rollback)
{
    using namespace Consensus::Hybrid;

    HybridStakeDB db({
        .path = "hybrid-rollback-test",
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    });

    HeightStakeLedger ledger;

    uint256 first;
    first.SetHex("1234");

    uint256 second;
    second.SetHex("5678");

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "rollback-validator";
    event.outpoint.txid.SetHex("abcd");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    HeightBlockUndo first_undo;
    HeightBlockUndo second_undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, first, 50000, {}, first_undo));

    const auto original = ledger.Snapshot();

    BOOST_REQUIRE(db.WriteBlockState(
        original, first_undo));

    BOOST_REQUIRE(ledger.Apply(
        first, second, 50001, {event}, second_undo));

    BOOST_REQUIRE(db.WriteBlockState(
        ledger.Snapshot(), second_undo));

    HeightStakeSnapshot recovered;
    HeightBlockUndo recovered_undo;

    BOOST_REQUIRE(db.ReadSnapshot(recovered));
    BOOST_CHECK(recovered.tip == second);
    BOOST_CHECK_EQUAL(recovered.claims.size(), 1U);

    BOOST_CHECK(!db.DisconnectBlockState(first));

    BOOST_REQUIRE(db.DisconnectBlockState(second));

    BOOST_REQUIRE(db.ReadSnapshot(recovered));
    BOOST_CHECK(recovered.tip == first);
    BOOST_CHECK_EQUAL(recovered.height, 50000U);
    BOOST_CHECK(recovered.bonds.empty());
    BOOST_CHECK(recovered.claims.empty());

    BOOST_CHECK(!db.ReadUndo(second, recovered_undo));
    BOOST_REQUIRE(db.ReadUndo(first, recovered_undo));

    BOOST_CHECK(!db.DisconnectBlockState(second));

    BOOST_REQUIRE(db.DisconnectBlockState(first));

    BOOST_CHECK(!db.ReadSnapshot(recovered));
    BOOST_CHECK(!db.ReadUndo(first, recovered_undo));

    BOOST_CHECK(!db.DisconnectBlockState(first));
}


BOOST_FIXTURE_TEST_CASE(hybrid_stake_db_disk_rollback, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    const fs::path path = m_path_root / "hybrid-disk-rollback";
    fs::create_directories(path);

    const DBParams params{
        .path = path,
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    HeightStakeLedger ledger;

    uint256 first;
    first.SetHex("1234");

    uint256 second;
    second.SetHex("5678");

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "disk-rollback-validator";
    event.outpoint.txid.SetHex("abcd");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    HeightBlockUndo first_undo;
    HeightBlockUndo second_undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, first, 50000, {event}, first_undo));

    {
        HybridStakeDB db(params);

        BOOST_REQUIRE(db.WriteBlockState(
            ledger.Snapshot(), first_undo));

        BOOST_REQUIRE(ledger.Apply(
            first, second, 50001, {}, second_undo));

        BOOST_REQUIRE(db.WriteBlockState(
            ledger.Snapshot(), second_undo));
    }

    {
        HybridStakeDB db(params);

        HeightStakeSnapshot snapshot;

        BOOST_REQUIRE(db.ReadSnapshot(snapshot));
        BOOST_CHECK(snapshot.tip == second);

        BOOST_REQUIRE(db.DisconnectBlockState(second));
    }

    {
        HybridStakeDB db(params);

        HeightStakeSnapshot snapshot;
        HeightBlockUndo undo;

        BOOST_REQUIRE(db.ReadSnapshot(snapshot));

        BOOST_CHECK(snapshot.tip == first);
        BOOST_CHECK_EQUAL(snapshot.height, 50000U);
        BOOST_CHECK_EQUAL(snapshot.bonds.size(), 1U);
        BOOST_CHECK_EQUAL(snapshot.claims.size(), 1U);
        BOOST_CHECK_EQUAL(snapshot.claims.count(event.outpoint), 1U);

        BOOST_CHECK(!db.ReadUndo(second, undo));
        BOOST_REQUIRE(db.ReadUndo(first, undo));

        BOOST_REQUIRE(db.DisconnectBlockState(first));
    }

    {
        HybridStakeDB db(params);

        HeightStakeSnapshot snapshot;
        HeightBlockUndo undo;

        BOOST_CHECK(!db.ReadSnapshot(snapshot));
        BOOST_CHECK(!db.ReadUndo(first, undo));
        BOOST_CHECK(!db.ReadUndo(second, undo));
    }
}


#ifndef WIN32
BOOST_FIXTURE_TEST_CASE(hybrid_stake_db_crash_recovery, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    const fs::path path = m_path_root / "hybrid-crash-recovery";
    fs::create_directories(path);

    const DBParams params{
        .path = path,
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    HeightStakeLedger ledger;

    uint256 block;
    block.SetHex("1234");

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "crash-test-validator";
    event.outpoint.txid.SetHex("abcd");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {event}, undo));

    const auto expected = ledger.Snapshot();

    const pid_t child = fork();
    BOOST_REQUIRE(child >= 0);

    if (child == 0) {
        try {
            HybridStakeDB db(params);

            if (!db.WriteBlockState(expected, undo))
                _exit(2);

            // Exit without database destructors.
            _exit(0);
        } catch (...) {
            _exit(3);
        }
    }

    int status = 0;

    BOOST_REQUIRE_EQUAL(waitpid(child, &status, 0), child);
    BOOST_REQUIRE(WIFEXITED(status));
    BOOST_REQUIRE_EQUAL(WEXITSTATUS(status), 0);

    HybridStakeDB recovered(params);

    HeightStakeSnapshot snapshot;
    HeightBlockUndo restored_undo;

    BOOST_REQUIRE(recovered.ReadSnapshot(snapshot));
    BOOST_REQUIRE(recovered.ReadUndo(block, restored_undo));

    BOOST_CHECK(snapshot.tip == block);
    BOOST_CHECK_EQUAL(snapshot.height, 50000U);
    BOOST_REQUIRE_EQUAL(snapshot.bonds.size(), 1U);
    BOOST_CHECK_EQUAL(snapshot.claims.size(), 1U);
    BOOST_CHECK_EQUAL(snapshot.claims.count(event.outpoint), 1U);

    BOOST_CHECK_EQUAL(
        snapshot.bonds.at(event.validator).committed,
        1000 * COIN);

    BOOST_CHECK(restored_undo.block == block);

    BOOST_REQUIRE(recovered.DisconnectBlockState(block));

    BOOST_CHECK(!recovered.ReadSnapshot(snapshot));
    BOOST_CHECK(!recovered.ReadUndo(block, restored_undo));
}
#endif


BOOST_AUTO_TEST_CASE(hybrid_activation_boundary)
{
    Consensus::Params params{};

    BOOST_CHECK_EQUAL(params.nHybridActivationHeight, -1);
    BOOST_CHECK(!params.IsHybridActive(0));
    BOOST_CHECK(!params.IsHybridActive(50000));
    BOOST_CHECK(!params.IsHybridActive(1000000));

    params.nHybridActivationHeight = 50000;

    BOOST_CHECK(!params.IsHybridActive(-1));
    BOOST_CHECK(!params.IsHybridActive(49998));
    BOOST_CHECK(!params.IsHybridActive(49999));
    BOOST_CHECK(params.IsHybridActive(50000));
    BOOST_CHECK(params.IsHybridActive(50001));
    BOOST_CHECK(params.IsHybridActive(1000000));

    params.nHybridActivationHeight = 0;

    BOOST_CHECK(!params.IsHybridActive(-1));
    BOOST_CHECK(params.IsHybridActive(0));
    BOOST_CHECK(params.IsHybridActive(1));
}


BOOST_AUTO_TEST_CASE(hybrid_height_null_collateral_rejection)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    uint256 first;
    first.SetHex("1234");

    uint256 next;
    next.SetHex("5678");

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, first, 50000, {}, undo));

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "null-collateral-validator";
    event.committed = 1000 * COIN;
    event.outpoint.txid.SetNull();
    event.outpoint.vout = 0;

    DataStream before{};
    before << ledger.Snapshot();

    BOOST_CHECK(!ledger.Apply(
        first, next, 50001, {event}, undo));

    DataStream after{};
    after << ledger.Snapshot();

    BOOST_CHECK_EQUAL_COLLECTIONS(
        before.begin(), before.end(),
        after.begin(), after.end());

    BOOST_CHECK(ledger.Tip() == first);
    BOOST_CHECK(ledger.Records().empty());
    BOOST_CHECK(!ledger.IsLocked(event.outpoint));

    event.outpoint.txid.SetHex("9999");

    BOOST_REQUIRE(ledger.Apply(
        first, next, 50001, {event}, undo));

    BOOST_CHECK(ledger.IsLocked(event.outpoint));
}


BOOST_AUTO_TEST_CASE(hybrid_pending_confirmation_security)
{
    using namespace Consensus::Hybrid;

    HeightStakeLedger ledger;

    uint256 block;
    block.SetHex("1234");

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "confirmation-validator";
    event.outpoint.txid.SetHex("5678");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {event}, undo));

    const auto valid = ledger.Snapshot();

    BOOST_REQUIRE(ledger.Restore(valid));

    BOOST_CHECK_EQUAL(
        valid.bonds.at(event.validator).eligible_height,
        50000U + PROPOSED_MIN_CONFIRMATIONS);

    DataStream baseline{};
    baseline << valid;

    auto reject = [&](uint32_t height) {
        auto invalid = valid;
        invalid.bonds.at(event.validator).eligible_height = height;

        BOOST_CHECK(!ledger.Restore(invalid));

        DataStream current{};
        current << ledger.Snapshot();

        BOOST_CHECK_EQUAL_COLLECTIONS(
            baseline.begin(), baseline.end(),
            current.begin(), current.end());

        BOOST_CHECK(ledger.IsLocked(event.outpoint));
    };

    reject(50000U);
    reject(49999U);
    reject(50000U + PROPOSED_MIN_CONFIRMATIONS + 1);
    reject(UINT32_MAX);

    BOOST_REQUIRE(ledger.Restore(valid));
}


BOOST_AUTO_TEST_CASE(hybrid_withdrawal_snapshot_timing)
{
    using namespace Consensus::Hybrid;

    HeightStakeSnapshot valid;
    valid.tip.SetHex("1234");
    valid.height = 50000;
    valid.initialized = true;

    HeightBond bond;
    bond.outpoint.txid.SetHex("5678");
    bond.outpoint.vout = 1;
    bond.phase = BondPhase::EXIT_PENDING;
    bond.committed = 1000 * COIN;
    bond.eligible_height = 49900;
    bond.withdraw_height =
        50000 + PROPOSED_UNBONDING_BLOCKS;

    valid.bonds.emplace("validator-test", bond);
    valid.claims.insert(bond.outpoint);

    HeightStakeLedger ledger;
    BOOST_REQUIRE(ledger.Restore(valid));

    BOOST_CHECK(ledger.IsLocked(bond.outpoint));

    BOOST_CHECK(!ledger.CanWithdraw(
        "validator-test", bond.withdraw_height - 1));

    BOOST_CHECK(ledger.CanWithdraw(
        "validator-test", bond.withdraw_height));

    DataStream baseline{};
    baseline << ledger.Snapshot();

    auto reject = [&](uint32_t withdrawal_height) {
        auto invalid = valid;
        invalid.bonds.at("validator-test").withdraw_height =
            withdrawal_height;

        BOOST_CHECK(!ledger.Restore(invalid));

        DataStream current{};
        current << ledger.Snapshot();

        BOOST_CHECK_EQUAL_COLLECTIONS(
            baseline.begin(), baseline.end(),
            current.begin(), current.end());
    };

    reject(0);
    reject(PROPOSED_UNBONDING_BLOCKS - 1);
    reject(49900 + PROPOSED_UNBONDING_BLOCKS);
    reject(49899 + PROPOSED_UNBONDING_BLOCKS);
    reject(50001 + PROPOSED_UNBONDING_BLOCKS);

    BOOST_CHECK(ledger.IsLocked(bond.outpoint));
}


BOOST_AUTO_TEST_CASE(hybrid_activation_transition_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    HeightStakeLedger ledger;
    HeightBlockUndo first_undo;
    HeightBlockUndo second_undo;
    HeightBlockUndo rejected_undo;

    uint256 parent, first, second, wrong, alternate;

    parent.SetHex("1001");
    first.SetHex("1002");
    second.SetHex("1003");
    wrong.SetHex("1004");
    alternate.SetHex("1005");

    // Reject activation before block 50000.
    BOOST_CHECK(!ApplyHybridTransition(
        params, ledger, parent, 49998,
        parent, first, 49999, {}, rejected_undo));

    // Reject incorrect parent identity.
    BOOST_CHECK(!ApplyHybridTransition(
        params, ledger, parent, 49999,
        wrong, first, 50000, {}, rejected_undo));

    // Reject skipped activation.
    BOOST_CHECK(!ApplyHybridTransition(
        params, ledger, parent, 50000,
        parent, second, 50001, {}, rejected_undo));

    // Reject disabled activation.
    auto disabled = params;
    disabled.nHybridActivationHeight = -1;

    BOOST_CHECK(!ApplyHybridTransition(
        disabled, ledger, parent, 49999,
        parent, first, 50000, {}, rejected_undo));

    BOOST_CHECK(!ledger.Snapshot().initialized);

    // Accept the exact activation boundary.
    BOOST_REQUIRE(ApplyHybridTransition(
        params, ledger, parent, 49999,
        parent, first, 50000, {}, first_undo));

    BOOST_CHECK(ledger.Snapshot().initialized);
    BOOST_CHECK_EQUAL(ledger.Snapshot().height, 50000U);
    BOOST_CHECK(ledger.Tip() == first);

    // Reject repeated activation.
    BOOST_CHECK(!ApplyHybridTransition(
        params, ledger, parent, 49999,
        parent, alternate, 50000, {}, rejected_undo));

    // Reject incorrect ledger continuity.
    BOOST_CHECK(!ApplyHybridTransition(
        params, ledger, wrong, 50000,
        wrong, second, 50001, {}, rejected_undo));

    BOOST_CHECK(ledger.Tip() == first);

    // Accept the next hybrid block.
    BOOST_REQUIRE(ApplyHybridTransition(
        params, ledger, first, 50000,
        first, second, 50001, {}, second_undo));

    BOOST_CHECK(ledger.Tip() == second);

    // Roll back across the activation boundary.
    BOOST_REQUIRE(ledger.Disconnect(second_undo));
    BOOST_CHECK(ledger.Tip() == first);

    BOOST_REQUIRE(ledger.Disconnect(first_undo));
    BOOST_CHECK(!ledger.Snapshot().initialized);
    BOOST_CHECK(ledger.Tip().IsNull());

    // Activate again on an alternative branch.
    BOOST_REQUIRE(ApplyHybridTransition(
        params, ledger, parent, 49999,
        parent, alternate, 50000, {}, first_undo));

    BOOST_CHECK(ledger.Tip() == alternate);
    BOOST_CHECK_EQUAL(ledger.Snapshot().height, 50000U);
}


BOOST_AUTO_TEST_CASE(hybrid_db_consistency_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    uint256 parent, block, wrong;

    parent.SetHex("2001");
    block.SetHex("2002");
    wrong.SetHex("2003");

    // Accept empty staking state before activation.
    BOOST_CHECK(CheckHybridDBConsistency(
        params, ledger.Snapshot(), parent, 49999));

    // Reject invalid UTXO references.
    BOOST_CHECK(!CheckHybridDBConsistency(
        params, ledger.Snapshot(), uint256{}, 49999));

    BOOST_CHECK(!CheckHybridDBConsistency(
        params, ledger.Snapshot(), parent, -1));

    // Reject missing staking state after activation.
    BOOST_CHECK(!CheckHybridDBConsistency(
        params, ledger.Snapshot(), block, 50000));

    // Initialize staking at the activation boundary.
    BOOST_REQUIRE(ApplyHybridTransition(
        params, ledger, parent, 49999,
        parent, block, 50000, {}, undo));

    const auto snapshot = ledger.Snapshot();

    // Accept matching staking and UTXO state.
    BOOST_CHECK(CheckHybridDBConsistency(
        params, snapshot, block, 50000));

    // Reject mismatched block hash.
    BOOST_CHECK(!CheckHybridDBConsistency(
        params, snapshot, wrong, 50000));

    // Reject mismatched height.
    BOOST_CHECK(!CheckHybridDBConsistency(
        params, snapshot, block, 50001));

    // Reject initialized staking before activation.
    BOOST_CHECK(!CheckHybridDBConsistency(
        params, snapshot, block, 49999));

    // Verify rollback across activation.
    BOOST_REQUIRE(ledger.Disconnect(undo));

    BOOST_CHECK(CheckHybridDBConsistency(
        params, ledger.Snapshot(), parent, 49999));

    BOOST_CHECK(!CheckHybridDBConsistency(
        params, ledger.Snapshot(), block, 50000));
}


BOOST_AUTO_TEST_CASE(hybrid_db_recovery_security)
{
    using namespace Consensus::Hybrid;

    uint256 old_tip, new_tip, other, empty;

    old_tip.SetHex("1001");
    new_tip.SetHex("1002");
    other.SetHex("1003");

    // Clean database.
    BOOST_CHECK(ClassifyHybridRecovery(old_tip, {}) ==
                HybridRecoveryStatus::CLEAN);

    // Empty or uninitialized database.
    BOOST_CHECK(ClassifyHybridRecovery(empty, {}) ==
                HybridRecoveryStatus::INVALID);

    // Interrupted database flush.
    BOOST_CHECK(ClassifyHybridRecovery(
        empty, {new_tip, old_tip}) ==
        HybridRecoveryStatus::REPLAY_REQUIRED);

    // Interrupted initial database flush.
    BOOST_CHECK(ClassifyHybridRecovery(
        empty, {new_tip, empty}) ==
        HybridRecoveryStatus::REPLAY_REQUIRED);

    // Conflicting best block and recovery markers.
    BOOST_CHECK(ClassifyHybridRecovery(
        old_tip, {new_tip, old_tip}) ==
        HybridRecoveryStatus::INVALID);

    // Missing recovery marker.
    BOOST_CHECK(ClassifyHybridRecovery(
        empty, {new_tip}) ==
        HybridRecoveryStatus::INVALID);

    // Excess recovery markers.
    BOOST_CHECK(ClassifyHybridRecovery(
        empty, {new_tip, old_tip, other}) ==
        HybridRecoveryStatus::INVALID);

    // Null target block.
    BOOST_CHECK(ClassifyHybridRecovery(
        empty, {empty, old_tip}) ==
        HybridRecoveryStatus::INVALID);

    // Identical recovery heads.
    BOOST_CHECK(ClassifyHybridRecovery(
        empty, {new_tip, new_tip}) ==
        HybridRecoveryStatus::INVALID);

    // Both recovery heads null.
    BOOST_CHECK(ClassifyHybridRecovery(
        empty, {empty, empty}) ==
        HybridRecoveryStatus::INVALID);
}

BOOST_AUTO_TEST_CASE(hybrid_chainstate_storage_security)
{
    using namespace Consensus::Hybrid;

    const DBParams params{
        .path = fs::path{"hybrid-shared-storage-test"},
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    };

    CDBWrapper db(params);

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    uint256 block, wrong;
    block.SetHex("5001");
    wrong.SetHex("5002");

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "shared-storage-validator";
    event.outpoint.txid.SetHex("abcd");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {event}, undo));

    const auto snapshot = ledger.Snapshot();

    // Reject malformed snapshots and incorrect undo keys.
    {
        CDBBatch batch(db);

        auto invalid = snapshot;
        invalid.tip.SetNull();

        BOOST_CHECK(!StageHybridSnapshot(batch, invalid));
        BOOST_CHECK(!StageHybridUndo(batch, wrong, undo));
        BOOST_CHECK(!StageHybridUndo(batch, uint256{}, undo));
        BOOST_CHECK(!StageHybridUndoRemoval(batch, uint256{}));

        BOOST_REQUIRE(db.WriteBatch(batch, true));

        BOOST_CHECK(!db.Exists(DB_HYBRID_SNAPSHOT));
        BOOST_CHECK(!db.Exists(
            std::make_pair(DB_HYBRID_UNDO, block)));
        BOOST_CHECK(!db.Exists(
            std::make_pair(DB_HYBRID_UNDO, wrong)));
    }

    // Stage snapshot and undo in one database batch.
    {
        CDBBatch batch(db);

        BOOST_REQUIRE(StageHybridSnapshot(batch, snapshot));
        BOOST_REQUIRE(StageHybridUndo(batch, block, undo));

        BOOST_CHECK(!db.Exists(DB_HYBRID_SNAPSHOT));

        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    // Verify persisted staking state.
    HeightStakeSnapshot loaded;
    HeightBlockUndo loaded_undo;

    BOOST_REQUIRE(db.Read(DB_HYBRID_SNAPSHOT, loaded));

    BOOST_REQUIRE(db.Read(
        std::make_pair(DB_HYBRID_UNDO, block),
        loaded_undo));

    BOOST_CHECK(loaded.initialized);
    BOOST_CHECK(loaded.tip == block);
    BOOST_CHECK_EQUAL(loaded.height, 50000U);
    BOOST_CHECK_EQUAL(loaded.bonds.size(), 1U);
    BOOST_CHECK_EQUAL(loaded.claims.size(), 1U);
    BOOST_CHECK(loaded_undo.block == block);

    // Roll back across the activation boundary.
    HeightStakeLedger restored;

    BOOST_REQUIRE(restored.Restore(loaded));
    BOOST_REQUIRE(restored.Disconnect(loaded_undo));
    BOOST_CHECK(!restored.Snapshot().initialized);

    {
        CDBBatch batch(db);

        BOOST_REQUIRE(StageHybridSnapshot(
            batch, restored.Snapshot()));

        BOOST_REQUIRE(StageHybridUndoRemoval(
            batch, block));

        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    BOOST_CHECK(!db.Exists(DB_HYBRID_SNAPSHOT));

    BOOST_CHECK(!db.Exists(
        std::make_pair(DB_HYBRID_UNDO, block)));
}


BOOST_AUTO_TEST_CASE(hybrid_chainstate_reader_security)
{
    using namespace Consensus::Hybrid;

    const DBParams params{
        .path = fs::path{"hybrid-shared-reader-test"},
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    };

    CDBWrapper db(params);

    HeightStakeLedger ledger;
    HeightStakeSnapshot loaded;
    HeightBlockUndo undo, loaded_undo;

    uint256 block, wrong;

    block.SetHex("6001");
    wrong.SetHex("6002");

    // Missing records.
    BOOST_CHECK(ReadHybridSnapshot(db, loaded) ==
                HybridStorageReadResult::MISSING);

    BOOST_CHECK(ReadHybridUndo(db, block, loaded_undo) ==
                HybridStorageReadResult::MISSING);

    // Reject null block identity.
    BOOST_CHECK(ReadHybridUndo(db, uint256{}, loaded_undo) ==
                HybridStorageReadResult::INVALID);

    // Create valid activation state.
    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {}, undo));

    const auto snapshot = ledger.Snapshot();

    {
        CDBBatch batch(db);

        BOOST_REQUIRE(StageHybridSnapshot(batch, snapshot));
        BOOST_REQUIRE(StageHybridUndo(batch, block, undo));
        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    // Read valid snapshot and undo.
    BOOST_REQUIRE(ReadHybridSnapshot(db, loaded) ==
                  HybridStorageReadResult::FOUND);

    BOOST_CHECK(loaded.initialized);
    BOOST_CHECK(loaded.tip == block);
    BOOST_CHECK_EQUAL(loaded.height, 50000U);

    BOOST_REQUIRE(ReadHybridUndo(db, block, loaded_undo) ==
                  HybridStorageReadResult::FOUND);

    BOOST_CHECK(loaded_undo.block == block);

    // Reject structurally invalid snapshot.
    auto invalid = snapshot;
    invalid.tip.SetNull();

    BOOST_REQUIRE(db.Write(DB_HYBRID_SNAPSHOT, invalid));

    BOOST_CHECK(ReadHybridSnapshot(db, loaded) ==
                HybridStorageReadResult::INVALID);

    // Failed read must preserve previous output.
    BOOST_CHECK(loaded.tip == block);

    // Reject corrupted serialized snapshot.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_SNAPSHOT, uint8_t{0}));

    BOOST_CHECK(ReadHybridSnapshot(db, loaded) ==
                HybridStorageReadResult::INVALID);

    BOOST_CHECK(loaded.tip == block);

    // Reject mismatched undo identity.
    BOOST_REQUIRE(db.Write(
        std::make_pair(DB_HYBRID_UNDO, wrong), undo));

    BOOST_CHECK(ReadHybridUndo(db, wrong, loaded_undo) ==
                HybridStorageReadResult::INVALID);

    BOOST_CHECK(loaded_undo.block == block);

    // Reject corrupted serialized undo.
    BOOST_REQUIRE(db.Write(
        std::make_pair(DB_HYBRID_UNDO, block),
        uint8_t{0}));

    BOOST_CHECK(ReadHybridUndo(db, block, loaded_undo) ==
                HybridStorageReadResult::INVALID);

    BOOST_CHECK(loaded_undo.block == block);

    // Restore valid snapshot.
    BOOST_REQUIRE(db.Write(DB_HYBRID_SNAPSHOT, snapshot));

    BOOST_CHECK(ReadHybridSnapshot(db, loaded) ==
                HybridStorageReadResult::FOUND);

    // Verify record removal.
    BOOST_REQUIRE(db.Erase(DB_HYBRID_SNAPSHOT));

    BOOST_REQUIRE(db.Erase(
        std::make_pair(DB_HYBRID_UNDO, block)));

    BOOST_CHECK(ReadHybridSnapshot(db, loaded) ==
                HybridStorageReadResult::MISSING);

    BOOST_CHECK(ReadHybridUndo(db, block, loaded_undo) ==
                HybridStorageReadResult::MISSING);
}


BOOST_AUTO_TEST_CASE(hybrid_utxo_reader_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {
            .path = fs::path{"hybrid-utxo-reader-test"},
            .cache_bytes = 1 << 20,
            .memory_only = true,
            .wipe_data = false,
            .obfuscate = false
        },
        {}
    };

    HeightStakeSnapshot snapshot;
    HeightBlockUndo undo;

    uint256 block;
    block.SetHex("7001");

    BOOST_CHECK(db.GetBestBlock().IsNull());
    BOOST_CHECK(db.GetHeadBlocks().empty());

    BOOST_CHECK(db.ReadStakeSnapshot(snapshot) ==
                HybridStorageReadResult::MISSING);

    BOOST_CHECK(db.ReadStakeUndo(block, undo) ==
                HybridStorageReadResult::MISSING);

    BOOST_CHECK(db.ReadStakeUndo(uint256{}, undo) ==
                HybridStorageReadResult::INVALID);

    CCoinsViewCache cache(&db);

    cache.SetBestBlock(block);

    BOOST_REQUIRE(cache.Flush());

    BOOST_CHECK(db.GetBestBlock() == block);
    BOOST_CHECK(db.GetHeadBlocks().empty());

    BOOST_CHECK(db.ReadStakeSnapshot(snapshot) ==
                HybridStorageReadResult::MISSING);

    BOOST_CHECK(db.ReadStakeUndo(block, undo) ==
                HybridStorageReadResult::MISSING);

    BOOST_CHECK(!snapshot.initialized);
    BOOST_CHECK(snapshot.tip.IsNull());
    BOOST_CHECK(undo.block.IsNull());
}


BOOST_AUTO_TEST_CASE(hybrid_db_transition_security)
{
    using namespace Consensus::Hybrid;

    uint256 old_tip, new_tip, wrong_tip;

    old_tip.SetHex("9001");
    new_tip.SetHex("9002");
    wrong_tip.SetHex("9003");

    HybridDBTransition transition;

    transition.old_tip = old_tip;
    transition.new_tip = new_tip;

    // Valid pre-activation transition.
    BOOST_CHECK(ValidateHybridDBTransition(transition));

    // Reject null destination.
    auto invalid = transition;
    invalid.new_tip.SetNull();

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    // Reject identical blockchain tips.
    invalid = transition;
    invalid.new_tip = old_tip;

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    // Reject malformed uninitialized snapshot.
    invalid = transition;
    invalid.previous.height = 1;

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    // Valid activation transition.
    BOOST_CHECK(ValidateHybridDBTransition(transition));

    // Reject mismatched snapshot tip.
    invalid = transition;
    invalid.next.tip = wrong_tip;

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    // Reject duplicate undo records.
    invalid = transition;
    invalid.added_undo.push_back(undo);

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    // Reject null undo block.
    invalid = transition;
    invalid.added_undo.front().block.SetNull();

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    // Reject conflicting undo operations.
    invalid = transition;
    invalid.removed_undo.push_back(new_tip);

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    // Reject duplicate undo removals.
    invalid = transition;
    invalid.removed_undo = {wrong_tip, wrong_tip};

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    // Reject null undo removal.
    invalid = transition;
    invalid.removed_undo.push_back(uint256{});

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));

    // Accept distinct undo operations structurally.
    auto valid = transition;
    valid.removed_undo.push_back(wrong_tip);

    BOOST_CHECK(ValidateHybridDBTransition(valid));

    // Reject malformed initialized snapshot.
    invalid = transition;
    invalid.next.initialized = false;

    BOOST_CHECK(!ValidateHybridDBTransition(invalid));
}


BOOST_AUTO_TEST_CASE(hybrid_db_transition_serialization)
{
    using namespace Consensus::Hybrid;

    uint256 old_tip, new_tip, removed;

    old_tip.SetHex("9101");
    new_tip.SetHex("9102");
    removed.SetHex("9103");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "serialization-validator";
    event.outpoint.txid.SetHex("abcd");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {event}, undo));

    HybridDBTransition original;

    original.old_tip = old_tip;
    original.new_tip = new_tip;
    original.next = ledger.Snapshot();
    original.added_undo.push_back(undo);
    original.removed_undo.push_back(removed);

    BOOST_REQUIRE(ValidateHybridDBTransition(original));

    DataStream encoded{};
    encoded << original;

    DataStream input{encoded};

    HybridDBTransition restored;
    input >> restored;

    BOOST_CHECK(input.empty());
    BOOST_CHECK(ValidateHybridDBTransition(restored));

    BOOST_CHECK(restored.old_tip == old_tip);
    BOOST_CHECK(restored.new_tip == new_tip);
    BOOST_CHECK(!restored.previous.initialized);
    BOOST_CHECK(restored.next.initialized);
    BOOST_CHECK_EQUAL(restored.next.height, 50000U);
    BOOST_CHECK(restored.next.tip == new_tip);

    BOOST_REQUIRE_EQUAL(restored.next.bonds.size(), 1U);
    BOOST_CHECK_EQUAL(
        restored.next.bonds.begin()->second.committed,
        1000 * COIN);

    BOOST_CHECK_EQUAL(restored.next.claims.size(), 1U);

    BOOST_REQUIRE_EQUAL(restored.added_undo.size(), 1U);
    BOOST_CHECK(restored.added_undo.front().block == new_tip);

    BOOST_REQUIRE_EQUAL(restored.removed_undo.size(), 1U);
    BOOST_CHECK(restored.removed_undo.front() == removed);

    DataStream reencoded{};
    reencoded << restored;

    BOOST_CHECK_EQUAL_COLLECTIONS(
        encoded.begin(), encoded.end(),
        reencoded.begin(), reencoded.end());

    // Reject truncated serialized data.
    DataStream truncated{encoded};
    truncated.resize(truncated.size() - 1);

    HybridDBTransition incomplete;

    BOOST_CHECK_THROW(
        truncated >> incomplete,
        std::ios_base::failure);

    // Decoding alone must not establish validity.
    auto invalid = original;
    invalid.new_tip.SetNull();

    DataStream malformed{};
    malformed << invalid;

    HybridDBTransition decoded_invalid;
    malformed >> decoded_invalid;

    BOOST_CHECK(!ValidateHybridDBTransition(decoded_invalid));
}


BOOST_AUTO_TEST_CASE(hybrid_db_journal_security)
{
    using namespace Consensus::Hybrid;

    const DBParams params{
        .path = fs::path{"hybrid-journal-test"},
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    };

    CDBWrapper db(params);

    uint256 old_tip, new_tip;

    old_tip.SetHex("9201");
    new_tip.SetHex("9202");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    HybridDBTransition original;
    HybridDBTransition loaded;

    original.old_tip = old_tip;
    original.new_tip = new_tip;
    original.next = ledger.Snapshot();
    original.added_undo.push_back(undo);

    BOOST_REQUIRE(ValidateHybridDBTransition(original));

    // Empty database must report missing journal.
    BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                HybridStorageReadResult::MISSING);

    // Invalid transition must not be staged.
    {
        auto invalid = original;
        invalid.new_tip.SetNull();

        CDBBatch batch(db);

        BOOST_CHECK(!StageHybridTransition(batch, invalid));

        BOOST_REQUIRE(db.WriteBatch(batch, true));

        BOOST_CHECK(!db.Exists(DB_HYBRID_TRANSITION));
    }

    // Journal must remain invisible until batch commit.
    {
        CDBBatch batch(db);

        BOOST_REQUIRE(StageHybridTransition(batch, original));

        BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                    HybridStorageReadResult::MISSING);

        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    BOOST_REQUIRE(ReadHybridTransition(db, loaded) ==
                  HybridStorageReadResult::FOUND);

    BOOST_CHECK(loaded.old_tip == old_tip);
    BOOST_CHECK(loaded.new_tip == new_tip);
    BOOST_CHECK(loaded.next.initialized);
    BOOST_CHECK_EQUAL(loaded.next.height, 50000U);
    BOOST_CHECK(loaded.next.tip == new_tip);

    BOOST_REQUIRE_EQUAL(loaded.added_undo.size(), 1U);
    BOOST_CHECK(loaded.added_undo.front().block == new_tip);

    // Reject structurally invalid stored records.
    auto invalid = original;
    invalid.new_tip.SetNull();

    BOOST_REQUIRE(db.Write(DB_HYBRID_TRANSITION, invalid));

    BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                HybridStorageReadResult::INVALID);

    BOOST_CHECK(loaded.new_tip == new_tip);

    // Reject truncated database records.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_TRANSITION, uint8_t{0}));

    BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                HybridStorageReadResult::INVALID);

    BOOST_CHECK(loaded.new_tip == new_tip);

    // Restore valid journal.
    {
        CDBBatch batch(db);

        BOOST_REQUIRE(StageHybridTransition(batch, original));
        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    BOOST_REQUIRE(ReadHybridTransition(db, loaded) ==
                  HybridStorageReadResult::FOUND);

    // Journal removal must take effect only after commit.
    {
        CDBBatch batch(db);

        StageHybridTransitionRemoval(batch);

        BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                    HybridStorageReadResult::FOUND);

        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                HybridStorageReadResult::MISSING);
}

BOOST_FIXTURE_TEST_CASE(hybrid_db_journal_disk_persistence, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = m_args.GetDataDirNet() / "hybrid-journal-persistence",
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = true,
        .obfuscate = false
    };

    uint256 old_tip, new_tip;

    old_tip.SetHex("9301");
    new_tip.SetHex("9302");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "persistent-journal-validator";
    event.outpoint.txid.SetHex("abcd");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {event}, undo));

    HybridDBTransition original;

    original.old_tip = old_tip;
    original.new_tip = new_tip;
    original.next = ledger.Snapshot();
    original.added_undo.push_back(undo);

    BOOST_REQUIRE(ValidateHybridDBTransition(original));

    // Write journal to disk.
    {
        CDBWrapper db(params);
        CDBBatch batch(db);

        BOOST_REQUIRE(StageHybridTransition(batch, original));
        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    params.wipe_data = false;

    // Reopen database and verify persistent journal.
    {
        CDBWrapper db(params);
        HybridDBTransition loaded;

        BOOST_REQUIRE(ReadHybridTransition(db, loaded) ==
                      HybridStorageReadResult::FOUND);

        BOOST_CHECK(loaded.old_tip == old_tip);
        BOOST_CHECK(loaded.new_tip == new_tip);
        BOOST_CHECK(loaded.next.initialized);
        BOOST_CHECK_EQUAL(loaded.next.height, 50000U);
        BOOST_CHECK(loaded.next.tip == new_tip);

        BOOST_REQUIRE_EQUAL(loaded.next.bonds.size(), 1U);

        BOOST_CHECK_EQUAL(
            loaded.next.bonds.begin()->second.committed,
            1000 * COIN);

        BOOST_CHECK_EQUAL(loaded.next.claims.size(), 1U);

        BOOST_REQUIRE_EQUAL(loaded.added_undo.size(), 1U);

        BOOST_CHECK(loaded.added_undo.front().block == new_tip);

        DataStream expected{};
        DataStream actual{};

        expected << original;
        actual << loaded;

        BOOST_CHECK_EQUAL_COLLECTIONS(
            expected.begin(), expected.end(),
            actual.begin(), actual.end());

        CDBBatch batch(db);

        StageHybridTransitionRemoval(batch);

        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    // Reopen again and verify persistent removal.
    {
        CDBWrapper db(params);
        HybridDBTransition loaded;

        BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                    HybridStorageReadResult::MISSING);
    }
}

BOOST_AUTO_TEST_CASE(hybrid_journal_overwrite_security)
{
    using namespace Consensus::Hybrid;

    const DBParams params{
        .path = fs::path{"hybrid-journal-overwrite-test"},
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    };

    CDBWrapper db(params);

    uint256 old_tip, new_tip, alternate_tip;

    old_tip.SetHex("9401");
    new_tip.SetHex("9402");
    alternate_tip.SetHex("9403");

    HybridDBTransition original;
    original.old_tip = old_tip;
    original.new_tip = new_tip;

    HybridDBTransition alternate = original;
    alternate.new_tip = alternate_tip;

    HybridDBTransition loaded;

    BOOST_REQUIRE(ValidateHybridDBTransition(original));
    BOOST_REQUIRE(ValidateHybridDBTransition(alternate));

    // Reject invalid transitions without creating a journal.
    auto invalid = original;
    invalid.new_tip.SetNull();

    BOOST_CHECK(!BeginHybridTransition(db, invalid));

    BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                HybridStorageReadResult::MISSING);

    // Begin the first transition.
    BOOST_REQUIRE(BeginHybridTransition(db, original));

    BOOST_REQUIRE(ReadHybridTransition(db, loaded) ==
                  HybridStorageReadResult::FOUND);

    BOOST_CHECK(loaded.new_tip == new_tip);

    // Reject duplicate and alternate transitions.
    BOOST_CHECK(!BeginHybridTransition(db, original));
    BOOST_CHECK(!BeginHybridTransition(db, alternate));

    BOOST_REQUIRE(ReadHybridTransition(db, loaded) ==
                  HybridStorageReadResult::FOUND);

    BOOST_CHECK(loaded.old_tip == old_tip);
    BOOST_CHECK(loaded.new_tip == new_tip);

    // Preserve structurally invalid journals.
    BOOST_REQUIRE(db.Write(DB_HYBRID_TRANSITION, invalid));

    BOOST_CHECK(!BeginHybridTransition(db, alternate));

    BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                HybridStorageReadResult::INVALID);

    // Preserve truncated journals.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_TRANSITION, uint8_t{0}));

    BOOST_CHECK(!BeginHybridTransition(db, alternate));

    BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                HybridStorageReadResult::INVALID);

    uint8_t corrupted{255};

    BOOST_REQUIRE(db.Read(
        DB_HYBRID_TRANSITION, corrupted));

    BOOST_CHECK_EQUAL(corrupted, 0U);

    // Explicit test cleanup.
    {
        CDBBatch batch(db);

        StageHybridTransitionRemoval(batch);

        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    BOOST_CHECK(ReadHybridTransition(db, loaded) ==
                HybridStorageReadResult::MISSING);

    // A new transition can begin after journal removal.
    BOOST_REQUIRE(BeginHybridTransition(db, alternate));

    BOOST_REQUIRE(ReadHybridTransition(db, loaded) ==
                  HybridStorageReadResult::FOUND);

    BOOST_CHECK(loaded.new_tip == alternate_tip);
}

BOOST_FIXTURE_TEST_CASE(hybrid_recovery_marker_security, BasicTestingSetup)
{
    DBParams params{
        .path = m_args.GetDataDirNet() / "hybrid-recovery-markers",
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    constexpr uint8_t BEST{'B'};
    constexpr uint8_t HEADS{'H'};

    uint256 old_tip, new_tip, sentinel;

    old_tip.SetHex("9501");
    new_tip.SetHex("9502");
    sentinel.SetHex("9503");

    const auto check = [&](bool expected,
                           const uint256& expected_best,
                           const std::vector<uint256>& expected_heads)
    {
        CCoinsViewDB db(params, {});

        uint256 best = sentinel;
        std::vector<uint256> heads{sentinel};

        BOOST_CHECK_EQUAL(
            db.ReadRecoveryMarkers(best, heads),
            expected);

        if (expected) {
            BOOST_CHECK(best == expected_best);
            BOOST_CHECK(heads == expected_heads);
        } else {
            BOOST_CHECK(best == sentinel);
            BOOST_REQUIRE_EQUAL(heads.size(), 1U);
            BOOST_CHECK(heads.front() == sentinel);
        }
    };

    // Fresh database.
    check(true, uint256{}, {});

    // Valid clean database.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Write(BEST, old_tip));
    }

    check(true, old_tip, {});

    // Conflicting recovery markers.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Write(
            HEADS, std::vector<uint256>{new_tip, old_tip}));
    }

    check(false, uint256{}, {});

    // Valid interrupted flush.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Erase(BEST));
    }

    check(true, uint256{}, {new_tip, old_tip});

    // Valid interrupted initial flush.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Write(
            HEADS, std::vector<uint256>{new_tip, uint256{}}));
    }

    check(true, uint256{}, {new_tip, uint256{}});

    // Reject malformed recovery marker vectors.
    const std::vector<std::vector<uint256>> invalid_heads{
        {},
        {new_tip},
        {new_tip, old_tip, sentinel},
        {uint256{}, old_tip},
        {new_tip, new_tip}
    };

    for (const auto& invalid : invalid_heads) {
        {
            CDBWrapper db(params);
            BOOST_REQUIRE(db.Write(HEADS, invalid));
        }

        check(false, uint256{}, {});
    }

    // Reject truncated recovery marker.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Write(HEADS, uint8_t{2}));
    }

    check(false, uint256{}, {});

    // Reject null best block.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Erase(HEADS));
        BOOST_REQUIRE(db.Write(BEST, uint256{}));
    }

    check(false, uint256{}, {});

    // Reject truncated best block.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Write(BEST, uint8_t{1}));
    }

    check(false, uint256{}, {});

    // Restore valid clean database.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Write(BEST, new_tip));
    }

    check(true, new_tip, {});
}

BOOST_AUTO_TEST_CASE(hybrid_journal_recovery_security)
{
    using namespace Consensus::Hybrid;

    uint256 old_tip, new_tip, wrong_tip;

    old_tip.SetHex("9601");
    new_tip.SetHex("9602");
    wrong_tip.SetHex("9603");

    HybridDBTransition transition;
    transition.old_tip = old_tip;
    transition.new_tip = new_tip;

    BOOST_REQUIRE(ValidateHybridDBTransition(transition));

    // Correct interrupted database transition.
    BOOST_CHECK(CheckHybridJournalRecovery(
        transition, uint256{}, {new_tip, old_tip}));

    // Reject conflicting best block.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, old_tip, {new_tip, old_tip}));

    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, new_tip, {new_tip, old_tip}));

    // Reject missing recovery markers.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{}, {}));

    // Reject incomplete markers.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{}, {new_tip}));

    // Reject excessive markers.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{},
        {new_tip, old_tip, wrong_tip}));

    // Reject incorrect target.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{}, {wrong_tip, old_tip}));

    // Reject incorrect previous tip.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{}, {new_tip, wrong_tip}));

    // Reject reversed markers.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{}, {old_tip, new_tip}));

    // Reject identical markers.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{}, {new_tip, new_tip}));

    // Reject null target.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{}, {uint256{}, old_tip}));

    // Reject unexpected null previous tip.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        transition, uint256{}, {new_tip, uint256{}}));

    // Reject invalid journal.
    auto invalid = transition;
    invalid.new_tip.SetNull();

    BOOST_CHECK(!CheckHybridJournalRecovery(
        invalid, uint256{}, {new_tip, old_tip}));

    // Reject malformed staking snapshot.
    invalid = transition;
    invalid.next.height = 50000;

    BOOST_CHECK(!CheckHybridJournalRecovery(
        invalid, uint256{}, {new_tip, old_tip}));

    // Allow an interrupted initial database transition.
    auto initial = transition;
    initial.old_tip.SetNull();

    BOOST_CHECK(CheckHybridJournalRecovery(
        initial, uint256{}, {new_tip, uint256{}}));

    // Initial transition must not accept another old tip.
    BOOST_CHECK(!CheckHybridJournalRecovery(
        initial, uint256{}, {new_tip, old_tip}));
}

BOOST_AUTO_TEST_CASE(hybrid_atomic_completion_security)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = fs::path{"hybrid-atomic-completion-test"},
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = false
    };

    CDBWrapper db(params);

    uint256 old_tip, new_tip, obsolete;

    old_tip.SetHex("9701");
    new_tip.SetHex("9702");
    obsolete.SetHex("9703");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    HybridDBTransition transition;

    transition.old_tip = old_tip;
    transition.new_tip = new_tip;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);
    transition.removed_undo.push_back(obsolete);

    BOOST_REQUIRE(
        ValidateHybridDBTransition(transition));

    HeightBlockUndo obsolete_undo = undo;
    obsolete_undo.block = obsolete;

    // Prepare existing undo and recovery journal.
    {
        CDBBatch initial(db);

        BOOST_REQUIRE(StageHybridUndo(
            initial, obsolete, obsolete_undo));

        BOOST_REQUIRE(db.WriteBatch(initial, true));
    }

    BOOST_REQUIRE(
        BeginHybridTransition(db, transition));

    HeightStakeSnapshot snapshot;
    HeightBlockUndo loaded_undo;
    HybridDBTransition loaded_journal;

    BOOST_CHECK(
        ReadHybridSnapshot(db, snapshot) ==
        HybridStorageReadResult::MISSING);

    BOOST_CHECK(
        ReadHybridUndo(db, obsolete, loaded_undo) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(
        ReadHybridTransition(db, loaded_journal) ==
        HybridStorageReadResult::FOUND);

    // Reject malformed completion.
    {
        auto invalid = transition;
        invalid.new_tip.SetNull();

        CDBBatch rejected(db);

        BOOST_CHECK(!StageHybridTransitionCompletion(
            rejected, invalid));
    }

    // Discard an uncommitted completion batch.
    {
        CDBBatch abandoned(db);

        BOOST_REQUIRE(StageHybridTransitionCompletion(
            abandoned, transition));
    }

    BOOST_CHECK(
        ReadHybridTransition(db, loaded_journal) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(
        ReadHybridSnapshot(db, snapshot) ==
        HybridStorageReadResult::MISSING);

    // Prepare final atomic completion.
    CDBBatch completion(db);

    BOOST_REQUIRE(StageHybridTransitionCompletion(
        completion, transition));

    // Changes must not be visible before commit.
    BOOST_CHECK(
        ReadHybridSnapshot(db, snapshot) ==
        HybridStorageReadResult::MISSING);

    BOOST_CHECK(
        ReadHybridUndo(db, new_tip, loaded_undo) ==
        HybridStorageReadResult::MISSING);

    BOOST_CHECK(
        ReadHybridUndo(db, obsolete, loaded_undo) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(
        ReadHybridTransition(db, loaded_journal) ==
        HybridStorageReadResult::FOUND);

    // Commit all changes together.
    BOOST_REQUIRE(db.WriteBatch(completion, true));

    BOOST_REQUIRE(
        ReadHybridSnapshot(db, snapshot) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(snapshot.tip == new_tip);
    BOOST_CHECK_EQUAL(snapshot.height, 50000U);

    BOOST_REQUIRE(
        ReadHybridUndo(db, new_tip, loaded_undo) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(loaded_undo.block == new_tip);

    BOOST_CHECK(
        ReadHybridUndo(db, obsolete, loaded_undo) ==
        HybridStorageReadResult::MISSING);

    BOOST_CHECK(
        ReadHybridTransition(db, loaded_journal) ==
        HybridStorageReadResult::MISSING);
}

BOOST_FIXTURE_TEST_CASE(hybrid_atomic_completion_disk_recovery, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = m_args.GetDataDirNet() / "hybrid-atomic-recovery",
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    uint256 old_tip, new_tip, obsolete;

    old_tip.SetHex("9801");
    new_tip.SetHex("9802");
    obsolete.SetHex("9803");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    HybridDBTransition transition;

    transition.old_tip = old_tip;
    transition.new_tip = new_tip;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);
    transition.removed_undo.push_back(obsolete);

    BOOST_REQUIRE(ValidateHybridDBTransition(transition));

    // Persist the pending recovery journal.
    {
        CDBWrapper db(params);

        HeightBlockUndo obsolete_undo = undo;
        obsolete_undo.block = obsolete;

        CDBBatch initial(db);

        BOOST_REQUIRE(StageHybridUndo(
            initial, obsolete, obsolete_undo));

        BOOST_REQUIRE(db.WriteBatch(initial, true));

        BOOST_REQUIRE(BeginHybridTransition(
            db, transition));

        // Simulate abandonment before final commit.
        CDBBatch abandoned(db);

        BOOST_REQUIRE(StageHybridTransitionCompletion(
            abandoned, transition));
    }

    // Reopen and verify pending recovery state.
    {
        CDBWrapper db(params);

        HybridDBTransition recovered;
        HeightStakeSnapshot snapshot;
        HeightBlockUndo loaded_undo;

        BOOST_REQUIRE(
            ReadHybridTransition(db, recovered) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(recovered.old_tip == old_tip);
        BOOST_CHECK(recovered.new_tip == new_tip);

        BOOST_CHECK(
            ReadHybridSnapshot(db, snapshot) ==
            HybridStorageReadResult::MISSING);

        BOOST_CHECK(
            ReadHybridUndo(db, new_tip, loaded_undo) ==
            HybridStorageReadResult::MISSING);

        BOOST_CHECK(
            ReadHybridUndo(db, obsolete, loaded_undo) ==
            HybridStorageReadResult::FOUND);

        // Complete the recovered transition.
        CDBBatch completion(db);

        BOOST_REQUIRE(StageHybridTransitionCompletion(
            completion, recovered));

        BOOST_REQUIRE(db.WriteBatch(completion, true));
    }

    // Reopen and verify durable completion.
    {
        CDBWrapper db(params);

        HeightStakeSnapshot snapshot;
        HeightBlockUndo loaded_undo;
        HybridDBTransition recovered;

        BOOST_REQUIRE(
            ReadHybridSnapshot(db, snapshot) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(snapshot.tip == new_tip);
        BOOST_CHECK_EQUAL(snapshot.height, 50000U);

        BOOST_REQUIRE(
            ReadHybridUndo(db, new_tip, loaded_undo) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(loaded_undo.block == new_tip);

        BOOST_CHECK(
            ReadHybridUndo(db, obsolete, loaded_undo) ==
            HybridStorageReadResult::MISSING);

        BOOST_CHECK(
            ReadHybridTransition(db, recovered) ==
            HybridStorageReadResult::MISSING);
    }
}

BOOST_FIXTURE_TEST_CASE(hybrid_utxo_journal_security, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = m_args.GetDataDirNet() / "hybrid-utxo-journal-security",
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    uint256 old_tip, new_tip;

    old_tip.SetHex("9901");
    new_tip.SetHex("9902");

    // Ordinary writes succeed without a journal.
    {
        CCoinsViewDB db(params, {});
        CCoinsViewCache cache(&db);

        cache.SetBestBlock(old_tip);
        BOOST_REQUIRE(cache.Flush());
        BOOST_CHECK(db.GetBestBlock() == old_tip);
        BOOST_CHECK(db.GetHeadBlocks().empty());
    }

    HybridDBTransition transition;
    transition.old_tip = old_tip;
    transition.new_tip = new_tip;

    // Persist a valid pending recovery journal.
    {
        CDBWrapper db(params);

        BOOST_REQUIRE(BeginHybridTransition(db, transition));
    }

    // Reject ordinary writes while recovery is pending.
    {
        CCoinsViewDB db(params, {});
        CCoinsViewCache cache(&db);

        cache.SetBestBlock(new_tip);
        BOOST_CHECK(!cache.Flush());
        BOOST_CHECK(db.GetBestBlock() == old_tip);
        BOOST_CHECK(db.GetHeadBlocks().empty());

    }

    // Confirm the rejected write preserved the journal.
    {
        CDBWrapper db(params);
        HybridDBTransition loaded;

        BOOST_REQUIRE(ReadHybridTransition(db, loaded)
            == HybridStorageReadResult::FOUND);

        BOOST_CHECK(loaded.old_tip == old_tip);
        BOOST_CHECK(loaded.new_tip == new_tip);

        // Replace with a malformed journal.
        BOOST_REQUIRE(db.Write(
            DB_HYBRID_TRANSITION, uint8_t{0}));
    }

    // Malformed journals must also block ordinary writes.
    {
        CCoinsViewDB db(params, {});
        CCoinsViewCache cache(&db);

        cache.SetBestBlock(new_tip);
        BOOST_CHECK(!cache.Flush());
        BOOST_CHECK(db.GetBestBlock() == old_tip);
        BOOST_CHECK(db.GetHeadBlocks().empty());
    }

    // Explicit removal in this isolated test database.
    {
        CDBWrapper db(params);
        CDBBatch batch(db);

        StageHybridTransitionRemoval(batch);

        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    // Ordinary writes resume after journal removal.
    {
        CCoinsViewDB db(params, {});
        CCoinsViewCache cache(&db);

        cache.SetBestBlock(new_tip);
        BOOST_REQUIRE(cache.Flush());
        BOOST_CHECK(db.GetBestBlock() == new_tip);
        BOOST_CHECK(db.GetHeadBlocks().empty());
    }
}

BOOST_AUTO_TEST_CASE(hybrid_strict_db_reader_security)
{
    DBParams params{
        .path = fs::path{"hybrid-strict-reader-test"},
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = true
    };

    CDBWrapper db(params);

    constexpr uint8_t key{'T'};

    uint256 expected;
    uint256 sentinel;
    uint256 output;

    expected.SetHex("50000");
    sentinel.SetHex("99999");

    // Missing record must not modify output.
    output = sentinel;

    BOOST_CHECK(!db.ReadExact(key, output));
    BOOST_CHECK(output == sentinel);

    // Correctly serialized record must be accepted.
    BOOST_REQUIRE(db.Write(key, expected));

    BOOST_REQUIRE(db.ReadExact(key, output));
    BOOST_CHECK(output == expected);

    // Reject truncated records.
    BOOST_REQUIRE(db.Write(key, uint8_t{1}));

    output = sentinel;

    BOOST_CHECK(!db.ReadExact(key, output));
    BOOST_CHECK(output == sentinel);

    // Reject otherwise valid records with trailing bytes.
    BOOST_REQUIRE(db.Write(
        key, std::make_pair(expected, uint8_t{42})));

    output = sentinel;

    BOOST_CHECK(!db.ReadExact(key, output));
    BOOST_CHECK(output == sentinel);

    // Existing ordinary reader retains compatibility.
    BOOST_REQUIRE(db.Read(key, output));
    BOOST_CHECK(output == expected);

    // Restore valid record.
    BOOST_REQUIRE(db.Write(key, expected));

    BOOST_REQUIRE(db.ReadExact(key, output));
    BOOST_CHECK(output == expected);

    // Verify strict reading of recovery marker vectors.
    const std::vector<uint256> heads{expected, sentinel};

    BOOST_REQUIRE(db.Write(key, heads));

    std::vector<uint256> decoded;

    BOOST_REQUIRE(db.ReadExact(key, decoded));
    BOOST_CHECK(decoded == heads);

    // Reject trailing bytes on vector records.
    BOOST_REQUIRE(db.Write(
        key, std::make_pair(heads, uint8_t{99})));

    decoded = {sentinel};

    BOOST_CHECK(!db.ReadExact(key, decoded));
    BOOST_REQUIRE_EQUAL(decoded.size(), 1U);
    BOOST_CHECK(decoded[0] == sentinel);

    // Verify deleted records are rejected.
    BOOST_REQUIRE(db.Erase(key));

    output = sentinel;

    BOOST_CHECK(!db.ReadExact(key, output));
    BOOST_CHECK(output == sentinel);
}

BOOST_FIXTURE_TEST_CASE(hybrid_strict_integration_security, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = m_args.GetDataDirNet() / "hybrid-strict-integration",
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = true
    };

    uint256 old_tip;
    uint256 new_tip;

    old_tip.SetHex("50001");
    new_tip.SetHex("50002");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    const auto snapshot = ledger.Snapshot();

    HybridDBTransition transition;
    transition.old_tip = old_tip;
    transition.new_tip = new_tip;
    transition.next = snapshot;
    transition.added_undo.push_back(undo);

    BOOST_REQUIRE(ValidateHybridDBTransition(transition));

    const auto undo_key =
        std::make_pair(DB_HYBRID_UNDO, new_tip);

    constexpr uint8_t BEST{'B'};
    constexpr uint8_t HEADS{'H'};
    constexpr uint8_t EXTRA{42};

    {
        CDBWrapper db(params);

        HeightStakeSnapshot decoded_snapshot;
        HeightBlockUndo decoded_undo;
        HybridDBTransition decoded_transition;

        BOOST_REQUIRE(db.Write(
            DB_HYBRID_SNAPSHOT, snapshot));

        BOOST_REQUIRE(db.Write(
            undo_key, undo));

        BOOST_REQUIRE(db.Write(
            DB_HYBRID_TRANSITION, transition));

        BOOST_CHECK(ReadHybridSnapshot(
            db, decoded_snapshot) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(ReadHybridUndo(
            db, new_tip, decoded_undo) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(ReadHybridTransition(
            db, decoded_transition) ==
            HybridStorageReadResult::FOUND);

        // Reject snapshot records with trailing bytes.
        BOOST_REQUIRE(db.Write(
            DB_HYBRID_SNAPSHOT,
            std::make_pair(snapshot, EXTRA)));

        BOOST_CHECK(ReadHybridSnapshot(
            db, decoded_snapshot) ==
            HybridStorageReadResult::INVALID);

        BOOST_CHECK(decoded_snapshot.tip == new_tip);

        // Reject undo records with trailing bytes.
        BOOST_REQUIRE(db.Write(
            undo_key,
            std::make_pair(undo, EXTRA)));

        BOOST_CHECK(ReadHybridUndo(
            db, new_tip, decoded_undo) ==
            HybridStorageReadResult::INVALID);

        BOOST_CHECK(decoded_undo.block == new_tip);

        // Reject journal records with trailing bytes.
        BOOST_REQUIRE(db.Write(
            DB_HYBRID_TRANSITION,
            std::make_pair(transition, EXTRA)));

        BOOST_CHECK(ReadHybridTransition(
            db, decoded_transition) ==
            HybridStorageReadResult::INVALID);

        BOOST_CHECK(decoded_transition.new_tip == new_tip);

        // Reject best-block records with trailing bytes.
        BOOST_REQUIRE(db.Write(
            BEST, std::make_pair(old_tip, EXTRA)));
    }

    {
        CCoinsViewDB db(params, {});

        uint256 best = new_tip;
        std::vector<uint256> heads{new_tip};

        BOOST_CHECK(!db.ReadRecoveryMarkers(best, heads));

        BOOST_CHECK(best == new_tip);
        BOOST_REQUIRE_EQUAL(heads.size(), 1U);
        BOOST_CHECK(heads[0] == new_tip);
    }

    {
        CDBWrapper db(params);

        BOOST_REQUIRE(db.Erase(BEST));

        const std::vector<uint256> heads{
            new_tip, old_tip};

        // Reject interrupted-transition markers
        // containing trailing bytes.
        BOOST_REQUIRE(db.Write(
            HEADS, std::make_pair(heads, EXTRA)));
    }

    {
        CCoinsViewDB db(params, {});

        uint256 best = old_tip;
        std::vector<uint256> heads{old_tip};

        BOOST_CHECK(!db.ReadRecoveryMarkers(best, heads));

        BOOST_CHECK(best == old_tip);
        BOOST_REQUIRE_EQUAL(heads.size(), 1U);
        BOOST_CHECK(heads[0] == old_tip);
    }

    {
        CDBWrapper db(params);

        BOOST_REQUIRE(db.Write(
            HEADS,
            std::vector<uint256>{new_tip, old_tip}));
    }

    {
        CCoinsViewDB db(params, {});

        uint256 best;
        std::vector<uint256> heads;

        BOOST_REQUIRE(db.ReadRecoveryMarkers(best, heads));

        BOOST_CHECK(best.IsNull());
        BOOST_REQUIRE_EQUAL(heads.size(), 2U);
        BOOST_CHECK(heads[0] == new_tip);
        BOOST_CHECK(heads[1] == old_tip);
    }
}

BOOST_AUTO_TEST_CASE(hybrid_utxo_atomic_start_security)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = fs::path{"hybrid-utxo-atomic-start"},
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = true
    };

    CDBWrapper db(params);

    uint256 old_tip;
    uint256 new_tip;
    uint256 wrong_tip;

    old_tip.SetHex("49999");
    new_tip.SetHex("50000");
    wrong_tip.SetHex("99999");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    HybridDBTransition transition;
    transition.old_tip = old_tip;
    transition.new_tip = new_tip;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    BOOST_REQUIRE(ValidateHybridDBTransition(transition));

    // Reject missing previous UTXO tip.
    BOOST_CHECK(!BeginHybridUTXOTransition(db, transition));

    BOOST_CHECK(!db.Exists(DB_HYBRID_TRANSITION));
    BOOST_CHECK(!db.Exists(DB_HYBRID_UTXO_HEADS));

    // Reject incorrect previous UTXO tip.
    BOOST_REQUIRE(db.Write(DB_HYBRID_UTXO_BEST, wrong_tip));

    BOOST_CHECK(!BeginHybridUTXOTransition(db, transition));

    uint256 best;

    BOOST_REQUIRE(db.ReadExact(DB_HYBRID_UTXO_BEST, best));
    BOOST_CHECK(best == wrong_tip);

    // Reject malformed best-block records.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_UTXO_BEST,
        std::make_pair(old_tip, uint8_t{42})));

    BOOST_CHECK(!BeginHybridUTXOTransition(db, transition));

    BOOST_REQUIRE(db.Write(DB_HYBRID_UTXO_BEST, old_tip));

    // Reject existing recovery markers.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_UTXO_HEADS,
        std::vector<uint256>{new_tip, old_tip}));

    BOOST_CHECK(!BeginHybridUTXOTransition(db, transition));

    BOOST_REQUIRE(db.Erase(DB_HYBRID_UTXO_HEADS));

    // Reject an existing malformed journal.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_TRANSITION, uint8_t{0}));

    BOOST_CHECK(!BeginHybridUTXOTransition(db, transition));

    BOOST_REQUIRE(db.Erase(DB_HYBRID_TRANSITION));

    // Reject an invalid transition.
    auto invalid = transition;
    invalid.new_tip.SetNull();

    BOOST_CHECK(!BeginHybridUTXOTransition(db, invalid));

    // Reject unexpected persisted staking state.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_SNAPSHOT, transition.next));

    BOOST_CHECK(!BeginHybridUTXOTransition(db, transition));

    BOOST_REQUIRE(db.Erase(DB_HYBRID_SNAPSHOT));

    // Verify rejection did not modify the clean markers.
    BOOST_REQUIRE(db.ReadExact(DB_HYBRID_UTXO_BEST, best));
    BOOST_CHECK(best == old_tip);

    BOOST_CHECK(!db.Exists(DB_HYBRID_TRANSITION));
    BOOST_CHECK(!db.Exists(DB_HYBRID_UTXO_HEADS));

    // Start a valid atomic transition.
    BOOST_REQUIRE(BeginHybridUTXOTransition(db, transition));

    BOOST_CHECK(!db.Exists(DB_HYBRID_UTXO_BEST));
    BOOST_CHECK(db.Exists(DB_HYBRID_UTXO_HEADS));
    BOOST_CHECK(db.Exists(DB_HYBRID_TRANSITION));

    std::vector<uint256> heads;

    BOOST_REQUIRE(db.ReadExact(DB_HYBRID_UTXO_HEADS, heads));

    BOOST_REQUIRE_EQUAL(heads.size(), 2U);
    BOOST_CHECK(heads[0] == new_tip);
    BOOST_CHECK(heads[1] == old_tip);

    HybridDBTransition restored;

    BOOST_REQUIRE(
        ReadHybridTransition(db, restored) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(restored.old_tip == old_tip);
    BOOST_CHECK(restored.new_tip == new_tip);

    BOOST_CHECK(CheckHybridJournalRecovery(
        restored, uint256{}, heads));

    // The staking snapshot must not advance prematurely.
    BOOST_CHECK(!db.Exists(DB_HYBRID_SNAPSHOT));

    // Prevent a second transition from overwriting recovery.
    BOOST_CHECK(!BeginHybridUTXOTransition(db, transition));

    BOOST_REQUIRE(
        ReadHybridTransition(db, restored) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(restored.new_tip == new_tip);
}

BOOST_AUTO_TEST_CASE(hybrid_utxo_atomic_completion_security)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = fs::path{"hybrid-utxo-atomic-completion"},
        .cache_bytes = 1 << 20,
        .memory_only = true,
        .wipe_data = false,
        .obfuscate = true
    };

    CDBWrapper db(params);

    uint256 old_tip;
    uint256 new_tip;
    uint256 wrong_tip;

    old_tip.SetHex("49999");
    new_tip.SetHex("50000");
    wrong_tip.SetHex("99999");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    HybridDBTransition transition;

    transition.old_tip = old_tip;
    transition.new_tip = new_tip;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    BOOST_REQUIRE(ValidateHybridDBTransition(transition));

    BOOST_REQUIRE(db.Write(
        DB_HYBRID_UTXO_BEST, old_tip));

    // Completion without a pending journal must fail.
    {
        CDBBatch batch(db);

        BOOST_CHECK(!StageHybridUTXOCompletion(
            db, batch, transition));
    }

    BOOST_REQUIRE(BeginHybridUTXOTransition(
        db, transition));

    // Reject a different transition.
    {
        auto wrong = transition;
        wrong.new_tip = wrong_tip;
        wrong.next.tip = wrong_tip;

        CDBBatch batch(db);

        BOOST_CHECK(!StageHybridUTXOCompletion(
            db, batch, wrong));
    }

    // Reject conflicting best-block marker.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_UTXO_BEST, old_tip));

    {
        CDBBatch batch(db);

        BOOST_CHECK(!StageHybridUTXOCompletion(
            db, batch, transition));
    }

    BOOST_REQUIRE(db.Erase(DB_HYBRID_UTXO_BEST));

    // Reject incorrect recovery heads.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_UTXO_HEADS,
        std::vector<uint256>{wrong_tip, old_tip}));

    {
        CDBBatch batch(db);

        BOOST_CHECK(!StageHybridUTXOCompletion(
            db, batch, transition));
    }

    // Restore correct recovery heads.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_UTXO_HEADS,
        std::vector<uint256>{new_tip, old_tip}));

    // Reject unexpected previous staking state.
    BOOST_REQUIRE(db.Write(
        DB_HYBRID_SNAPSHOT, transition.next));

    {
        CDBBatch batch(db);

        BOOST_CHECK(!StageHybridUTXOCompletion(
            db, batch, transition));
    }

    BOOST_REQUIRE(db.Erase(DB_HYBRID_SNAPSHOT));

    // Abandon a staged completion without committing.
    {
        CDBBatch batch(db);

        BOOST_REQUIRE(StageHybridUTXOCompletion(
            db, batch, transition));
    }

    BOOST_CHECK(db.Exists(DB_HYBRID_TRANSITION));
    BOOST_CHECK(db.Exists(DB_HYBRID_UTXO_HEADS));
    BOOST_CHECK(!db.Exists(DB_HYBRID_UTXO_BEST));
    BOOST_CHECK(!db.Exists(DB_HYBRID_SNAPSHOT));

    // Commit the complete transition atomically.
    {
        CDBBatch batch(db);

        BOOST_REQUIRE(StageHybridUTXOCompletion(
            db, batch, transition));

        BOOST_REQUIRE(db.WriteBatch(batch, true));
    }

    // Verify finalized UTXO best block.
    uint256 best;

    BOOST_REQUIRE(db.ReadExact(
        DB_HYBRID_UTXO_BEST, best));

    BOOST_CHECK(best == new_tip);

    // Recovery markers must be removed.
    BOOST_CHECK(!db.Exists(DB_HYBRID_UTXO_HEADS));
    BOOST_CHECK(!db.Exists(DB_HYBRID_TRANSITION));

    // Verify committed staking snapshot.
    HeightStakeSnapshot snapshot;

    BOOST_REQUIRE(
        ReadHybridSnapshot(db, snapshot) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(snapshot.tip == new_tip);
    BOOST_CHECK_EQUAL(snapshot.height, 50000U);
    BOOST_CHECK(snapshot.initialized);

    // Verify committed undo record.
    HeightBlockUndo restored;

    BOOST_REQUIRE(
        ReadHybridUndo(db, new_tip, restored) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(restored.block == new_tip);

    // Completed transitions cannot be finalized twice.
    {
        CDBBatch batch(db);

        BOOST_CHECK(!StageHybridUTXOCompletion(
            db, batch, transition));
    }
}

BOOST_FIXTURE_TEST_CASE(
    hybrid_utxo_atomic_completion_disk_recovery,
    BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = m_args.GetDataDirNet() /
                "hybrid-utxo-completion-disk",
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = true
    };

    uint256 old_tip;
    uint256 new_tip;

    old_tip.SetHex("49999");
    new_tip.SetHex("50000");

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    HybridDBTransition transition;

    transition.old_tip = old_tip;
    transition.new_tip = new_tip;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    BOOST_REQUIRE(
        ValidateHybridDBTransition(transition));

    // Start a durable transition.
    {
        CDBWrapper db(params);

        BOOST_REQUIRE(db.Write(
            DB_HYBRID_UTXO_BEST, old_tip, true));

        BOOST_REQUIRE(
            BeginHybridUTXOTransition(db, transition));

        // Simulate interruption before final commit.
        CDBBatch abandoned(db);

        BOOST_REQUIRE(StageHybridUTXOCompletion(
            db, abandoned, transition));
    }

    // Reopen and verify pending recovery.
    {
        CDBWrapper db(params);

        BOOST_CHECK(!db.Exists(DB_HYBRID_UTXO_BEST));

        std::vector<uint256> heads;

        BOOST_REQUIRE(db.ReadExact(
            DB_HYBRID_UTXO_HEADS, heads));

        HybridDBTransition recovered;

        BOOST_REQUIRE(
            ReadHybridTransition(db, recovered) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(CheckHybridJournalRecovery(
            recovered, uint256{}, heads));

        BOOST_CHECK(recovered.old_tip == old_tip);
        BOOST_CHECK(recovered.new_tip == new_tip);

        BOOST_CHECK(!db.Exists(DB_HYBRID_SNAPSHOT));

        HeightBlockUndo stored_undo;

        BOOST_CHECK(
            ReadHybridUndo(db, new_tip, stored_undo) ==
            HybridStorageReadResult::MISSING);

        CDBBatch completion(db);

        BOOST_REQUIRE(StageHybridUTXOCompletion(
            db, completion, recovered));

        BOOST_REQUIRE(db.WriteBatch(completion, true));
    }

    // Reopen again and verify durable completion.
    {
        CDBWrapper db(params);

        uint256 best;

        BOOST_REQUIRE(db.ReadExact(
            DB_HYBRID_UTXO_BEST, best));

        BOOST_CHECK(best == new_tip);

        BOOST_CHECK(!db.Exists(DB_HYBRID_UTXO_HEADS));
        BOOST_CHECK(!db.Exists(DB_HYBRID_TRANSITION));

        HeightStakeSnapshot snapshot;

        BOOST_REQUIRE(
            ReadHybridSnapshot(db, snapshot) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(snapshot.initialized);
        BOOST_CHECK(snapshot.tip == new_tip);
        BOOST_CHECK_EQUAL(snapshot.height, 50000U);

        HeightBlockUndo stored_undo;

        BOOST_REQUIRE(
            ReadHybridUndo(db, new_tip, stored_undo) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(stored_undo.block == new_tip);

        // Completed transitions cannot be repeated.
        CDBBatch duplicate(db);

        BOOST_CHECK(!StageHybridUTXOCompletion(
            db, duplicate, transition));
    }
}

BOOST_FIXTURE_TEST_CASE(hybrid_utxo_journal_reader_security, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    DBParams params{
        .path = m_args.GetDataDirNet() / "hybrid-journal-reader",
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = true
    };

    uint256 old_tip;
    uint256 new_tip;
    uint256 sentinel;

    old_tip.SetHex("49999");
    new_tip.SetHex("50000");
    sentinel.SetHex("99999");

    HybridDBTransition transition;
    transition.old_tip = old_tip;
    transition.new_tip = new_tip;

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    HybridDBTransition output;
    output.new_tip = sentinel;

    // Missing journal must preserve output.
    {
        CCoinsViewDB db(params, {});

        BOOST_CHECK(!db.HasPendingHybridTransition());

        BOOST_CHECK(
            db.ReadPendingHybridTransition(output) ==
            HybridStorageReadResult::MISSING);

        BOOST_CHECK(output.new_tip == sentinel);
    }

    // Persist a valid journal.
    {
        CDBWrapper db(params);
        BOOST_REQUIRE(BeginHybridTransition(db, transition));
    }

    // Read through the production database interface.
    {
        CCoinsViewDB db(params, {});

        BOOST_CHECK(db.HasPendingHybridTransition());

        BOOST_REQUIRE(
            db.ReadPendingHybridTransition(output) ==
            HybridStorageReadResult::FOUND);

        BOOST_CHECK(output.old_tip == old_tip);
        BOOST_CHECK(output.new_tip == new_tip);
        BOOST_CHECK(output.next.tip == new_tip);
        BOOST_CHECK_EQUAL(output.next.height, 50000U);
        BOOST_REQUIRE_EQUAL(output.added_undo.size(), 1U);
        BOOST_CHECK(output.added_undo[0].block == new_tip);
    }

    // Reject a truncated journal.
    {
        CDBWrapper db(params);

        BOOST_REQUIRE(db.Write(
            DB_HYBRID_TRANSITION, uint8_t{0}, true));
    }

    {
        CCoinsViewDB db(params, {});

        output.new_tip = sentinel;

        BOOST_CHECK(db.HasPendingHybridTransition());

        BOOST_CHECK(
            db.ReadPendingHybridTransition(output) ==
            HybridStorageReadResult::INVALID);

        BOOST_CHECK(output.new_tip == sentinel);
    }

    // Reject trailing bytes.
    {
        CDBWrapper db(params);

        BOOST_REQUIRE(db.Write(
            DB_HYBRID_TRANSITION,
            std::make_pair(transition, uint8_t{42}),
            true));
    }

    {
        CCoinsViewDB db(params, {});

        BOOST_CHECK(db.HasPendingHybridTransition());

        BOOST_CHECK(
            db.ReadPendingHybridTransition(output) ==
            HybridStorageReadResult::INVALID);

        BOOST_CHECK(output.new_tip == sentinel);
    }
}

BOOST_AUTO_TEST_CASE(hybrid_recovery_history_security)
{
    using namespace Consensus::Hybrid;

    uint256 old_tip;
    uint256 new_tip;
    uint256 wrong_tip;

    old_tip.SetHex("49999");
    new_tip.SetHex("50000");
    wrong_tip.SetHex("99999");

    CBlockIndex old_index;
    CBlockIndex new_index;

    old_index.phashBlock = &old_tip;
    old_index.nHeight = 49999;
    old_index.nStatus = BLOCK_VALID_SCRIPTS;

    new_index.phashBlock = &new_tip;
    new_index.nHeight = 50000;
    new_index.nStatus = BLOCK_VALID_SCRIPTS;
    new_index.pprev = &old_index;

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, new_tip, 50000, {}, undo));

    HybridDBTransition transition;

    transition.old_tip = old_tip;
    transition.new_tip = new_tip;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    BOOST_REQUIRE(ValidateHybridDBTransition(transition));

    BOOST_CHECK(IsValidatedRecoveryBlock(&old_index));
    BOOST_CHECK(IsValidatedRecoveryBlock(&new_index));

    BOOST_CHECK(CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    // Reject missing block indexes.
    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, nullptr, &new_index));

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, nullptr));

    // Reject insufficient validation.
    new_index.nStatus = BLOCK_VALID_TRANSACTIONS;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    // Reject assumed-valid blocks.
    new_index.nStatus =
        BLOCK_VALID_SCRIPTS | BLOCK_ASSUMED_VALID;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    // Reject failed blocks.
    new_index.nStatus =
        BLOCK_VALID_SCRIPTS | BLOCK_FAILED_VALID;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    new_index.nStatus = BLOCK_VALID_SCRIPTS;

    // Reject incorrect block hashes.
    new_index.phashBlock = &wrong_tip;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    new_index.phashBlock = &new_tip;

    old_index.phashBlock = &wrong_tip;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    old_index.phashBlock = &old_tip;

    // Reject incorrect snapshot heights.
    new_index.nHeight = 50001;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    // Reject negative block heights.
    new_index.nHeight = -1;

    BOOST_CHECK(!IsValidatedRecoveryBlock(&new_index));

    new_index.nHeight = 50000;

    // Reject invalid transition records.
    auto invalid = transition;
    invalid.new_tip.SetNull();

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        invalid, &old_index, &new_index));

    // Confirm valid recovery remains accepted.
    BOOST_CHECK(CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));
}

BOOST_AUTO_TEST_CASE(hybrid_recovery_ancestry_security)
{
    using namespace Consensus::Hybrid;

    LOCK(cs_main);

    CBlockIndex ancestor;
    CBlockIndex old_one;
    CBlockIndex old_two;
    CBlockIndex new_one;
    CBlockIndex new_two;
    CBlockIndex new_three;

    ancestor.nHeight = 49999;
    ancestor.nStatus = BLOCK_VALID_SCRIPTS;

    const auto initialize = [](
        CBlockIndex& index,
        CBlockIndex& parent)
    {
        index.nHeight = parent.nHeight + 1;
        index.nStatus = BLOCK_VALID_SCRIPTS;
        index.pprev = &parent;
    };

    initialize(old_one, ancestor);
    initialize(old_two, old_one);

    initialize(new_one, ancestor);
    initialize(new_two, new_one);
    initialize(new_three, new_two);

    HybridRecoveryPath path;

    // Forward recovery.
    BOOST_REQUIRE(BuildHybridRecoveryPath(
        &ancestor, &new_three, path));

    BOOST_CHECK(path.ancestor == &ancestor);
    BOOST_CHECK(path.disconnect.empty());
    BOOST_REQUIRE_EQUAL(path.connect.size(), 3U);
    BOOST_CHECK(path.connect[0] == &new_one);
    BOOST_CHECK(path.connect[1] == &new_two);
    BOOST_CHECK(path.connect[2] == &new_three);

    // Backward recovery.
    BOOST_REQUIRE(BuildHybridRecoveryPath(
        &old_two, &ancestor, path));

    BOOST_CHECK(path.ancestor == &ancestor);
    BOOST_CHECK(path.connect.empty());
    BOOST_REQUIRE_EQUAL(path.disconnect.size(), 2U);
    BOOST_CHECK(path.disconnect[0] == &old_two);
    BOOST_CHECK(path.disconnect[1] == &old_one);

    // Competing blockchain branches.
    BOOST_REQUIRE(BuildHybridRecoveryPath(
        &old_two, &new_three, path));

    BOOST_CHECK(path.ancestor == &ancestor);

    BOOST_REQUIRE_EQUAL(path.disconnect.size(), 2U);
    BOOST_CHECK(path.disconnect[0] == &old_two);
    BOOST_CHECK(path.disconnect[1] == &old_one);

    BOOST_REQUIRE_EQUAL(path.connect.size(), 3U);
    BOOST_CHECK(path.connect[0] == &new_one);
    BOOST_CHECK(path.connect[1] == &new_two);
    BOOST_CHECK(path.connect[2] == &new_three);

    // Reject missing endpoints.
    BOOST_CHECK(!BuildHybridRecoveryPath(
        nullptr, &new_three, path));

    BOOST_CHECK(!BuildHybridRecoveryPath(
        &old_two, nullptr, path));

    // Reject missing parent.
    new_two.pprev = nullptr;

    BOOST_CHECK(!BuildHybridRecoveryPath(
        &old_two, &new_three, path));

    new_two.pprev = &new_one;

    // Reject incorrect parent height.
    new_one.nHeight--;

    BOOST_CHECK(!BuildHybridRecoveryPath(
        &old_two, &new_three, path));

    new_one.nHeight++;

    // Reject insufficiently validated parent.
    new_one.nStatus = BLOCK_VALID_TRANSACTIONS;

    BOOST_CHECK(!BuildHybridRecoveryPath(
        &old_two, &new_three, path));

    // Reject assumed-valid parent.
    new_one.nStatus =
        BLOCK_VALID_SCRIPTS | BLOCK_ASSUMED_VALID;

    BOOST_CHECK(!BuildHybridRecoveryPath(
        &old_two, &new_three, path));

    new_one.nStatus = BLOCK_VALID_SCRIPTS;

    // Reject invalid common ancestor.
    ancestor.nStatus = BLOCK_VALID_TRANSACTIONS;

    BOOST_CHECK(!BuildHybridRecoveryPath(
        &old_two, &new_three, path));

    ancestor.nStatus = BLOCK_VALID_SCRIPTS;

    // Failed recovery must preserve previous output.
    BOOST_CHECK(path.ancestor == &ancestor);
    BOOST_REQUIRE_EQUAL(path.disconnect.size(), 2U);
    BOOST_REQUIRE_EQUAL(path.connect.size(), 3U);
    BOOST_CHECK(path.disconnect[0] == &old_two);
    BOOST_CHECK(path.connect[2] == &new_three);

    // Reject unrelated chains.
    CBlockIndex unrelated;
    unrelated.nHeight = 49999;
    unrelated.nStatus = BLOCK_VALID_SCRIPTS;

    BOOST_CHECK(!BuildHybridRecoveryPath(
        &old_two, &unrelated, path));

    // Identical endpoints require no changes.
    BOOST_REQUIRE(BuildHybridRecoveryPath(
        &old_two, &old_two, path));

    BOOST_CHECK(path.ancestor == &old_two);
    BOOST_CHECK(path.disconnect.empty());
    BOOST_CHECK(path.connect.empty());
}

BOOST_AUTO_TEST_CASE(hybrid_recovery_undo_path_security)
{
    using namespace Consensus::Hybrid;

    LOCK(cs_main);

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    uint256 h0, h1, h2, h3;
    h0.SetHex("49999");
    h1.SetHex("50000");
    h2.SetHex("50001");
    h3.SetHex("60000");

    CBlockIndex ancestor;
    CBlockIndex first;
    CBlockIndex second;
    CBlockIndex alternate;

    ancestor.phashBlock = &h0;
    ancestor.nHeight = 49999;
    ancestor.nStatus = BLOCK_VALID_SCRIPTS;

    first.phashBlock = &h1;
    first.nHeight = 50000;
    first.nStatus = BLOCK_VALID_SCRIPTS;
    first.pprev = &ancestor;

    second.phashBlock = &h2;
    second.nHeight = 50001;
    second.nStatus = BLOCK_VALID_SCRIPTS;
    second.pprev = &first;

    alternate.phashBlock = &h3;
    alternate.nHeight = 50000;
    alternate.nStatus = BLOCK_VALID_SCRIPTS;
    alternate.pprev = &ancestor;

    HeightStakeLedger ledger;
    HeightBlockUndo undo1, undo2;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, h1, 50000, {}, undo1));

    const auto first_snapshot = ledger.Snapshot();

    BOOST_REQUIRE(ledger.Apply(
        h1, h2, 50001, {}, undo2));

    HybridDBTransition forward;
    forward.old_tip = h0;
    forward.new_tip = h2;
    forward.next = ledger.Snapshot();
    forward.added_undo = {undo1, undo2};

    BOOST_REQUIRE(CheckHybridRecoveryUndoPath(
        params, forward, &ancestor, &second));

    // Reject missing undo.
    auto invalid = forward;
    invalid.added_undo.pop_back();

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, invalid, &ancestor, &second));

    // Reject incorrect undo order.
    invalid = forward;
    std::swap(invalid.added_undo[0],
              invalid.added_undo[1]);

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, invalid, &ancestor, &second));

    // Reject incorrect parent hash.
    invalid = forward;
    invalid.added_undo[1].previous_tip = h3;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, invalid, &ancestor, &second));

    // Reject incorrect parent height.
    invalid = forward;
    invalid.added_undo[1].previous_height++;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, invalid, &ancestor, &second));

    // Reject invalid activation undo.
    invalid = forward;
    invalid.added_undo[0].previous_initialized = true;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, invalid, &ancestor, &second));

    // Reject unexpected removal.
    invalid = forward;
    invalid.removed_undo.push_back(h3);

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, invalid, &ancestor, &second));

    // Verify rollback across activation.
    HybridDBTransition backward;
    backward.old_tip = h2;
    backward.new_tip = h0;
    backward.previous = ledger.Snapshot();
    backward.removed_undo = {h2, h1};

    BOOST_REQUIRE(CheckHybridRecoveryUndoPath(
        params, backward, &second, &ancestor));

    invalid = backward;
    std::swap(invalid.removed_undo[0],
              invalid.removed_undo[1]);

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, invalid, &second, &ancestor));

    // Verify competing blockchain branch.
    HeightStakeLedger alternate_ledger;
    HeightBlockUndo alternate_undo;

    BOOST_REQUIRE(alternate_ledger.Apply(
        uint256{}, h3, 50000, {}, alternate_undo));

    HybridDBTransition reorg;
    reorg.old_tip = h2;
    reorg.new_tip = h3;
    reorg.previous = ledger.Snapshot();
    reorg.next = alternate_ledger.Snapshot();
    reorg.removed_undo = {h2, h1};
    reorg.added_undo = {alternate_undo};

    BOOST_REQUIRE(CheckHybridRecoveryUndoPath(
        params, reorg, &second, &alternate));

    // Reject missing endpoint hash.
    alternate.phashBlock = nullptr;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, reorg, &second, &alternate));

    alternate.phashBlock = &h3;

    // Reject insufficiently validated history.
    first.nStatus = BLOCK_VALID_TRANSACTIONS;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, reorg, &second, &alternate));

    first.nStatus = BLOCK_VALID_SCRIPTS;

    // Verify recovery within the active hybrid era.
    HybridDBTransition active;
    active.old_tip = h1;
    active.new_tip = h2;
    active.previous = first_snapshot;
    active.next = ledger.Snapshot();
    active.added_undo = {undo2};

    BOOST_CHECK(CheckHybridRecoveryUndoPath(
        params, active, &first, &second));
}

BOOST_AUTO_TEST_CASE(hybrid_recovery_content_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    uint256 parent;
    uint256 block;
    uint256 next_block;
    uint256 wrong;

    parent.SetHex("4999");
    block.SetHex("5000");
    next_block.SetHex("5001");
    wrong.SetHex("9999");

    HeightStakeLedger ledger;
    const auto previous = ledger.Snapshot();

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "recovery-validator";
    event.outpoint.txid.SetHex("abcd");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    std::vector<StakeEvent> events{event};

    HeightBlockUndo undo;

    BOOST_REQUIRE(ApplyHybridTransition(
        params, ledger, parent, 49999,
        parent, block, 50000, events, undo));

    const auto snapshot = ledger.Snapshot();

    // Accept authentic activation content.
    BOOST_CHECK(CheckHybridRecoveryContent(
        params, previous, parent, 49999,
        block, 50000, events, undo, snapshot));

    // Reject incorrect undo block.
    auto bad_undo = undo;
    bad_undo.block = wrong;

    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, previous, parent, 49999,
        block, 50000, events, bad_undo, snapshot));

    // Reject altered undo height.
    bad_undo = undo;
    bad_undo.previous_height++;

    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, previous, parent, 49999,
        block, 50000, events, bad_undo, snapshot));

    // Reject altered staking balance.
    auto bad_snapshot = snapshot;
    bad_snapshot.bonds.at(event.validator).committed += COIN;

    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, previous, parent, 49999,
        block, 50000, events, undo, bad_snapshot));

    // Reject missing collateral claims.
    bad_snapshot = snapshot;
    bad_snapshot.claims.clear();

    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, previous, parent, 49999,
        block, 50000, events, undo, bad_snapshot));

    // Reject incorrect snapshot block.
    bad_snapshot = snapshot;
    bad_snapshot.tip = wrong;

    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, previous, parent, 49999,
        block, 50000, events, undo, bad_snapshot));

    // Reject changed historical staking events.
    auto changed_events = events;
    changed_events[0].committed += COIN;

    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, previous, parent, 49999,
        block, 50000, changed_events, undo, snapshot));

    // Reject omitted historical events.
    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, previous, parent, 49999,
        block, 50000, {}, undo, snapshot));

    // Reject incorrect block height.
    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, previous, parent, 49998,
        block, 50000, events, undo, snapshot));

    // Verify recovery after activation.
    HeightBlockUndo next_undo;

    BOOST_REQUIRE(ApplyHybridTransition(
        params, ledger, block, 50000,
        block, next_block, 50001, {}, next_undo));

    const auto next_snapshot = ledger.Snapshot();

    BOOST_CHECK(CheckHybridRecoveryContent(
        params, snapshot, block, 50000,
        next_block, 50001, {},
        next_undo, next_snapshot));

    // Reject corrupted historical undo balances.
    bad_undo = next_undo;
    bad_undo.previous_bonds.at(
        event.validator).committed += COIN;

    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, snapshot, block, 50000,
        next_block, 50001, {},
        bad_undo, next_snapshot));

    // Reject corrupted historical collateral.
    bad_undo = next_undo;
    bad_undo.previous_claims.clear();

    BOOST_CHECK(!CheckHybridRecoveryContent(
        params, snapshot, block, 50000,
        next_block, 50001, {},
        bad_undo, next_snapshot));
}

BOOST_AUTO_TEST_CASE(hybrid_multi_block_recovery_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    uint256 parent;
    uint256 first;
    uint256 second;
    uint256 third;
    uint256 wrong;

    parent.SetHex("4999");
    first.SetHex("5000");
    second.SetHex("5001");
    third.SetHex("5002");
    wrong.SetHex("9999");

    HeightStakeLedger ledger;
    const auto initial = ledger.Snapshot();

    StakeEvent event{};
    event.type = StakeEventType::BOND;
    event.validator = "multi-recovery-validator";
    event.outpoint.txid.SetHex("abcd");
    event.outpoint.vout = 1;
    event.committed = 1000 * COIN;

    std::vector<HybridRecoveryContentBlock> blocks;

    const auto append_block = [&](
        const uint256& previous,
        const uint256& block,
        int height,
        const std::vector<StakeEvent>& events)
    {
        HybridRecoveryContentBlock entry;

        entry.parent = previous;
        entry.block = block;
        entry.height = height;
        entry.events = events;

        BOOST_REQUIRE(ApplyHybridTransition(
            params, ledger,
            previous, height - 1,
            previous, block, height,
            events, entry.undo));

        entry.next = ledger.Snapshot();

        blocks.push_back(entry);
    };

    append_block(parent, first, 50000, {event});
    append_block(first, second, 50001, {});
    append_block(second, third, 50002, {});

    const auto final_snapshot = ledger.Snapshot();

    const auto verify = [&](const auto& candidate)
    {
        return CheckHybridMultiBlockRecovery(
            params, initial, parent, 49999,
            candidate, final_snapshot);
    };

    // Accept valid consecutive recovery.
    BOOST_CHECK(verify(blocks));

    // Reject incorrect parent.
    auto corrupted = blocks;
    corrupted[1].parent = wrong;
    BOOST_CHECK(!verify(corrupted));

    // Reject incorrect height.
    corrupted = blocks;
    corrupted[1].height++;
    BOOST_CHECK(!verify(corrupted));

    // Reject missing intermediate block.
    corrupted = blocks;
    corrupted.erase(corrupted.begin() + 1);
    BOOST_CHECK(!verify(corrupted));

    // Reject reordered blocks.
    corrupted = blocks;
    std::swap(corrupted[0], corrupted[1]);
    BOOST_CHECK(!verify(corrupted));

    // Reject duplicate blocks.
    corrupted = blocks;
    corrupted.push_back(corrupted.back());
    BOOST_CHECK(!verify(corrupted));

    // Reject corrupted undo records.
    corrupted = blocks;
    corrupted[1].undo.previous_height++;
    BOOST_CHECK(!verify(corrupted));

    // Reject altered staking balances.
    corrupted = blocks;
    corrupted[1].next.bonds.at(
        event.validator).committed += COIN;
    BOOST_CHECK(!verify(corrupted));

    // Reject modified historical events.
    corrupted = blocks;
    corrupted[0].events[0].committed += COIN;
    BOOST_CHECK(!verify(corrupted));

    // Reject missing final block.
    corrupted = blocks;
    corrupted.pop_back();
    BOOST_CHECK(!verify(corrupted));

    // Reject empty recovery for a different final state.
    BOOST_CHECK(!verify(
        std::vector<HybridRecoveryContentBlock>{}));

    // Reject incorrect final snapshot.
    auto bad_final = final_snapshot;
    bad_final.tip = wrong;

    BOOST_CHECK(!CheckHybridMultiBlockRecovery(
        params, initial, parent, 49999,
        blocks, bad_final));

    // Reject incorrect initial height.
    BOOST_CHECK(!CheckHybridMultiBlockRecovery(
        params, initial, parent, 49998,
        blocks, final_snapshot));

    // Verify recovery beginning after activation.
    std::vector<HybridRecoveryContentBlock> remaining{
        blocks[1], blocks[2]};

    BOOST_CHECK(CheckHybridMultiBlockRecovery(
        params, blocks[0].next, first, 50000,
        remaining, final_snapshot));

    // Accept an unchanged, valid state.
    BOOST_CHECK(CheckHybridMultiBlockRecovery(
        params, final_snapshot, third, 50002,
        {}, final_snapshot));

    // Original recovery remains valid after rejection tests.
    BOOST_CHECK(verify(blocks));
}

BOOST_AUTO_TEST_CASE(hybrid_recovery_rollback_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    uint256 h0, h1, h2, wrong;
    h0.SetHex("49999");
    h1.SetHex("50000");
    h2.SetHex("50001");
    wrong.SetHex("99999");

    StakeEvent bond{};
    bond.type = StakeEventType::BOND;
    bond.validator = "rollback-validator";
    bond.outpoint.txid.SetHex("abcd");
    bond.outpoint.vout = 1;
    bond.committed = 1000 * COIN;

    HeightStakeLedger ledger;
    HeightBlockUndo undo1, undo2;

    const HeightStakeSnapshot empty{};

    BOOST_REQUIRE(ApplyHybridTransition(
        params, ledger, h0, 49999,
        h0, h1, 50000, {bond}, undo1));

    const auto first = ledger.Snapshot();

    BOOST_REQUIRE(ApplyHybridTransition(
        params, ledger, h1, 50000,
        h1, h2, 50001, {}, undo2));

    const auto second = ledger.Snapshot();

    HeightStakeSnapshot output;

    // Valid post-activation rollback.
    BOOST_REQUIRE(VerifyHybridRecoveryRollback(
        params, second, h1, 50000,
        h2, 50001, {}, undo2, output));

    BOOST_CHECK(EqualHybridRecoveryContent(
        output, first));

    // Reject manipulated previous staking balance.
    auto bad_undo = undo2;
    bad_undo.previous_bonds.at(
        bond.validator).committed += COIN;

    BOOST_CHECK(!VerifyHybridRecoveryRollback(
        params, second, h1, 50000,
        h2, 50001, {}, bad_undo, output));

    // Reject incorrect block identity.
    BOOST_CHECK(!VerifyHybridRecoveryRollback(
        params, second, h1, 50000,
        wrong, 50001, {}, undo2, output));

    // Reject incorrect parent identity.
    BOOST_CHECK(!VerifyHybridRecoveryRollback(
        params, second, wrong, 50000,
        h2, 50001, {}, undo2, output));

    // Reject incorrect height.
    BOOST_CHECK(!VerifyHybridRecoveryRollback(
        params, second, h1, 50000,
        h2, 50002, {}, undo2, output));

    // Reject manipulated current state.
    auto bad_current = second;
    bad_current.bonds.at(
        bond.validator).committed += COIN;

    BOOST_CHECK(!VerifyHybridRecoveryRollback(
        params, bad_current, h1, 50000,
        h2, 50001, {}, undo2, output));

    // Failed verification preserves output.
    BOOST_CHECK(EqualHybridRecoveryContent(
        output, first));

    // Reject missing activation staking event.
    BOOST_CHECK(!VerifyHybridRecoveryRollback(
        params, first, h0, 49999,
        h1, 50000, {}, undo1, output));

    // Reject manipulated historical event.
    auto bad_bond = bond;
    bad_bond.committed += COIN;

    BOOST_CHECK(!VerifyHybridRecoveryRollback(
        params, first, h0, 49999,
        h1, 50000, {bad_bond}, undo1, output));

    // Valid rollback across activation boundary.
    BOOST_REQUIRE(VerifyHybridRecoveryRollback(
        params, first, h0, 49999,
        h1, 50000, {bond}, undo1, output));

    BOOST_CHECK(EqualHybridRecoveryContent(
        output, empty));

    BOOST_CHECK(!output.initialized);
    BOOST_CHECK(output.tip.IsNull());
    BOOST_CHECK(output.bonds.empty());
    BOOST_CHECK(output.claims.empty());
}

BOOST_AUTO_TEST_CASE(hybrid_reorganization_content_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    uint256 ancestor_tip;
    uint256 old_one;
    uint256 old_two;
    uint256 new_one;
    uint256 new_two;
    uint256 new_three;

    ancestor_tip.SetHex("49999");
    old_one.SetHex("50001");
    old_two.SetHex("50002");
    new_one.SetHex("60001");
    new_two.SetHex("60002");
    new_three.SetHex("60003");

    HeightStakeLedger old_ledger;
    HeightStakeLedger new_ledger;

    const auto ancestor = old_ledger.Snapshot();

    StakeEvent old_bond{};
    old_bond.type = StakeEventType::BOND;
    old_bond.validator = "old-branch-validator";
    old_bond.outpoint.txid.SetHex("abcd");
    old_bond.outpoint.vout = 1;
    old_bond.committed = 1000 * COIN;

    StakeEvent new_bond = old_bond;
    new_bond.validator = "new-branch-validator";
    new_bond.outpoint.txid.SetHex("dcba");
    new_bond.committed = 2000 * COIN;

    std::vector<HybridRecoveryContentBlock> old_branch;
    std::vector<HybridRecoveryContentBlock> new_branch;

    const auto append = [&](
        HeightStakeLedger& ledger,
        std::vector<HybridRecoveryContentBlock>& branch,
        const uint256& parent,
        const uint256& block,
        int height,
        const std::vector<StakeEvent>& events)
    {
        HybridRecoveryContentBlock entry;

        entry.parent = parent;
        entry.block = block;
        entry.height = height;
        entry.events = events;

        BOOST_REQUIRE(ApplyHybridTransition(
            params,
            ledger,
            parent,
            height - 1,
            parent,
            block,
            height,
            events,
            entry.undo));

        entry.next = ledger.Snapshot();

        branch.push_back(entry);
    };

    append(old_ledger, old_branch,
           ancestor_tip, old_one, 50000, {old_bond});

    append(old_ledger, old_branch,
           old_one, old_two, 50001, {});

    append(new_ledger, new_branch,
           ancestor_tip, new_one, 50000, {new_bond});

    append(new_ledger, new_branch,
           new_one, new_two, 50001, {});

    append(new_ledger, new_branch,
           new_two, new_three, 50002, {});

    const auto old_snapshot = old_ledger.Snapshot();
    const auto new_snapshot = new_ledger.Snapshot();

    const auto verify = [&](
        const std::vector<HybridRecoveryContentBlock>& old_path,
        const std::vector<HybridRecoveryContentBlock>& new_path,
        const HeightStakeSnapshot& old_state,
        const HeightStakeSnapshot& new_state)
    {
        return CheckHybridReorganizationContent(
            params,
            ancestor,
            ancestor_tip,
            49999,
            old_path,
            new_path,
            old_state,
            new_state);
    };

    // Valid competing branches.
    BOOST_CHECK(verify(
        old_branch, new_branch,
        old_snapshot, new_snapshot));

    // Forward-only recovery.
    BOOST_CHECK(verify(
        {}, new_branch,
        ancestor, new_snapshot));

    // Rollback-only recovery.
    BOOST_CHECK(verify(
        old_branch, {},
        old_snapshot, ancestor));

    // Reject empty transition.
    BOOST_CHECK(!verify(
        {}, {}, ancestor, ancestor));

    // Reject overlapping branches.
    BOOST_CHECK(!verify(
        old_branch, old_branch,
        old_snapshot, old_snapshot));

    // Reject corrupted old undo.
    auto bad_old = old_branch;

    bad_old.back().undo.previous_height++;

    BOOST_CHECK(!verify(
        bad_old, new_branch,
        old_snapshot, new_snapshot));

    // Reject corrupted new undo.
    auto bad_new = new_branch;

    bad_new.back().undo.previous_height++;

    BOOST_CHECK(!verify(
        old_branch, bad_new,
        old_snapshot, new_snapshot));

    // Reject modified staking event.
    bad_new = new_branch;

    bad_new.front().events.front().committed += COIN;

    BOOST_CHECK(!verify(
        old_branch, bad_new,
        old_snapshot, new_snapshot));

    // Reject missing intermediate block.
    bad_new = new_branch;

    bad_new.erase(bad_new.begin() + 1);

    BOOST_CHECK(!verify(
        old_branch, bad_new,
        old_snapshot, new_snapshot));

    // Reject incorrect parent.
    bad_new = new_branch;

    bad_new.back().parent = old_one;

    BOOST_CHECK(!verify(
        old_branch, bad_new,
        old_snapshot, new_snapshot));

    // Reject duplicate block.
    bad_new = new_branch;

    bad_new.push_back(bad_new.back());

    BOOST_CHECK(!verify(
        old_branch, bad_new,
        old_snapshot, new_snapshot));

    // Reject incorrect final staking state.
    auto bad_snapshot = new_snapshot;

    bad_snapshot.bonds.at(
        "new-branch-validator").committed += COIN;

    BOOST_CHECK(!verify(
        old_branch, new_branch,
        old_snapshot, bad_snapshot));

    // Reject incorrect old staking state.
    bad_snapshot = old_snapshot;

    bad_snapshot.bonds.at(
        "old-branch-validator").committed += COIN;

    BOOST_CHECK(!verify(
        old_branch, new_branch,
        bad_snapshot, new_snapshot));

    // Original valid transition remains valid.
    BOOST_CHECK(verify(
        old_branch, new_branch,
        old_snapshot, new_snapshot));
}

BOOST_AUTO_TEST_CASE(hybrid_recovery_identity_security)
{
    using namespace Consensus::Hybrid;

    LOCK(cs_main);

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    uint256 h0, h1, h2, null_hash;
    h0.SetHex("49998");
    h1.SetHex("49999");
    h2.SetHex("60000");

    CBlockIndex ancestor;
    CBlockIndex old_index;
    CBlockIndex new_index;

    ancestor.nHeight = 49998;
    ancestor.nStatus = BLOCK_VALID_SCRIPTS;
    ancestor.phashBlock = &h0;

    old_index.nHeight = 49999;
    old_index.nStatus = BLOCK_VALID_SCRIPTS;
    old_index.phashBlock = &h1;
    old_index.pprev = &ancestor;

    new_index.nHeight = 49999;
    new_index.nStatus = BLOCK_VALID_SCRIPTS;
    new_index.phashBlock = &h2;
    new_index.pprev = &ancestor;

    HybridDBTransition transition;
    transition.old_tip = h1;
    transition.new_tip = h2;

    BOOST_REQUIRE(CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    BOOST_REQUIRE(CheckHybridRecoveryUndoPath(
        params, transition, &old_index, &new_index));

    old_index.phashBlock = nullptr;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    old_index.phashBlock = &null_hash;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    old_index.phashBlock = &h1;

    new_index.phashBlock = nullptr;

    BOOST_CHECK(!CheckHybridRecoveryHistory(
        transition, &old_index, &new_index));

    new_index.phashBlock = &h2;

    ancestor.phashBlock = nullptr;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, transition, &old_index, &new_index));

    ancestor.phashBlock = &null_hash;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, transition, &old_index, &new_index));

    ancestor.phashBlock = &h1;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, transition, &old_index, &new_index));

    ancestor.phashBlock = &h2;

    BOOST_CHECK(!CheckHybridRecoveryUndoPath(
        params, transition, &old_index, &new_index));

    ancestor.phashBlock = &h0;

    BOOST_REQUIRE(CheckHybridRecoveryUndoPath(
        params, transition, &old_index, &new_index));
}

BOOST_FIXTURE_TEST_CASE(hybrid_utxo_writer_marker_security, BasicTestingSetup)
{
    const DBParams params{
        .path = m_args.GetDataDirNet() / "hybrid-writer-markers",
        .cache_bytes = 1 << 20,
        .memory_only = false,
        .wipe_data = false,
        .obfuscate = false
    };

    constexpr uint8_t BEST{'B'};
    constexpr uint8_t HEADS{'H'};

    uint256 old_tip, new_tip, wrong_tip;

    old_tip.SetHex("49999");
    new_tip.SetHex("50000");
    wrong_tip.SetHex("60000");

    {
        CDBWrapper db(params);
        BOOST_REQUIRE(db.Write(BEST, old_tip));
        BOOST_REQUIRE(db.Write(
            HEADS,
            std::vector<uint256>{new_tip, old_tip}));
    }

    // Reject conflicting recovery markers.
    {
        CCoinsViewDB db(params, {});
        CCoinsViewCache cache(&db);
        cache.SetBestBlock(new_tip);

        BOOST_CHECK(!cache.Flush());
    }

    // Verify rejected writes preserve existing markers.
    {
        CDBWrapper db(params);

        uint256 stored;
        std::vector<uint256> heads;

        BOOST_REQUIRE(db.ReadExact(BEST, stored));
        BOOST_CHECK(stored == old_tip);

        BOOST_REQUIRE(db.ReadExact(HEADS, heads));
        BOOST_REQUIRE_EQUAL(heads.size(), 2U);
        BOOST_CHECK(heads[0] == new_tip);
        BOOST_CHECK(heads[1] == old_tip);

        BOOST_REQUIRE(db.Erase(BEST));
    }

    // Reject incorrect recovery target.
    {
        CCoinsViewDB db(params, {});
        CCoinsViewCache cache(&db);
        cache.SetBestBlock(wrong_tip);

        BOOST_CHECK(!cache.Flush());
    }

    // Reject malformed recovery markers.
    {
        CDBWrapper db(params);

        BOOST_REQUIRE(db.Write(
            HEADS,
            std::vector<uint256>{new_tip}));
    }

    {
        CCoinsViewDB db(params, {});
        CCoinsViewCache cache(&db);
        cache.SetBestBlock(new_tip);

        BOOST_CHECK(!cache.Flush());
    }

    // Restore valid interrupted recovery markers.
    {
        CDBWrapper db(params);

        BOOST_REQUIRE(db.Write(
            HEADS,
            std::vector<uint256>{new_tip, old_tip}));
    }

    // Verify valid recovery can complete.
    {
        CCoinsViewDB db(params, {});
        CCoinsViewCache cache(&db);
        cache.SetBestBlock(new_tip);

        BOOST_REQUIRE(cache.Flush());
        BOOST_CHECK(db.GetBestBlock() == new_tip);
        BOOST_CHECK(db.GetHeadBlocks().empty());
    }
}

BOOST_FIXTURE_TEST_CASE(hybrid_embedded_exit_security, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    CCoinsView base;
    CCoinsViewCache view(&base);

    CKey owner;
    owner.MakeNewKey(true);

    CKey attacker;
    attacker.MakeNewKey(true);

    StakeEnvelope intent;
    intent.intent = StakeIntent::EXIT;
    intent.validator_id = Hash160(owner.GetPubKey());
    intent.outpoint.txid.SetHex("abcd1234");
    intent.outpoint.vout = 0;

    CTxOut deposit;
    deposit.nValue = 2000 * COIN;
    deposit.scriptPubKey = CScript() << OP_0 <<
        std::vector<unsigned char>(
            intent.validator_id.begin(),
            intent.validator_id.end());

    view.AddCoin(
        COutPoint{
            Txid::FromUint256(intent.outpoint.txid), 0},
        Coin(std::move(deposit), 100, false),
        false);

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    StakeEvent bond;
    bond.type = StakeEventType::BOND;
    bond.validator = intent.validator_id.GetHex();
    bond.outpoint = intent.outpoint;
    bond.committed = 2000 * COIN;

    uint256 parent;
    parent.SetHex("1000");

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, parent, 100, {bond}, undo));

    for (uint32_t height = 101; height <= 200; ++height) {
        uint256 next;
        next.begin()[0] = static_cast<unsigned char>(height);
        next.begin()[1] = 0x42;

        BOOST_REQUIRE(ledger.Apply(
            parent, next, height, {}, undo));

        parent = next;
    }

    BOOST_REQUIRE(ledger.IsBonded(
        intent.validator_id.GetHex()));

    uint256 genesis;
    genesis.SetHex("123456");

    uint256 funding;
    funding.SetHex("987654");

    CMutableTransaction tx;
    tx.vin.emplace_back(
        COutPoint{Txid::FromUint256(funding), 0});

    tx.vout.emplace_back(
        0, EncodeStakeEnvelope(intent));

    tx.vout.emplace_back(
        COIN, CScript() << OP_TRUE);

    StakeProofCarrier proof;
    proof.owner = owner.GetPubKey();
    proof.nonce.SetHex("5555");

    const auto digest = ExitAuthorizationDigest(
        genesis,
        CTransaction(tx).GetHash().ToUint256(),
        intent.validator_id.GetHex(),
        intent.outpoint,
        201,
        proof.nonce);

    BOOST_REQUIRE(owner.Sign(
        digest, proof.signature));

    tx.vout.emplace_back(
        0, EncodeStakeProofCarrier(proof));

    const auto verify = [&](const CMutableTransaction& candidate) {
        return VerifyEmbeddedExitAuthorization(
            CTransaction(candidate),
            view, ledger, genesis, 200, 201);
    };

    BOOST_REQUIRE(verify(tx));

    // Missing proof.
    auto bad = tx;
    bad.vout.pop_back();
    BOOST_CHECK(!verify(bad));

    // Duplicate proof.
    bad = tx;
    bad.vout.push_back(tx.vout.back());
    BOOST_CHECK(!verify(bad));

    // Nonzero proof output.
    bad = tx;
    bad.vout.back().nValue = 1;
    BOOST_CHECK(!verify(bad));

    // Modified payment.
    bad = tx;
    bad.vout[1].nValue += 1;
    BOOST_CHECK(!verify(bad));

    // Modified transaction locktime.
    bad = tx;
    bad.nLockTime += 1;
    BOOST_CHECK(!verify(bad));

    // Forged signature.
    auto forged = proof;
    BOOST_REQUIRE(attacker.Sign(
        digest, forged.signature));

    bad = tx;
    bad.vout.back().scriptPubKey =
        EncodeStakeProofCarrier(forged);

    BOOST_CHECK(!verify(bad));

    // Unauthorized public key.
    forged.owner = attacker.GetPubKey();

    bad.vout.back().scriptPubKey =
        EncodeStakeProofCarrier(forged);

    BOOST_CHECK(!verify(bad));

    // Modified nonce.
    forged = proof;
    forged.nonce.begin()[0] ^= 1;

    bad = tx;
    bad.vout.back().scriptPubKey =
        EncodeStakeProofCarrier(forged);

    BOOST_CHECK(!verify(bad));

    // Incorrect activation context.
    BOOST_CHECK(!VerifyEmbeddedExitAuthorization(
        CTransaction(tx),
        view, ledger, genesis, 200, 202));

    // Cross-chain replay.
    uint256 other_genesis = genesis;
    other_genesis.begin()[0] ^= 1;

    BOOST_CHECK(!VerifyEmbeddedExitAuthorization(
        CTransaction(tx),
        view, ledger, other_genesis, 200, 201));

    // Missing bonded parent state.
    HeightStakeLedger empty;

    BOOST_CHECK(!VerifyEmbeddedExitAuthorization(
        CTransaction(tx),
        view, empty, genesis, 200, 201));

    BOOST_REQUIRE(verify(tx));
}

BOOST_AUTO_TEST_CASE(hybrid_block_authorization_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-block-auth-test",
         .cache_bytes = 1 << 20,
         .memory_only = true}, {}};

    CCoinsViewCache view(&db);
    HeightStakeLedger ledger;

    uint256 parent;
    uint256 genesis;
    uint256 wrong;

    parent.SetHex("49999");
    genesis.SetHex("1234");
    wrong.SetHex("5678");

    view.SetBestBlock(parent);

    CBlock block;
    block.hashPrevBlock = parent;

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 49999, 50000));

    CMutableTransaction tx;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vout[0].nValue = 0;

    block.vtx.push_back(MakeTransactionRef(tx));

    BOOST_CHECK(CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 49999, 50000));

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        block, view, ledger, uint256{}, 49999, 50000));

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 49999, 50001));

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 49999, 49999));

    block.hashPrevBlock = wrong;

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 49999, 50000));

    block.hashPrevBlock = parent;
    block.vtx.push_back(CTransactionRef{});

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 49999, 50000));
}

BOOST_AUTO_TEST_CASE(hybrid_block_collateral_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-block-collateral-test",
         .cache_bytes = 1 << 20,
         .memory_only = true}, {}};

    CCoinsViewCache view(&db);
    HeightStakeLedger ledger;

    uint256 parent;
    uint256 genesis;

    parent.SetHex("50000");
    genesis.SetHex("1234");

    StakeEvent bond{};
    bond.type = StakeEventType::BOND;
    bond.validator = "collateral-validator";
    bond.outpoint.txid.SetHex("abcd");
    bond.outpoint.vout = 0;
    bond.committed = 1000 * COIN;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, parent, 50000, {bond}, undo));

    view.SetBestBlock(parent);

    CBlock block;
    block.hashPrevBlock = parent;

    CMutableTransaction tx;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vout[0].nValue = 0;

    block.vtx.push_back(MakeTransactionRef(tx));

    BOOST_CHECK(CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 50000, 50001));

    tx.vin[0].prevout = COutPoint(
        Txid::FromUint256(bond.outpoint.txid),
        bond.outpoint.vout);

    block.vtx[0] = MakeTransactionRef(tx);

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 50000, 50001));

    StakeEnvelope intent{};
    intent.intent = StakeIntent::BOND;
    intent.outpoint = bond.outpoint;
    intent.validator_id.SetHex("1234");

    tx.vin[0].prevout.SetNull();

    tx.vout[0].scriptPubKey =
        EncodeStakeEnvelope(intent);

    block.vtx[0] = MakeTransactionRef(tx);

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        block, view, ledger, genesis, 50000, 50001));
}

BOOST_AUTO_TEST_CASE(hybrid_block_withdrawal_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-block-withdrawal-test",
         .cache_bytes = 1 << 20,
         .memory_only = true}, {}};

    CCoinsViewCache view(&db);
    HeightStakeLedger ledger;

    uint160 validator;
    validator.begin()[0] = 0x61;

    uint256 genesis;
    genesis.SetHex("1234");

    uint256 txid;
    txid.SetHex("abcd");

    const StakeOutpoint stake{txid, 2};

    uint256 parent;
    uint256 tip;
    tip.SetHex("100");

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        parent, tip, 100,
        {{StakeEventType::BOND,
          validator.GetHex(),
          stake, 1000 * COIN}}, undo));

    auto advance = [&](uint32_t height,
                       const std::vector<StakeEvent>& events) {
        uint256 next;
        next.begin()[0] = 0x42;
        next.begin()[1] = height & 0xff;
        next.begin()[2] = (height >> 8) & 0xff;

        BOOST_REQUIRE(ledger.Apply(
            tip, next, height, events, undo));

        tip = next;
    };

    for (uint32_t h = 101; h <= 200; ++h)
        advance(h, {});

    advance(201,
        {{StakeEventType::EXIT,
          validator.GetHex(), stake}});

    for (uint32_t h = 202; h <= 343; ++h)
        advance(h, {});

    StakeEnvelope intent;
    intent.intent = StakeIntent::WITHDRAW;
    intent.validator_id = validator;
    intent.outpoint = stake;

    CMutableTransaction tx;

    tx.vin.emplace_back(
        COutPoint{Txid::FromUint256(txid), stake.vout});

    tx.vout.emplace_back(
        0, EncodeStakeEnvelope(intent));

    CBlock block;

    auto verify = [&](uint32_t height) {
        block.hashPrevBlock = tip;
        view.SetBestBlock(tip);

        return CheckBlockStakeAuthorization(
            block, view, ledger, genesis,
            height - 1, height);
    };

    // Reject premature withdrawal.
    block.vtx = {MakeTransactionRef(tx)};
    BOOST_CHECK(!verify(344));

    advance(344, {});

    // Accept mature withdrawal structure.
    BOOST_CHECK(verify(345));

    // Reject duplicate withdrawals.
    block.vtx.push_back(MakeTransactionRef(tx));
    BOOST_CHECK(!verify(345));

    // Reject spending locked collateral without marker.
    CMutableTransaction unauthorized(tx);
    unauthorized.vout[0].scriptPubKey = CScript() << OP_TRUE;

    block.vtx = {MakeTransactionRef(unauthorized)};
    BOOST_CHECK(!verify(345));

    // Reject incorrect collateral outpoint.
    CMutableTransaction wrong(tx);
    wrong.vin[0].prevout.n = 1;

    block.vtx = {MakeTransactionRef(wrong)};
    BOOST_CHECK(!verify(345));

    // Reject duplicate collateral inputs.
    CMutableTransaction duplicate(tx);
    duplicate.vin.push_back(tx.vin[0]);

    block.vtx = {MakeTransactionRef(duplicate)};
    BOOST_CHECK(!verify(345));

    // Reject another transaction spending the same collateral.
    block.vtx = {
        MakeTransactionRef(tx),
        MakeTransactionRef(unauthorized)
    };

    BOOST_CHECK(!verify(345));

    // Reject newly bonded collateral spent in the same block.
    StakeEnvelope bond_intent = intent;
    bond_intent.intent = StakeIntent::BOND;

    CMutableTransaction registration(tx);
    registration.vout[0].scriptPubKey =
        EncodeStakeEnvelope(bond_intent);

    block.vtx = {
        MakeTransactionRef(tx),
        MakeTransactionRef(registration)
    };

    BOOST_CHECK(!verify(345));

    // Confirm valid withdrawal still passes.
    block.vtx = {MakeTransactionRef(tx)};
    BOOST_CHECK(verify(345));

    BOOST_CHECK(ledger.IsLocked(stake));
}

BOOST_AUTO_TEST_CASE(hybrid_event_extraction_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-event-extraction-test",
         .cache_bytes = 1 << 20,
         .memory_only = true}, {}};

    CCoinsViewCache view(&db);
    HeightStakeLedger ledger;

    uint256 parent;
    uint256 genesis;

    parent.SetHex("49999");
    genesis.SetHex("1234");

    view.SetBestBlock(parent);

    CBlock block;
    block.hashPrevBlock = parent;

    CMutableTransaction tx;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vout[0].nValue = 0;

    block.vtx.push_back(MakeTransactionRef(tx));

    StakeEvent sentinel{};
    sentinel.type = StakeEventType::BOND;
    sentinel.validator = "preserved-output";
    sentinel.committed = 1000 * COIN;

    std::vector<StakeEvent> events{sentinel};

    // Reject incorrect candidate height.
    BOOST_CHECK(!ExtractAuthenticatedStakeEvents(
        block, view, ledger, genesis,
        49999, 50001, events));

    BOOST_REQUIRE_EQUAL(events.size(), 1U);
    BOOST_CHECK_EQUAL(
        events.front().validator, "preserved-output");

    // Reject missing chain identity.
    BOOST_CHECK(!ExtractAuthenticatedStakeEvents(
        block, view, ledger, uint256{},
        49999, 50000, events));

    BOOST_REQUIRE_EQUAL(events.size(), 1U);

    // Ordinary blocks produce no staking events.
    BOOST_REQUIRE(ExtractAuthenticatedStakeEvents(
        block, view, ledger, genesis,
        49999, 50000, events));

    BOOST_CHECK(events.empty());

    // Reject unauthorized staking registration.
    StakeEnvelope intent{};
    intent.intent = StakeIntent::BOND;
    intent.validator_id.SetHex("1234");
    intent.outpoint.txid.SetHex("abcd");
    intent.outpoint.vout = 0;

    uint256 funding;
    funding.SetHex("9876");
    tx.vin[0].prevout = COutPoint(
        Txid::FromUint256(funding), 0);

    tx.vout[0].scriptPubKey =
        EncodeStakeEnvelope(intent);

    block.vtx[0] = MakeTransactionRef(tx);

    events.push_back(sentinel);

    BOOST_CHECK(!ExtractAuthenticatedStakeEvents(
        block, view, ledger, genesis,
        49999, 50000, events));

    BOOST_REQUIRE_EQUAL(events.size(), 1U);
    BOOST_CHECK_EQUAL(
        events.front().validator, "preserved-output");

    BOOST_CHECK_EQUAL(
        events.front().committed, 1000 * COIN);
}

BOOST_AUTO_TEST_CASE(hybrid_authenticated_transition_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-authenticated-transition-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    CCoinsViewCache view(&db);

    uint256 parent;
    parent.SetHex("49999");

    uint256 genesis;
    genesis.SetHex("1234");

    view.SetBestBlock(parent);

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    CBlock block;
    block.hashPrevBlock = parent;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    // An empty block must never produce a staking transition.
    BOOST_CHECK(!ApplyAuthenticatedHybridBlock(
        params, block, view, genesis,
        49999, 50000, ledger, undo));

    BOOST_CHECK(!ledger.Snapshot().initialized);
    BOOST_CHECK(undo.block.IsNull());

    CMutableTransaction tx;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vout[0].nValue = 0;

    block.vtx.push_back(MakeTransactionRef(tx));

    // Explicitly verify disabled activation.
    Consensus::Params disabled{};

    BOOST_CHECK(!ApplyAuthenticatedHybridBlock(
        disabled, block, view, genesis,
        49999, 50000, ledger, undo));

    BOOST_CHECK(!ledger.Snapshot().initialized);
    BOOST_CHECK(undo.block.IsNull());

    // Reject invalid height boundaries.
    BOOST_CHECK(!ApplyAuthenticatedHybridBlock(
        params, block, view, genesis,
        -1, 0, ledger, undo));

    BOOST_CHECK(!ApplyAuthenticatedHybridBlock(
        params, block, view, genesis,
        49999, 50001, ledger, undo));

    BOOST_CHECK(!ApplyAuthenticatedHybridBlock(
        params, block, view, genesis,
        49999, 49999, ledger, undo));

    // Reject a mismatched parent.
    block.hashPrevBlock.SetHex("9999");

    BOOST_CHECK(!ApplyAuthenticatedHybridBlock(
        params, block, view, genesis,
        49999, 50000, ledger, undo));

    BOOST_CHECK(!ledger.Snapshot().initialized);
    BOOST_CHECK(ledger.Snapshot().bonds.empty());
    BOOST_CHECK(ledger.Snapshot().claims.empty());
    BOOST_CHECK(undo.block.IsNull());

    // Positive control: the same valid transition must
    // succeed once the correct parent is restored.
    block.hashPrevBlock = parent;

    BOOST_REQUIRE(ApplyAuthenticatedHybridBlock(
        params, block, view, genesis,
        49999, 50000, ledger, undo));

    BOOST_CHECK(ledger.Snapshot().initialized);
    BOOST_CHECK_EQUAL(ledger.Snapshot().height, 50000U);
    BOOST_CHECK(ledger.Snapshot().tip == block.GetHash());
    BOOST_CHECK(undo.block == block.GetHash());
}


BOOST_AUTO_TEST_CASE(hybrid_authenticated_activation_success)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    CCoinsViewDB db{
        {.path = "hybrid-activation-success-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    CCoinsViewCache view(&db);

    uint256 parent, genesis;
    parent.SetHex("49999");
    genesis.SetHex("1234");

    view.SetBestBlock(parent);

    HeightStakeLedger ledger;
    HeightBlockUndo first_undo, second_undo, rejected;

    CMutableTransaction tx;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vout[0].nValue = 0;

    CBlock first;
    first.hashPrevBlock = parent;
    first.nNonce = 1;
    first.vtx.push_back(MakeTransactionRef(tx));

    BOOST_REQUIRE(ApplyAuthenticatedHybridBlock(
        params, first, view, genesis,
        49999, 50000, ledger, first_undo));

    BOOST_CHECK(ledger.Snapshot().initialized);
    BOOST_CHECK_EQUAL(ledger.Snapshot().height, 50000U);
    BOOST_CHECK(ledger.Tip() == first.GetHash());
    BOOST_CHECK(first_undo.block == first.GetHash());

    BOOST_CHECK(!ApplyAuthenticatedHybridBlock(
        params, first, view, genesis,
        49999, 50000, ledger, rejected));

    BOOST_CHECK(ledger.Tip() == first.GetHash());

    view.SetBestBlock(first.GetHash());

    CBlock second = first;
    second.hashPrevBlock = first.GetHash();
    second.nNonce = 2;

    BOOST_REQUIRE(ApplyAuthenticatedHybridBlock(
        params, second, view, genesis,
        50000, 50001, ledger, second_undo));

    BOOST_CHECK_EQUAL(ledger.Snapshot().height, 50001U);
    BOOST_CHECK(ledger.Tip() == second.GetHash());

    BOOST_REQUIRE(ledger.Disconnect(second_undo));
    BOOST_CHECK(ledger.Tip() == first.GetHash());

    BOOST_REQUIRE(ledger.Disconnect(first_undo));
    BOOST_CHECK(!ledger.Snapshot().initialized);
    BOOST_CHECK(ledger.Tip().IsNull());

    view.SetBestBlock(parent);

    CBlock alternate = first;
    alternate.nNonce = 3;

    BOOST_REQUIRE(ApplyAuthenticatedHybridBlock(
        params, alternate, view, genesis,
        49999, 50000, ledger, first_undo));

    BOOST_CHECK(ledger.Tip() == alternate.GetHash());
    BOOST_CHECK_EQUAL(ledger.Snapshot().height, 50000U);
}

BOOST_AUTO_TEST_CASE(hybrid_database_interface_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-database-interface-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    HybridDBTransition invalid;

    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(!db.BeginStakeTransition(invalid));
    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetBestBlock().IsNull());
    BOOST_CHECK(db.GetHeadBlocks().empty());

    HeightStakeSnapshot snapshot;

    BOOST_CHECK(db.ReadStakeSnapshot(snapshot) ==
                HybridStorageReadResult::MISSING);

    uint256 parent;
    parent.SetHex("49999");

    CCoinsViewCache cache(&db);
    cache.SetBestBlock(parent);

    BOOST_REQUIRE(cache.Flush());
    BOOST_CHECK(db.GetBestBlock() == parent);

    BOOST_CHECK(!db.BeginStakeTransition(invalid));
    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetBestBlock() == parent);
    BOOST_CHECK(db.GetHeadBlocks().empty());
}

BOOST_AUTO_TEST_CASE(hybrid_database_transition_start_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-transition-start-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    uint256 parent;
    uint256 block;

    parent.SetHex("49999");
    block.SetHex("50000");

    CCoinsViewCache cache(&db);
    cache.SetBestBlock(parent);

    BOOST_REQUIRE(cache.Flush());

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {}, undo));

    HybridDBTransition transition;

    transition.old_tip = parent;
    transition.new_tip = block;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    BOOST_REQUIRE(db.BeginStakeTransition(transition));

    BOOST_CHECK(db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetBestBlock().IsNull());

    const auto heads = db.GetHeadBlocks();

    BOOST_REQUIRE_EQUAL(heads.size(), 2U);
    BOOST_CHECK(heads[0] == block);
    BOOST_CHECK(heads[1] == parent);

    HybridDBTransition recovered;

    BOOST_REQUIRE(
        db.ReadPendingHybridTransition(recovered) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(recovered.old_tip == parent);
    BOOST_CHECK(recovered.new_tip == block);

    BOOST_CHECK(!db.BeginStakeTransition(transition));

    HeightStakeSnapshot snapshot;

    BOOST_CHECK(db.ReadStakeSnapshot(snapshot) ==
                HybridStorageReadResult::MISSING);

    HeightBlockUndo stored_undo;

    BOOST_CHECK(db.ReadStakeUndo(block, stored_undo) ==
                HybridStorageReadResult::MISSING);

    BOOST_CHECK(db.HasPendingHybridTransition());
}

BOOST_AUTO_TEST_CASE(hybrid_database_atomic_write_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-atomic-write-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    uint256 parent;
    uint256 block;
    uint256 funding;

    parent.SetHex("49999");
    block.SetHex("50000");
    funding.SetHex("abcd1234");

    CCoinsViewCache cache(&db);
    cache.SetBestBlock(parent);

    BOOST_REQUIRE(cache.Flush());

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {}, undo));

    HybridDBTransition transition;
    transition.old_tip = parent;
    transition.new_tip = block;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    PoolResource<128, 8> pool;
    CCoinsMap coins{
        0,
        CCoinsMap::hasher{},
        CCoinsMap::key_equal{},
        CCoinsMap::allocator_type{&pool}};

    const COutPoint outpoint{
        Txid::FromUint256(funding), 0};

    CCoinsCacheEntry entry;

    entry.coin = Coin(
        CTxOut(1000 * COIN, CScript() << OP_TRUE),
        50000, false);

    entry.flags = CCoinsCacheEntry::DIRTY;

    coins.emplace(outpoint, std::move(entry));

    // Completion without a journal must fail.
    BOOST_CHECK(!db.BatchWriteHybrid(coins, transition));
    BOOST_CHECK_EQUAL(coins.size(), 1U);
    BOOST_CHECK(!db.HaveCoin(outpoint));

    BOOST_REQUIRE(db.BeginStakeTransition(transition));

    // Incorrect transition must preserve pending state.
    auto invalid = transition;
    invalid.new_tip.SetHex("50001");

    BOOST_CHECK(!db.BatchWriteHybrid(coins, invalid));
    BOOST_CHECK_EQUAL(coins.size(), 1U);
    BOOST_CHECK(db.HasPendingHybridTransition());
    BOOST_CHECK(!db.HaveCoin(outpoint));

    // Complete the authenticated test transition.
    BOOST_REQUIRE(db.BatchWriteHybrid(coins, transition));

    BOOST_CHECK(coins.empty());
    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetHeadBlocks().empty());
    BOOST_CHECK(db.GetBestBlock() == block);

    Coin stored_coin;

    BOOST_REQUIRE(db.GetCoin(outpoint, stored_coin));
    BOOST_CHECK_EQUAL(stored_coin.out.nValue, 1000 * COIN);

    HeightStakeSnapshot snapshot;

    BOOST_REQUIRE(db.ReadStakeSnapshot(snapshot) ==
                  HybridStorageReadResult::FOUND);

    BOOST_CHECK(snapshot.tip == block);
    BOOST_CHECK_EQUAL(snapshot.height, 50000U);

    HeightBlockUndo stored_undo;

    BOOST_REQUIRE(db.ReadStakeUndo(block, stored_undo) ==
                  HybridStorageReadResult::FOUND);

    BOOST_CHECK(stored_undo.block == block);

    // Repeated completion must fail.
    BOOST_CHECK(!db.BatchWriteHybrid(coins, transition));
    BOOST_CHECK(db.GetBestBlock() == block);
}

BOOST_AUTO_TEST_CASE(hybrid_block_db_transition_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    CCoinsViewDB db{
        {.path = "hybrid-block-db-transition-test",
         .cache_bytes = 1 << 20,
         .memory_only = true}, {}};

    CCoinsViewCache view(&db);

    uint256 parent;
    uint256 genesis;
    uint256 wrong;

    parent.SetHex("49999");
    genesis.SetHex("1234");
    wrong.SetHex("9999");

    view.SetBestBlock(parent);

    CBlock block;
    block.hashPrevBlock = parent;

    CMutableTransaction tx;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vout[0].nValue = 0;

    block.vtx.push_back(MakeTransactionRef(tx));

    HeightStakeSnapshot previous;
    HybridDBTransition transition;

    BOOST_REQUIRE(BuildAuthenticatedBlockDBTransition(
        params, block, view, genesis,
        49999, 50000, previous, transition));

    BOOST_CHECK(transition.old_tip == parent);
    BOOST_CHECK(transition.new_tip == block.GetHash());
    BOOST_CHECK(!transition.previous.initialized);
    BOOST_CHECK(transition.next.initialized);
    BOOST_CHECK_EQUAL(transition.next.height, 50000);
    BOOST_CHECK(transition.next.tip == block.GetHash());

    BOOST_REQUIRE_EQUAL(transition.added_undo.size(), 1);
    BOOST_CHECK(transition.added_undo[0].block ==
                block.GetHash());

    BOOST_CHECK(transition.removed_undo.empty());


    // Verify successful rollback across activation.
    HybridDBTransition rollback;

    BOOST_REQUIRE(BuildHybridRollbackDBTransition(
        params, block.GetHash(), parent, 50000,
        transition.next,
        transition.added_undo[0],
        rollback));

    BOOST_CHECK(rollback.old_tip == block.GetHash());
    BOOST_CHECK(rollback.new_tip == parent);
    BOOST_CHECK(rollback.previous.initialized);
    BOOST_CHECK(!rollback.next.initialized);
    BOOST_CHECK(rollback.next.bonds.empty());
    BOOST_CHECK(rollback.next.claims.empty());
    BOOST_CHECK(rollback.added_undo.empty());

    BOOST_REQUIRE_EQUAL(rollback.removed_undo.size(), 1);
    BOOST_CHECK(rollback.removed_undo[0] == block.GetHash());

    // Reject incorrect undo records without changing output.
    auto wrong_undo = transition.added_undo[0];
    wrong_undo.block = wrong;

    BOOST_CHECK(!BuildHybridRollbackDBTransition(
        params, block.GetHash(), parent, 50000,
        transition.next, wrong_undo, rollback));

    BOOST_CHECK(rollback.new_tip == parent);

    const auto saved_tip = transition.new_tip;

    BOOST_CHECK(!BuildAuthenticatedBlockDBTransition(
        params, block, view, uint256{},
        49999, 50000, previous, transition));

    BOOST_CHECK(!BuildAuthenticatedBlockDBTransition(
        params, block, view, genesis,
        49999, 50001, previous, transition));

    BOOST_CHECK(!BuildAuthenticatedBlockDBTransition(
        params, block, view, genesis,
        49998, 49999, previous, transition));

    block.hashPrevBlock = wrong;

    BOOST_CHECK(!BuildAuthenticatedBlockDBTransition(
        params, block, view, genesis,
        49999, 50000, previous, transition));

    BOOST_CHECK(transition.new_tip == saved_tip);

    block.hashPrevBlock = parent;
    block.vtx.clear();

    BOOST_CHECK(!BuildAuthenticatedBlockDBTransition(
        params, block, view, genesis,
        49999, 50000, previous, transition));

    BOOST_CHECK(transition.new_tip == saved_tip);
    BOOST_CHECK(view.GetBestBlock() == parent);
    BOOST_CHECK(!previous.initialized);
}


BOOST_AUTO_TEST_CASE(hybrid_rollback_activation_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    uint256 parent;
    parent.SetHex("590001");

    uint256 block;
    block.SetHex("590002");

    uint256 wrong;
    wrong.SetHex("590003");

    HeightStakeSnapshot empty;
    HybridDBTransition output;
    HeightBlockUndo invalid_undo;

    // Reject rollback without an initialized ledger.
    BOOST_CHECK(!BuildHybridRollbackDBTransition(
        params, block, parent, 50000,
        empty, invalid_undo, output));

    // Reject rollback before activation.
    BOOST_CHECK(!BuildHybridRollbackDBTransition(
        params, block, parent, 49999,
        empty, invalid_undo, output));

    // Reject an invalid parent.
    BOOST_CHECK(!BuildHybridRollbackDBTransition(
        params, block, block, 50000,
        empty, invalid_undo, output));

    // Reject mismatched undo records.
    invalid_undo.block = wrong;

    BOOST_CHECK(!BuildHybridRollbackDBTransition(
        params, block, parent, 50000,
        empty, invalid_undo, output));

    BOOST_CHECK(output.new_tip.IsNull());
    BOOST_CHECK(output.removed_undo.empty());
}


BOOST_AUTO_TEST_CASE(hybrid_atomic_rollback_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    CCoinsViewDB db{
        {.path = "hybrid-atomic-rollback-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    uint256 parent;
    uint256 block;
    uint256 funding;

    parent.SetHex("593001");
    block.SetHex("593002");
    funding.SetHex("593003");

    CCoinsViewCache cache(&db);

    cache.SetBestBlock(parent);
    BOOST_REQUIRE(cache.Flush());

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {}, undo));

    HybridDBTransition forward;
    forward.old_tip = parent;
    forward.new_tip = block;
    forward.next = ledger.Snapshot();
    forward.added_undo.push_back(undo);

    const COutPoint outpoint{
        Txid::FromUint256(funding), 0};

    cache.AddCoin(
        outpoint,
        Coin(CTxOut(1000 * COIN,
                    CScript() << OP_TRUE),
             50000, false),
        false);

    cache.SetBestBlock(block);


    // Reject a cache backed by an unrelated database.
    CCoinsViewDB unrelated{
        {.path = "hybrid-unrelated-db-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    CCoinsViewCache wrong_cache(&unrelated);
    wrong_cache.SetBestBlock(block);

    BOOST_CHECK(!CommitHybridChainstate(
        db, wrong_cache, forward));

    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetBestBlock() == parent);
    BOOST_CHECK(!db.HaveCoin(outpoint));

    // Reject a nested cache before creating a journal.
    CCoinsViewCache nested(&cache);
    nested.SetBestBlock(block);

    BOOST_CHECK(!CommitHybridChainstate(
        db, nested, forward));

    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetBestBlock() == parent);

    BOOST_REQUIRE(CommitHybridChainstate(
        db, cache, forward));

    BOOST_CHECK(db.GetBestBlock() == block);
    BOOST_CHECK(db.HaveCoin(outpoint));

    HeightStakeSnapshot snapshot;
    HeightBlockUndo stored_undo;

    BOOST_REQUIRE(db.ReadStakeSnapshot(snapshot) ==
                  HybridStorageReadResult::FOUND);

    BOOST_REQUIRE(db.ReadStakeUndo(block, stored_undo) ==
                  HybridStorageReadResult::FOUND);

    HybridDBTransition rollback;

    BOOST_REQUIRE(BuildHybridRollbackDBTransition(
        params, block, parent, 50000,
        snapshot, stored_undo, rollback));

    CCoinsViewCache reverse(&db);

    BOOST_REQUIRE(reverse.SpendCoin(outpoint));
    reverse.SetBestBlock(parent);

    // Unauthorized rollback must not change storage.
    BOOST_CHECK(!reverse.FlushHybrid(rollback));
    BOOST_CHECK(db.GetBestBlock() == block);
    BOOST_CHECK(db.HaveCoin(outpoint));

    // Commit staking and UTXO rollback atomically.
    BOOST_REQUIRE(CommitHybridChainstate(
        db, reverse, rollback));

    BOOST_CHECK(db.GetBestBlock() == parent);
    BOOST_CHECK(!db.HaveCoin(outpoint));
    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetHeadBlocks().empty());

    HeightStakeSnapshot restored;
    const auto result = db.ReadStakeSnapshot(restored);

    BOOST_CHECK(result == HybridStorageReadResult::FOUND ||
                result == HybridStorageReadResult::MISSING);

    BOOST_CHECK(!restored.initialized);
    BOOST_CHECK(restored.bonds.empty());
    BOOST_CHECK(restored.claims.empty());

    HeightBlockUndo removed;

    BOOST_CHECK(db.ReadStakeUndo(block, removed) ==
                HybridStorageReadResult::MISSING);
}

BOOST_AUTO_TEST_CASE(hybrid_production_commit_roundtrip)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    CCoinsViewDB db{
        {.path = "hybrid-production-roundtrip-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    uint256 parent;
    uint256 block;
    uint256 funding;

    parent.SetHex("593001");
    block.SetHex("593002");
    funding.SetHex("593003");

    CCoinsViewErrorCatcher catcher(&db);
    CCoinsViewCache cache(&catcher);

    cache.SetBestBlock(parent);
    BOOST_REQUIRE(cache.Flush());

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {}, undo));

    HybridDBTransition forward;
    forward.old_tip = parent;
    forward.new_tip = block;
    forward.next = ledger.Snapshot();
    forward.added_undo.push_back(undo);

    const COutPoint outpoint{
        Txid::FromUint256(funding), 0};

    CCoinsViewCache child(&cache);

    child.AddCoin(
        outpoint,
        Coin(CTxOut(1000 * COIN,
                    CScript() << OP_TRUE),
             50000, false),
        false);

    child.SetBestBlock(block);

    BOOST_CHECK(child.HaveCoin(outpoint));
    BOOST_CHECK(!db.HaveCoin(outpoint));

    BOOST_REQUIRE(child.Flush());

    BOOST_CHECK(cache.HaveCoin(outpoint));
    BOOST_CHECK(cache.GetBestBlock() == block);
    BOOST_CHECK(db.GetBestBlock() == parent);
    BOOST_CHECK(!db.HaveCoin(outpoint));


    // Reject a cache backed by an unrelated database.
    CCoinsViewDB unrelated{
        {.path = "hybrid-unrelated-db-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    CCoinsViewCache wrong_cache(&unrelated);
    wrong_cache.SetBestBlock(block);

    BOOST_CHECK(!CommitHybridChainstate(
        db, wrong_cache, forward));

    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetBestBlock() == parent);
    BOOST_CHECK(!db.HaveCoin(outpoint));

    // Reject a nested cache before creating a journal.
    CCoinsViewCache nested(&cache);
    nested.SetBestBlock(block);

    BOOST_CHECK(!CommitHybridChainstate(
        db, nested, forward));

    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetBestBlock() == parent);

    BOOST_REQUIRE(CommitHybridChainstate(
        db, cache, forward, &catcher));

    BOOST_CHECK(db.GetBestBlock() == block);
    BOOST_CHECK(db.HaveCoin(outpoint));

    HeightStakeSnapshot snapshot;
    HeightBlockUndo stored_undo;

    BOOST_REQUIRE(db.ReadStakeSnapshot(snapshot) ==
                  HybridStorageReadResult::FOUND);

    BOOST_REQUIRE(db.ReadStakeUndo(block, stored_undo) ==
                  HybridStorageReadResult::FOUND);

    HybridDBTransition rollback;

    BOOST_REQUIRE(BuildHybridRollbackDBTransition(
        params, block, parent, 50000,
        snapshot, stored_undo, rollback));

    CCoinsViewCache reverse(&catcher);

    BOOST_REQUIRE(reverse.SpendCoin(outpoint));
    reverse.SetBestBlock(parent);

    // Unauthorized rollback must not change storage.
    BOOST_CHECK(!reverse.FlushHybrid(rollback));
    BOOST_CHECK(db.GetBestBlock() == block);
    BOOST_CHECK(db.HaveCoin(outpoint));

    // Commit staking and UTXO rollback atomically.
    BOOST_REQUIRE(CommitHybridChainstate(
        db, reverse, rollback, &catcher));

    BOOST_CHECK(db.GetBestBlock() == parent);
    BOOST_CHECK(!db.HaveCoin(outpoint));
    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetHeadBlocks().empty());

    HeightStakeSnapshot restored;
    const auto result = db.ReadStakeSnapshot(restored);

    BOOST_CHECK(result == HybridStorageReadResult::FOUND ||
                result == HybridStorageReadResult::MISSING);

    BOOST_CHECK(!restored.initialized);
    BOOST_CHECK(restored.bonds.empty());
    BOOST_CHECK(restored.claims.empty());

    HeightBlockUndo removed;

    BOOST_CHECK(db.ReadStakeUndo(block, removed) ==
                HybridStorageReadResult::MISSING);
}



BOOST_AUTO_TEST_CASE(hybrid_database_preparation_roundtrip)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;

    CCoinsViewDB db{
        {.path = "hybrid-preparation-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    CCoinsViewErrorCatcher catcher(&db);
    CCoinsViewCache cache(&catcher);

    uint256 parent;
    uint256 genesis;
    uint256 wrong;

    parent.SetHex("600001");
    genesis.SetHex("600002");
    wrong.SetHex("600003");

    cache.SetBestBlock(parent);
    BOOST_REQUIRE(cache.Flush());

    CBlock block;
    block.hashPrevBlock = parent;

    CMutableTransaction tx;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vout[0].nValue = 0;

    block.vtx.push_back(MakeTransactionRef(tx));

    HybridDBTransition forward;

    BOOST_CHECK(!PrepareHybridConnect(
        db, params, block, genesis, 49999, forward));

    BOOST_REQUIRE(PrepareHybridConnect(
        db, params, block, genesis, 50000, forward));

    BOOST_CHECK(forward.old_tip == parent);
    BOOST_CHECK(forward.new_tip == block.GetHash());
    BOOST_CHECK(forward.next.initialized);

    BOOST_CHECK(db.GetBestBlock() == parent);
    BOOST_CHECK(!db.HasPendingHybridTransition());

    cache.SetBestBlock(block.GetHash());

    BOOST_REQUIRE(CommitHybridChainstate(
        db, cache, forward, &catcher));

    HybridDBTransition rollback;

    BOOST_CHECK(!PrepareHybridDisconnect(
        db, params, wrong, parent, 50000, rollback));

    BOOST_REQUIRE(PrepareHybridDisconnect(
        db, params, block.GetHash(),
        parent, 50000, rollback));

    BOOST_CHECK(rollback.old_tip == block.GetHash());
    BOOST_CHECK(rollback.new_tip == parent);
    BOOST_CHECK(!rollback.next.initialized);

    BOOST_CHECK(db.GetBestBlock() == block.GetHash());
    BOOST_CHECK(!db.HasPendingHybridTransition());

    cache.SetBestBlock(parent);

    BOOST_REQUIRE(CommitHybridChainstate(
        db, cache, rollback, &catcher));

    BOOST_CHECK(db.GetBestBlock() == parent);
    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetHeadBlocks().empty());
}


BOOST_AUTO_TEST_CASE(hybrid_integrated_reward_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;
    params.nSubsidyHalvingInterval = 500000;

    HeightStakeSnapshot previous;

    SubsidySplit split;
    ValidatorPaymentPlan plan;

    BOOST_CHECK(!BuildHybridRewardPlan(
        params, 49999, previous, split, plan));

    BOOST_REQUIRE(BuildHybridRewardPlan(
        params, 50000, previous, split, plan));

    BOOST_CHECK_EQUAL(split.pow, 32 * COIN);
    BOOST_CHECK_EQUAL(split.pos, 32 * COIN);
    BOOST_CHECK_EQUAL(split.total, 64 * COIN);

    BOOST_CHECK(plan.valid);
    BOOST_CHECK(plan.payments.empty());
    BOOST_CHECK_EQUAL(plan.distributed, 0);
    BOOST_CHECK_EQUAL(plan.undistributed, 32 * COIN);

    CMutableTransaction tx;
    tx.vin.resize(1);
    tx.vout.resize(1);
    tx.vout[0].scriptPubKey = CScript() << OP_TRUE;

    tx.vout[0].nValue = 32 * COIN;

    BOOST_CHECK(CheckHybridBlockRewards(
        params, 50000, previous, CTransaction(tx), 0));

    tx.vout[0].nValue = 64 * COIN;

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, 50000, previous, CTransaction(tx), 0));

    tx.vout[0].nValue = 33 * COIN;

    BOOST_CHECK(CheckHybridBlockRewards(
        params, 50000, previous,
        CTransaction(tx), COIN));

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, 50000, previous,
        CTransaction(tx), 0));

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, 50000, previous,
        CTransaction(tx), -1));

    BOOST_CHECK(!BuildHybridRewardPlan(
        params, 50001, previous, split, plan));

    const auto halved = ProposedSubsidySplit(
        500000, 500000, 50000);

    BOOST_CHECK_EQUAL(halved.pow, 16 * COIN);
    BOOST_CHECK_EQUAL(halved.pos, 16 * COIN);
    BOOST_CHECK_EQUAL(halved.total, 32 * COIN);
}


BOOST_AUTO_TEST_CASE(hybrid_mining_snapshot_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;
    params.nSubsidyHalvingInterval = 500000;

    CCoinsViewDB db{
        {.path = "hybrid-mining-snapshot-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    CCoinsViewCache cache(&db);

    uint256 parent;
    uint256 block;
    uint256 wrong;

    parent.SetHex("607001");
    block.SetHex("607002");
    wrong.SetHex("607003");

    cache.SetBestBlock(parent);
    BOOST_REQUIRE(cache.Flush());

    HeightStakeSnapshot snapshot;

    BOOST_CHECK(!LoadHybridMiningSnapshot(
        db, params, parent, 49999, snapshot));

    BOOST_CHECK(!LoadHybridMiningSnapshot(
        db, params, uint256{}, 50000, snapshot));

    BOOST_REQUIRE(LoadHybridMiningSnapshot(
        db, params, parent, 50000, snapshot));

    BOOST_CHECK(!snapshot.initialized);

    BOOST_CHECK(!LoadHybridMiningSnapshot(
        db, params, parent, 50001, snapshot));

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {}, undo));

    HybridDBTransition forward;
    forward.old_tip = parent;
    forward.new_tip = block;
    forward.next = ledger.Snapshot();
    forward.added_undo.push_back(undo);

    cache.SetBestBlock(block);

    BOOST_REQUIRE(db.BeginStakeTransition(forward));

    BOOST_CHECK(!LoadHybridMiningSnapshot(
        db, params, block, 50001, snapshot));

    BOOST_REQUIRE(cache.FlushHybrid(forward));

    BOOST_REQUIRE(LoadHybridMiningSnapshot(
        db, params, block, 50001, snapshot));

    BOOST_CHECK(snapshot.initialized);
    BOOST_CHECK(snapshot.tip == block);
    BOOST_CHECK_EQUAL(snapshot.height, 50000);

    BOOST_CHECK(!LoadHybridMiningSnapshot(
        db, params, wrong, 50001, snapshot));

    BOOST_CHECK(snapshot.tip == block);

    SubsidySplit split;
    ValidatorPaymentPlan plan;

    BOOST_REQUIRE(BuildHybridRewardPlan(
        params, 50001, snapshot, split, plan));

    BOOST_CHECK_EQUAL(split.pow, 32 * COIN);
    BOOST_CHECK_EQUAL(split.pos, 32 * COIN);
    BOOST_CHECK(plan.valid);
}


BOOST_AUTO_TEST_CASE(hybrid_active_validator_reward_security)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;
    params.nSubsidyHalvingInterval = 500000;

    HeightStakeLedger ledger;

    uint256 first;
    uint256 funding;

    first.SetHex("615001");
    funding.SetHex("615002");

    const std::string validator =
        "0000000000000000000000000000000000615003";

    StakeEvent bond{};
    bond.type = StakeEventType::BOND;
    bond.validator = validator;
    bond.outpoint = StakeOutpoint{funding, 0};
    bond.committed = 1000 * COIN;

    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, first, 50000, {bond}, undo));

    BOOST_CHECK(ledger.IsLocked(bond.outpoint));

    SubsidySplit split;
    ValidatorPaymentPlan plan;

    BOOST_REQUIRE(BuildHybridRewardPlan(
        params, 50001, ledger.Snapshot(), split, plan));

    BOOST_CHECK(plan.payments.empty());

    uint256 tip = first;

    const uint32_t eligible =
        50000 + PROPOSED_MIN_CONFIRMATIONS;

    for (uint32_t height = 50001;
         height <= eligible;
         ++height) {

        uint256 next;
        next.SetHex(std::to_string(height));

        BOOST_REQUIRE(ledger.Apply(
            tip, next, height, {}, undo));

        tip = next;
    }

    BOOST_CHECK(ledger.IsBonded(validator));

    const auto snapshot = ledger.Snapshot();
    const int height = eligible + 1;

    BOOST_REQUIRE(BuildHybridRewardPlan(
        params, height, snapshot, split, plan));

    BOOST_REQUIRE(plan.valid);
    BOOST_REQUIRE_EQUAL(plan.payments.size(), 1);

    BOOST_CHECK_EQUAL(split.pow, 32 * COIN);
    BOOST_CHECK_EQUAL(split.pos, 32 * COIN);
    BOOST_CHECK_EQUAL(plan.distributed, 32 * COIN);
    BOOST_CHECK_EQUAL(plan.undistributed, 0);
    BOOST_CHECK_EQUAL(plan.payments[0].amount, 32 * COIN);

    CScript expected_script;

    BOOST_REQUIRE(ValidatorPayoutScript(
        validator, expected_script));

    BOOST_CHECK(plan.payments[0].script == expected_script);

    CMutableTransaction tx;

    tx.vin.resize(1);
    tx.vout.emplace_back(
        32 * COIN, CScript() << OP_TRUE);

    tx.vout.emplace_back(
        plan.payments[0].amount,
        plan.payments[0].script);

    BOOST_CHECK(CheckHybridBlockRewards(
        params, height, snapshot,
        CTransaction(tx), 0));

    // Reject an underpaid validator.
    auto invalid = tx;
    invalid.vout[1].nValue -= 1;

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, height, snapshot,
        CTransaction(invalid), 0));

    // Reject an overpaid validator.
    invalid = tx;
    invalid.vout[1].nValue += 1;

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, height, snapshot,
        CTransaction(invalid), 0));

    // Reject missing validator payment.
    invalid = tx;
    invalid.vout.pop_back();

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, height, snapshot,
        CTransaction(invalid), 0));

    // Reject redirecting the validator reward.
    invalid = tx;
    invalid.vout[1].scriptPubKey =
        CScript() << OP_FALSE;

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, height, snapshot,
        CTransaction(invalid), 0));

    // Reject duplicate validator payments.
    invalid = tx;
    invalid.vout.push_back(tx.vout[1]);

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, height, snapshot,
        CTransaction(invalid), 0));

    // Reject excess miner subsidy.
    invalid = tx;
    invalid.vout[0].nValue += 1;

    BOOST_CHECK(!CheckHybridBlockRewards(
        params, height, snapshot,
        CTransaction(invalid), 0));

    // Permit legitimate transaction fees.
    auto with_fees = tx;
    with_fees.vout[0].nValue += COIN;

    BOOST_CHECK(CheckHybridBlockRewards(
        params, height, snapshot,
        CTransaction(with_fees), COIN));
}


BOOST_FIXTURE_TEST_CASE(
    hybrid_signed_staking_integration, BasicTestingSetup)
{
    using namespace Consensus::Hybrid;

    Consensus::Params params{};
    params.nHybridActivationHeight = 50000;
    params.nSubsidyHalvingInterval = 500000;

    CCoinsViewDB db{
        {.path = "hybrid-signed-staking-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    CCoinsViewCache view(&db);

    uint256 parent;
    uint256 genesis;
    uint256 funding;
    uint256 fee_funding;
    uint256 nonce;

    parent.SetHex("618001");
    genesis.SetHex("618002");
    funding.SetHex("618003");
    fee_funding.SetHex("618004");
    nonce.SetHex("618005");

    CKey owner;
    owner.MakeNewKey(true);

    const CPubKey pub = owner.GetPubKey();
    const uint160 keyhash = Hash160(pub);

    const CScript collateral_script =
        CScript() << OP_0 <<
        std::vector<unsigned char>(
            keyhash.begin(), keyhash.end());

    const CAmount collateral = 1000 * COIN;

    const COutPoint stake_outpoint{
        Txid::FromUint256(funding), 0};

    view.AddCoin(
        stake_outpoint,
        Coin(CTxOut(collateral, collateral_script),
             49000, false),
        false);

    const COutPoint fee_outpoint{
        Txid::FromUint256(fee_funding), 0};

    view.AddCoin(
        fee_outpoint,
        Coin(CTxOut(COIN, CScript() << OP_TRUE),
             49000, false),
        false);

    view.SetBestBlock(parent);

    StakeEnvelope intent;
    intent.intent = StakeIntent::BOND;
    intent.outpoint = StakeOutpoint{funding, 0};
    intent.validator_id = keyhash;

    CMutableTransaction registration;

    registration.vin.emplace_back(fee_outpoint);

    registration.vout.emplace_back(
        COIN - 10000, collateral_script);

    registration.vout.emplace_back(
        0, EncodeStakeEnvelope(intent));

    StakeProofCarrier proof;
    proof.owner = pub;
    proof.nonce = nonce;

    const auto digest = BondTransactionDigest(
        CTransaction(registration),
        intent, pub, genesis, nonce,
        collateral, 50000);

    BOOST_REQUIRE(owner.Sign(
        digest, proof.signature));

    const auto carrier = EncodeStakeProofCarrier(proof);

    BOOST_REQUIRE(!carrier.empty());

    registration.vout.emplace_back(0, carrier);

    std::string policy_reason;

    BOOST_CHECK(!IsStandardTx(
        CTransaction(registration), 83U, true,
        CFeeRate(3000), policy_reason));

    BOOST_CHECK(IsStandardTx(
        CTransaction(registration), 83U, true,
        CFeeRate(3000), policy_reason, true));

    auto extra_data = registration;
    extra_data.vout.emplace_back(
        0, CScript() << OP_RETURN << OP_1);

    BOOST_CHECK(!IsStandardTx(
        CTransaction(extra_data), 83U, true,
        CFeeRate(3000), policy_reason, true));


    BOOST_REQUIRE(PreflightEmbeddedBondTransaction(
        CTransaction(registration),
        view, genesis, 49999, 50000));

    // Reject a modified registration transaction.
    auto modified = registration;
    modified.vout[0].nValue -= 1;

    BOOST_CHECK(!PreflightEmbeddedBondTransaction(
        CTransaction(modified),
        view, genesis, 49999, 50000));

    // Reject a registration replay at another height.
    BOOST_CHECK(!PreflightEmbeddedBondTransaction(
        CTransaction(registration),
        view, genesis, 50000, 50001));

    CBlock block;
    block.hashPrevBlock = parent;

    CMutableTransaction coinbase;
    coinbase.vin.resize(1);
    coinbase.vout.emplace_back(
        32 * COIN, CScript() << OP_TRUE);

    block.vtx.push_back(MakeTransactionRef(coinbase));
    block.vtx.push_back(MakeTransactionRef(registration));

    HeightStakeSnapshot previous;
    HybridDBTransition transition;

    BOOST_REQUIRE(BuildAuthenticatedBlockDBTransition(
        params, block, view, genesis,
        49999, 50000, previous, transition));

    BOOST_REQUIRE_EQUAL(transition.next.bonds.size(), 1);
    BOOST_REQUIRE_EQUAL(transition.next.claims.size(), 1);

    HeightStakeLedger ledger;

    BOOST_REQUIRE(ledger.Restore(transition.next));
    BOOST_CHECK(ledger.IsLocked(intent.outpoint));

    // Attempt unauthorized collateral spending.
    view.SetBestBlock(block.GetHash());

    CBlock spending_block;
    spending_block.hashPrevBlock = block.GetHash();

    CMutableTransaction spending;
    spending.vin.emplace_back(stake_outpoint);
    spending.vout.emplace_back(
        collateral - 10000,
        CScript() << OP_TRUE);

    spending_block.vtx.push_back(
        MakeTransactionRef(coinbase));

    spending_block.vtx.push_back(
        MakeTransactionRef(spending));

    BOOST_CHECK(!CheckBlockStakeAuthorization(
        spending_block, view, ledger,
        genesis, 50000, 50001));

    uint256 tip = block.GetHash();
    HeightBlockUndo undo;

    const uint32_t eligible =
        50000 + PROPOSED_MIN_CONFIRMATIONS;

    for (uint32_t height = 50001;
         height <= eligible;
         ++height) {

        uint256 next;
        next.SetHex(std::to_string(height));

        BOOST_REQUIRE(ledger.Apply(
            tip, next, height, {}, undo));

        tip = next;
    }

    BOOST_CHECK(ledger.IsBonded(keyhash.GetHex()));

    SubsidySplit split;
    ValidatorPaymentPlan plan;

    BOOST_REQUIRE(BuildHybridRewardPlan(
        params, eligible + 1,
        ledger.Snapshot(), split, plan));

    BOOST_REQUIRE_EQUAL(plan.payments.size(), 1);
    BOOST_CHECK_EQUAL(plan.distributed, 32 * COIN);
    BOOST_CHECK_EQUAL(plan.payments[0].amount, 32 * COIN);

    // Validator payments must return to the collateral owner.
    BOOST_CHECK(plan.payments[0].script == collateral_script);

    coinbase.vout.emplace_back(
        plan.payments[0].amount,
        plan.payments[0].script);

    BOOST_CHECK(CheckHybridBlockRewards(
        params, eligible + 1,
        ledger.Snapshot(),
        CTransaction(coinbase), 0));
}

BOOST_AUTO_TEST_CASE(hybrid_cache_flush_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-cache-security-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    uint256 parent;
    uint256 block;
    uint256 funding;

    parent.SetHex("49999");
    block.SetHex("50000");
    funding.SetHex("abcd541");

    CCoinsViewCache cache(&db);

    cache.SetBestBlock(parent);
    BOOST_REQUIRE(cache.Flush());

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {}, undo));

    HybridDBTransition transition;

    transition.old_tip = parent;
    transition.new_tip = block;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    const COutPoint outpoint{
        Txid::FromUint256(funding), 0};

    cache.AddCoin(
        outpoint,
        Coin(CTxOut(1000 * COIN,
                    CScript() << OP_TRUE),
             50000, false),
        false);

    cache.SetBestBlock(block);

    // Reject writes without an authorized journal.
    BOOST_CHECK(!cache.FlushHybrid(transition));
    BOOST_CHECK(cache.HaveCoin(outpoint));
    BOOST_CHECK(!db.HaveCoin(outpoint));
    BOOST_CHECK(db.GetBestBlock() == parent);

    BOOST_REQUIRE(db.BeginStakeTransition(transition));

    // Reject mismatched transition.
    auto invalid = transition;
    invalid.new_tip.SetHex("50001");

    BOOST_CHECK(!cache.FlushHybrid(invalid));
    BOOST_CHECK(cache.HaveCoin(outpoint));
    BOOST_CHECK(db.HasPendingHybridTransition());

    // Reject unsupported nested cache.
    CCoinsViewCache nested(&cache);
    nested.SetBestBlock(block);

    BOOST_CHECK(!nested.FlushHybrid(transition));
    BOOST_CHECK(db.HasPendingHybridTransition());

    // Exercise the production-style child-to-parent
    // cache handoff before the atomic database commit.
    uint256 nested_funding;
    nested_funding.SetHex("588001");

    const COutPoint nested_outpoint{
        Txid::FromUint256(nested_funding), 0};

    nested.AddCoin(
        nested_outpoint,
        Coin(CTxOut(64 * COIN, CScript() << OP_TRUE),
             50000, false),
        false);

    BOOST_CHECK(nested.HaveCoin(nested_outpoint));
    BOOST_CHECK(!db.HaveCoin(nested_outpoint));

    BOOST_REQUIRE(nested.Flush());

    BOOST_CHECK(cache.HaveCoin(nested_outpoint));
    BOOST_CHECK(!db.HaveCoin(nested_outpoint));
    BOOST_CHECK(db.HasPendingHybridTransition());

    // Complete the authorized atomic write.
    BOOST_REQUIRE(cache.FlushHybrid(transition));

    Coin nested_stored;
    BOOST_REQUIRE(db.GetCoin(
        nested_outpoint, nested_stored));

    BOOST_CHECK_EQUAL(
        nested_stored.out.nValue, 64 * COIN);

    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetHeadBlocks().empty());
    BOOST_CHECK(db.GetBestBlock() == block);

    Coin stored;
    BOOST_REQUIRE(db.GetCoin(outpoint, stored));
    BOOST_CHECK_EQUAL(stored.out.nValue, 1000 * COIN);

    HeightStakeSnapshot snapshot;

    BOOST_REQUIRE(
        db.ReadStakeSnapshot(snapshot) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(snapshot.tip == block);
    BOOST_CHECK_EQUAL(snapshot.height, 50000U);

    // Reject repeated completion.
    BOOST_CHECK(!cache.FlushHybrid(transition));
    BOOST_CHECK(db.GetBestBlock() == block);
}

BOOST_AUTO_TEST_CASE(hybrid_production_cache_security)
{
    using namespace Consensus::Hybrid;

    CCoinsViewDB db{
        {.path = "hybrid-production-cache-test",
         .cache_bytes = 1 << 23,
         .memory_only = true}, {}};

    CCoinsViewErrorCatcher catcher(&db);
    CCoinsViewCache cache(&catcher);

    uint256 parent, block, funding;

    parent.SetHex("49999");
    block.SetHex("50000");
    funding.SetHex("abcd545");

    cache.SetBestBlock(parent);

    BOOST_REQUIRE(cache.Flush());
    BOOST_CHECK(db.GetBestBlock() == parent);

    HeightStakeLedger ledger;
    HeightBlockUndo undo;

    BOOST_REQUIRE(ledger.Apply(
        uint256{}, block, 50000, {}, undo));

    HybridDBTransition transition;

    transition.old_tip = parent;
    transition.new_tip = block;
    transition.next = ledger.Snapshot();
    transition.added_undo.push_back(undo);

    const COutPoint outpoint{
        Txid::FromUint256(funding), 0};

    cache.AddCoin(
        outpoint,
        Coin(CTxOut(1000 * COIN,
                    CScript() << OP_TRUE),
             50000, false),
        false);

    cache.SetBestBlock(block);

    // Production wrapper must reject missing journals.
    BOOST_CHECK(!cache.FlushHybrid(transition));
    BOOST_CHECK(cache.HaveCoin(outpoint));
    BOOST_CHECK(!db.HaveCoin(outpoint));

    BOOST_REQUIRE(db.BeginStakeTransition(transition));

    // Reject incorrect transition identity.
    auto invalid = transition;
    invalid.new_tip.SetHex("50001");

    BOOST_CHECK(!cache.FlushHybrid(invalid));
    BOOST_CHECK(db.HasPendingHybridTransition());
    BOOST_CHECK(cache.HaveCoin(outpoint));

    // Reject a nested cache.
    CCoinsViewCache nested(&cache);
    nested.SetBestBlock(block);

    BOOST_CHECK(!nested.FlushHybrid(transition));

    // Reject an error catcher wrapping a nested cache.
    CCoinsViewErrorCatcher nested_catcher(&cache);
    CCoinsViewCache wrapped_nested(&nested_catcher);

    wrapped_nested.SetBestBlock(block);

    BOOST_CHECK(!wrapped_nested.FlushHybrid(transition));

    // Reject unsupported generic backed views.
    CCoinsViewBacked unsupported(&db);
    CCoinsViewCache unsupported_cache(&unsupported);

    unsupported_cache.SetBestBlock(block);

    BOOST_CHECK(!unsupported_cache.FlushHybrid(transition));

    BOOST_CHECK(db.HasPendingHybridTransition());
    BOOST_CHECK(!db.HaveCoin(outpoint));
    BOOST_CHECK(cache.HaveCoin(outpoint));

    // Complete through the production error catcher.
    BOOST_REQUIRE(cache.FlushHybrid(transition));

    BOOST_CHECK_EQUAL(cache.GetCacheSize(), 0U);
    BOOST_CHECK(!db.HasPendingHybridTransition());
    BOOST_CHECK(db.GetHeadBlocks().empty());
    BOOST_CHECK(db.GetBestBlock() == block);

    Coin stored;

    BOOST_REQUIRE(db.GetCoin(outpoint, stored));
    BOOST_CHECK_EQUAL(stored.out.nValue, 1000 * COIN);

    HeightStakeSnapshot snapshot;

    BOOST_REQUIRE(
        db.ReadStakeSnapshot(snapshot) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(snapshot.tip == block);
    BOOST_CHECK_EQUAL(snapshot.height, 50000U);

    HeightBlockUndo stored_undo;

    BOOST_REQUIRE(
        db.ReadStakeUndo(block, stored_undo) ==
        HybridStorageReadResult::FOUND);

    BOOST_CHECK(stored_undo.block == block);

    // Repeated completion must fail.
    BOOST_CHECK(!cache.FlushHybrid(transition));
    BOOST_CHECK(db.GetBestBlock() == block);
}
