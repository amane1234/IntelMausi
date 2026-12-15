//
//  mausi_core.h
//  IntelMausi
//
//  The parts of IntelMausi that only compute on numbers and packet bytes, implemented in Rust
//  (IntelMausiCoreRust, linked as target/obj/intelmausi_core.o). Tests/CoreDiff.cpp compares them with the code
//  they replaced. A build with MAUSI_RUST=NO keeps that code (MAUSI_RUST_NO is then defined).
//

#ifndef mausi_core_h
#define mausi_core_h

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Checksum offload setup of a transmitted packet, from the flags of mbuf_get_csum_requested(). */
typedef struct {
    uint32_t ctx_descs;      /* 1: write a context descriptor first (counted in numDescs), 0: none */
    uint32_t cmd;            /* command bits of every data descriptor */
    uint32_t word2;          /* upper.data of every data descriptor, before the VLAN tag */
    uint32_t ip_config;      /* context descriptor: lower_setup.ip_config */
    uint32_t tcp_config;     /* upper_setup.tcp_config */
    uint32_t cmd_and_length; /* cmd_and_length */
    uint32_t mss;            /* tcp_seg_setup.data */
} mausi_tx_offload;

void mausi_tx_offload_setup(uint32_t offload_flags, mausi_tx_offload *out);

/* A received descriptor. */
#define MAUSI_RX_ERROR    0 /* a frame error or a length the buffer cannot hold: count and drop */
#define MAUSI_RX_PACKET   1 /* the last (or only) buffer of a packet */
#define MAUSI_RX_PART     2 /* a buffer of a packet that goes on (jumbo frames) */
#define MAUSI_RX_FRAGMENT 3 /* no end of packet without jumbo frames: drop as too long */

typedef struct {
    uint32_t kind;       /* MAUSI_RX_* */
    uint32_t size;       /* bytes of the buffer that belong to the packet, without the CRC */
    uint16_t vlan;       /* VLAN tag, 0 for none */
    uint16_t reserved;
    uint32_t csum_flags; /* for mbuf_set_csum_performed() when not 0 */
    uint32_t csum_value;
} mausi_rx_info;

/* status, length, vlan: the write-back fields in host order. crc_size: CRC bytes at the end of the buffer (0 when
 * the hardware strips them). buffer_size: the size of the receive buffer. jumbo: packets may span buffers. */
void mausi_rx_decode(uint32_t status, uint16_t length, uint16_t vlan, uint32_t crc_size, uint32_t buffer_size,
                     bool jumbo, mausi_rx_info *out);

/* The multicast table array for count 6-byte addresses: fills shadow[0..reg_count). false, with nothing
 * written, for a register count other than 8, 16, 32, 64 or 128, or a shadow smaller than it. */
bool mausi_mta_shadow(uint32_t reg_count, uint32_t filter_type, const uint8_t *list, uint32_t count,
                      uint32_t *shadow, uint32_t shadow_size);

/* Whether a received frame is a UDP packet for the kernel debugger. */
bool mausi_is_kdp_packet(const uint8_t *data, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif /* mausi_core_h */
