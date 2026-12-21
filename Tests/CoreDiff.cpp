// Differential test of IntelMausiCoreRust (mausi_core.h) against the code it replaced (CoreReference.hpp), under
// ASan/UBSan. Both sides must agree everywhere, except in the cases where the Rust side was written to differ
// (each module of the crate names them), which are checked for that difference:
//   - TX offload: flags with none of the five handled checksums wrote an uncounted context descriptor before; the
//     Rust side asks for none.
//   - RX: a length above the buffer size or below the CRC size is an error on the Rust side.
//   - RX: no checksum result when the hardware ignored the checksums (IXSM), which was not looked at before.
//   - MTA: register counts other than 8..128 (powers of two) are refused (mac.c loops forever on most of them).
//
//   make -C Tests test            (CASES=n changes the number of random cases)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "CoreReference.hpp"
#include "../IntelMausiEthernet/mausi_core.h"

static uint64_t g_seed = 0x9e3779b97f4a7c15ull;
static uint64_t rnd() {
    g_seed ^= g_seed << 13; g_seed ^= g_seed >> 7; g_seed ^= g_seed << 17;
    return g_seed * 0x2545F4914F6CDD1Dull;
}
static uint32_t below(uint32_t n) { return n ? (uint32_t)(rnd() % n) : 0; }
static bool chance(uint32_t pct) { return below(100) < pct; }

static long g_checks = 0, g_fail = 0;
#define CHECK(cond, ...) do { g_checks++; if (!(cond)) { if (g_fail++ < 20) { fprintf(stderr, "FAIL %s:%d: %s  ", __FILE__, __LINE__, #cond); fprintf(stderr, __VA_ARGS__); fprintf(stderr, "\n"); } } } while (0)

// ---------------------------------------------------------------- TX

static long g_tx_uncounted = 0;
static void checkTx(UInt32 flags) {
    UInt32 mssIn = (UInt32)rnd();
    RefOffload r = refOffload(flags, mssIn);
    mausi_tx_offload o;
    memset(&o, 0xa5, sizeof(o));
    mausi_tx_offload_setup(flags, &o);
    CHECK(o.ctx_descs == r.numDescs, "flags %x ctx %u numDescs %u", flags, o.ctx_descs, r.numDescs);
    if (r.numDescs) {
        CHECK(r.context, "flags %x", flags);
        CHECK(o.cmd == r.cmd && o.word2 == r.word2 && o.cmd_and_length == r.len && o.mss == r.mss &&
              o.ip_config == r.ipConfig && o.tcp_config == r.tcpConfig, "flags %x: setup differs", flags);
    } else {
        // nothing to offload: no command bits, and no context descriptor (the original wrote one, uncounted,
        // when the flags were not 0)
        CHECK(o.cmd == 0 && o.word2 == 0 && r.cmd == 0 && r.word2 == 0, "flags %x", flags);
        if (r.context) g_tx_uncounted++;
    }
}

// ---------------------------------------------------------------- RX

struct RefRx { uint32_t kind, size; UInt16 vlan; FakeMbuf csum; };

// The decisions of the two rxInterrupt() functions of the master branch, in their order. jumbo: the
// __PRIVATE_SPI__ one (no CRC subtracted, packets spanning buffers); otherwise the other one.
static RefRx refRx(UInt32 status, UInt16 length, UInt16 vlan, UInt32 crcSize, bool jumbo) {
    RefRx r = {};
    UInt32 pktSize;
    UInt16 vlanTag;
    if (!jumbo && !(status & E1000_RXD_STAT_EOP)) { r.kind = MAUSI_RX_FRAGMENT; return r; }
    pktSize = jumbo ? length : length - crcSize;
    vlanTag = (status & E1000_RXD_STAT_VP) ? (vlan & E1000_RXD_SPC_VLAN_MASK) : 0;
    if (status & E1000_RXDEXT_ERR_FRAME_ERR_MASK) { r.kind = MAUSI_RX_ERROR; return r; }
    r.kind = (status & E1000_RXD_STAT_EOP) ? MAUSI_RX_PACKET : MAUSI_RX_PART;
    r.size = pktSize;
    r.vlan = vlanTag;
    intelGetChecksumResult(&r.csum, status);
    return r;
}

static long g_rx_bad_length = 0, g_rx_ixsm = 0;
static void checkRx(UInt32 status, UInt16 length, UInt16 vlan, UInt32 crc, bool jumbo) {
    const UInt32 buffer = 2048; // kRxBufferPktSize
    RefRx r = refRx(status, length, vlan, crc, jumbo);
    mausi_rx_info o;
    memset(&o, 0xa5, sizeof(o));
    mausi_rx_decode(status, length, vlan, crc, buffer, jumbo, &o);
    bool badLength = length > buffer || length < crc;
    if (r.kind == MAUSI_RX_FRAGMENT || r.kind == MAUSI_RX_ERROR) {
        CHECK(o.kind == r.kind, "status %x len %u: kind %u ref %u", status, length, o.kind, r.kind);
        return;
    }
    if (badLength) {
        g_rx_bad_length++;
        CHECK(o.kind == MAUSI_RX_ERROR, "status %x len %u crc %u: kind %u, a bad length", status, length, crc, o.kind);
        return;
    }
    CHECK(o.kind == r.kind && o.size == r.size && o.vlan == r.vlan, "status %x len %u: %u/%u/%u ref %u/%u/%u",
          status, length, o.kind, o.size, o.vlan, r.kind, r.size, r.vlan);
    if (status & E1000_RXD_STAT_IXSM) {
        if (r.csum.set) g_rx_ixsm++;
        CHECK(o.csum_flags == 0 && o.csum_value == 0, "status %x: csum %x/%x with IXSM", status, o.csum_flags, o.csum_value);
        return;
    }
    UInt32 flags = r.csum.set ? r.csum.flags : 0, value = r.csum.set ? r.csum.value : 0;
    CHECK(o.csum_flags == flags && o.csum_value == value, "status %x: csum %x/%x ref %x/%x", status,
          o.csum_flags, o.csum_value, flags, value);
}

static UInt32 randomStatus() {
    static const UInt32 bits[] = {E1000_RXD_STAT_DD, E1000_RXD_STAT_EOP, E1000_RXD_STAT_VP, E1000_RXD_STAT_UDPCS,
                                  E1000_RXD_STAT_TCPCS, E1000_RXD_STAT_IPPCS, E1000_RXDEXT_STATERR_TCPE,
                                  E1000_RXDEXT_STATERR_IPE, E1000_RXDEXT_STATERR_CE, E1000_RXDEXT_STATERR_SE,
                                  E1000_RXDEXT_STATERR_SEQ, E1000_RXDEXT_STATERR_CXE, E1000_RXDEXT_STATERR_RXE};
    if (chance(10)) return (UInt32)rnd();
    UInt32 s = E1000_RXD_STAT_DD | (chance(85) ? E1000_RXD_STAT_EOP : 0);
    for (UInt32 b : bits) if (chance(b >= 0x01000000 ? 8 : 40)) s |= b;
    if (chance(10)) s |= E1000_RXD_STAT_IXSM;
    return s;
}

// ---------------------------------------------------------------- MTA

static void checkMta(UInt16 regs, UInt32 type, const std::vector<UInt8> &list) {
    UInt32 count = (UInt32)(list.size() / 6);
    UInt8 *copy = list.empty() ? nullptr : (UInt8 *)malloc(list.size());
    if (copy) memcpy(copy, list.data(), list.size());
    e1000_hw hw;
    memset(&hw, 0, sizeof(hw));
    hw.mac.mta_reg_count = regs;
    hw.mac.mc_filter_type = type;
    e1000e_update_mc_addr_list_generic(&hw, copy, count);
    UInt32 shadow[MAX_MTA_REG];
    memset(shadow, 0xa5, sizeof(shadow));
    bool ok = mausi_mta_shadow(regs, type, copy, count, shadow, MAX_MTA_REG);
    CHECK(ok, "regs %u", regs);
    if (ok) CHECK(memcmp(shadow, hw.mac.mta_shadow, regs * sizeof(UInt32)) == 0, "regs %u type %u count %u", regs, type, count);
    free(copy);
}

// ---------------------------------------------------------------- KDP

static void checkKdp(const std::vector<UInt8> &frame) {
    UInt8 *p = frame.empty() ? nullptr : (UInt8 *)malloc(frame.size());
    if (p) memcpy(p, frame.data(), frame.size());
    bool r = p ? isKdpPacket(p, (UInt32)frame.size()) : false;
    bool o = mausi_is_kdp_packet(p, (UInt32)frame.size());
    CHECK(o == r, "kdp %d ref %d (len %zu)", o, r, frame.size());
    free(p);
}

static std::vector<UInt8> randomFrame() {
    std::vector<UInt8> f(chance(80) ? 42 + below(30) : below(50));
    for (auto &b : f) b = (UInt8)rnd();
    if (f.size() >= 42 && chance(80)) {
        f[12] = 0x08; f[13] = chance(90) ? 0x00 : (UInt8)rnd();
        f[14] = chance(70) ? 0x45 : (UInt8)rnd();
        f[23] = chance(80) ? 17 : (UInt8)rnd();
        if (chance(70)) { f[36] = KDP_REMOTE_PORT >> 8; f[37] = KDP_REMOTE_PORT & 0xff; }
    }
    return f;
}

int main() {
    long cases = getenv("CASES") ? atol(getenv("CASES")) : 200000;

    for (UInt32 f = 0; f < 0x10000; f++) checkTx(f);
    for (long i = 0; i < cases; i++) checkTx((UInt32)rnd());

    long rxKinds[4] = {};
    for (long i = 0; i < cases * 5; i++) {
        UInt32 status = randomStatus();
        UInt16 length = chance(20) ? (UInt16)rnd() : chance(50) ? (UInt16)below(8) : (UInt16)(2040 + below(16));
        if (chance(40)) length = (UInt16)(60 + below(1500));
        UInt32 crc = chance(50) ? 4 : 0;
        bool jumbo = chance(50);
        checkRx(status, length, (UInt16)rnd(), jumbo ? 0 : crc, jumbo);
        mausi_rx_info o;
        mausi_rx_decode(status, length, 0, jumbo ? 0 : crc, 2048, jumbo, &o);
        if (o.kind < 4) rxKinds[o.kind]++;
    }

    static const UInt16 regCounts[] = {8, 16, 32, 64, 128};
    for (long i = 0; i < cases / 10; i++) {
        std::vector<UInt8> list(6 * below(chance(10) ? 200 : 40));
        for (auto &b : list) b = (UInt8)rnd();
        checkMta(regCounts[below(5)], below(5), list);
    }
    // refused register counts: the Rust side must say no and leave the table alone (mac.c is not run here)
    for (UInt32 regs : {0u, 1u, 4u, 7u, 24u, 48u, 100u, 256u, 0xffffu}) {
        UInt32 shadow[MAX_MTA_REG];
        UInt8 addr[6] = {1, 2, 3, 4, 5, 6};
        memset(shadow, 0xa5, sizeof(shadow));
        CHECK(!mausi_mta_shadow(regs, 0, addr, 1, shadow, MAX_MTA_REG) && shadow[0] == 0xa5a5a5a5u, "regs %u", regs);
    }
    UInt32 small[8];
    CHECK(!mausi_mta_shadow(32, 0, nullptr, 0, small, 8), "short shadow");
    UInt32 table[32];
    CHECK(mausi_mta_shadow(32, 0, nullptr, 0, table, 32) && table[0] == 0, "empty list");

    for (long i = 0; i < cases; i++) checkKdp(randomFrame());

    printf("core: %ld checks, %ld failures (tx: %ld uncounted context descriptors avoided; rx: %ld bad lengths, "
           "%ld ignored checksums, kinds error %ld packet %ld part %ld fragment %ld)\n", g_checks, g_fail, g_tx_uncounted, g_rx_bad_length, g_rx_ixsm,
           rxKinds[0], rxKinds[1], rxKinds[2], rxKinds[3]);
    return g_fail ? 1 : 0;
}
