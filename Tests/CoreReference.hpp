// The code that IntelMausiCoreRust replaced, copied unchanged from the master branch (3797f58) and the kdp
// structures of MacKernelSDK's kdp_support.h, for the host test CoreDiff.cpp. Kernel types and calls are stood
// in for by CoreCompat.h. The offload block is wrapped in a function, and the MTA register writes are left out.
// The two rxInterrupt() functions are not copied, only their decisions (in CoreDiff.cpp).

#ifndef CORE_REFERENCE_HPP
#define CORE_REFERENCE_HPP

#include "CoreCompat.h"

// ---- IntelMausiEthernet.h
/* IP specific stuff */
#define kMinL4HdrOffsetV4 34
#define kMinL4HdrOffsetV6 54

#define kIPv4CSumStart      ETH_HLEN
#define kIPv4CSumOffset     (offsetof(struct iphdr, check) + kIPv4CSumStart)
#define kIPv4CSumEnd        (sizeof(struct iphdr) + kIPv4CSumStart - 1)

#define kUDPv4CSumStart     kMinL4HdrOffsetV4
#define kUDPv4CSumOffset    (offsetof(struct udphdr, uh_sum) + kMinL4HdrOffsetV4)
#define kUDPv4CSumEnd       0

#define kTCPv4CSumStart     kMinL4HdrOffsetV4
#define kTCPv4CSumOffset    (offsetof(struct tcphdr, th_sum) + kMinL4HdrOffsetV4)
#define kTCPv4CSumEnd       0

#define kIPv6CSumStart      ETH_HLEN
#define kIPv6CSumOffset     0
#define kIPv6CSumEnd        0

#define kTCPv6CSumStart     kMinL4HdrOffsetV6
#define kTCPv6CSumOffset    (offsetof(struct tcphdr, th_sum) + kMinL4HdrOffsetV6)
#define kTCPv6CSumEnd       0

#define kUDPv6CSumStart     kMinL4HdrOffsetV6
#define kUDPv6CSumOffset    (offsetof(struct udphdr, uh_sum) + kMinL4HdrOffsetV6)
#define kUDPv6CSumEnd       0

#define E1000_RXD_STAT_IPPCS        0x40            /* IP xsum calculated */
#define E1000_RXDEXT_STATERR_TCPE   0x20000000
#define E1000_RXDEXT_STATERR_IPE    0x40000000
#define E1000_TX_FLAGS_VLAN_SHIFT    16
#define E1000_TXD_OPTS_IXSM     0x00000100
#define E1000_TXD_OPTS_TXSM     0x00000200

// ---- kdp_support.h (MacKernelSDK)
struct kdp_ether_header {
	u_char  ether_dhost[ETHER_ADDR_LEN];
	u_char  ether_shost[ETHER_ADDR_LEN];
	u_short ether_type;
};

struct kdp_in_addr {
	uint32_t s_addr;
};

struct kdp_ipovly {
	uint32_t ih_next, ih_prev;	/* for protocol sequence q's */
	u_char  ih_x1;			/* (unused) */
	u_char  ih_pr;			/* protocol */
	short   ih_len;			/* protocol length */
	struct  kdp_in_addr ih_src;	/* source internet address */
	struct  kdp_in_addr ih_dst;	/* destination internet address */
};

struct kdp_udphdr {
	u_short uh_sport;		/* source port */
	u_short uh_dport;		/* destination port */
	short   uh_ulen;		/* udp length */
	u_short uh_sum;			/* udp checksum */
};

struct  kdp_udpiphdr {
	struct  kdp_ipovly ui_i;	/* overlaid ip structure */
	struct  kdp_udphdr ui_u;	/* udp header */
};

#define	ui_next		ui_i.ih_next
#define	ui_prev		ui_i.ih_prev
#define	ui_x1		ui_i.ih_x1
#define	ui_pr		ui_i.ih_pr
#define	ui_len		ui_i.ih_len
#define	ui_src		ui_i.ih_src
#define	ui_dst		ui_i.ih_dst
#define	ui_sport	ui_u.uh_sport
#define	ui_dport	ui_u.uh_dport
#define	ui_ulen		ui_u.uh_ulen
#define	ui_sum		ui_u.uh_sum

struct kdp_ip {
	union {
		uint32_t ip_w;
		struct {
			unsigned int
#ifdef __LITTLE_ENDIAN__
		ip_xhl:4,	/* header length */
		ip_xv:4,	/* version */
		ip_xtos:8,	/* type of service */
		ip_xlen:16;	/* total length */
#endif
#ifdef __BIG_ENDIAN__
		ip_xv:4,	/* version */
		ip_xhl:4,	/* header length */
		ip_xtos:8,	/* type of service */
		ip_xlen:16;	/* total length */
#endif
		} ip_x;
	} ip_vhltl;
	u_short ip_id;			/* identification */
	short   ip_off;			/* fragment offset field */
#define	IP_DF 0x4000			/* dont fragment flag */
#define	IP_MF 0x2000			/* more fragments flag */
#define	IP_OFFMASK 0x1fff		/* mask for fragmenting bits */
	u_char  ip_ttl;			/* time to live */
	u_char  ip_p;			/* protocol */
	u_short ip_sum;			/* checksum */
	struct  kdp_in_addr ip_src,ip_dst;  /* source and dest address */
};

#define	ip_v		ip_vhltl.ip_x.ip_xv
#define	ip_hl		ip_vhltl.ip_x.ip_xhl
#define	ip_tos		ip_vhltl.ip_x.ip_xtos
#define	ip_len		ip_vhltl.ip_x.ip_xlen

// ---- IntelMausiEthernet.cpp

struct RefOffload { UInt32 numDescs, cmd, word2, len, mss, ipConfig, tcpConfig; bool context; };

// the offload block of outputPacket() (the same in outputStart() and sendPacket())
static RefOffload refOffload(UInt32 offloadFlags, UInt32 mss)
{
    UInt32 numDescs = 0, cmd = 0, word2 = 0, len = 0, ipConfig = 0, tcpConfig = 0;

    if (offloadFlags & (kChecksumUDPIPv6 | kChecksumTCPIPv6 | kChecksumIP | kChecksumUDP | kChecksumTCP)) {
        numDescs = 1;
        cmd = (E1000_TXD_CMD_DEXT | E1000_TXD_DTYP_D);

        if (offloadFlags & kChecksumTCP) {
            ipConfig = ((kIPv4CSumEnd << 16) | (kIPv4CSumOffset << 8) | kIPv4CSumStart);
            tcpConfig = ((kTCPv4CSumEnd << 16) | (kTCPv4CSumOffset << 8) | kTCPv4CSumStart);
            len = (E1000_TXD_CMD_DEXT | E1000_TXD_CMD_IP | E1000_TXD_CMD_TCP);
            mss = 0;

            word2 = (E1000_TXD_OPTS_TXSM | E1000_TXD_OPTS_IXSM);
        } else if (offloadFlags & kChecksumUDP) {
            ipConfig = ((kIPv4CSumEnd << 16) | (kIPv4CSumOffset << 8) | kIPv4CSumStart);
            tcpConfig = ((kUDPv4CSumEnd << 16) | (kUDPv4CSumOffset << 8) | kUDPv4CSumStart);
            len = (E1000_TXD_CMD_DEXT | E1000_TXD_CMD_IP);
            mss = 0;

            word2 = (E1000_TXD_OPTS_TXSM | E1000_TXD_OPTS_IXSM);
        } else if (offloadFlags & kChecksumIP) {
            ipConfig = ((kIPv4CSumEnd << 16) | (kIPv4CSumOffset << 8) | kIPv4CSumStart);
            tcpConfig = 0;
            mss = 0;
            len = (E1000_TXD_CMD_DEXT | E1000_TXD_CMD_IP);

            word2 = E1000_TXD_OPTS_IXSM;
        } else if (offloadFlags & kChecksumTCPIPv6) {
            ipConfig = ((kIPv6CSumEnd << 16) | (kIPv6CSumOffset << 8) | kIPv6CSumStart);
            tcpConfig = ((kTCPv6CSumEnd << 16) | (kTCPv6CSumOffset << 8) | kTCPv6CSumStart);
            len = (E1000_TXD_CMD_DEXT | E1000_TXD_CMD_TCP);
            mss = 0;

            word2 = E1000_TXD_OPTS_TXSM;
        } else if (offloadFlags & kChecksumUDPIPv6) {
            ipConfig = ((kIPv6CSumEnd << 16) | (kIPv6CSumOffset << 8) | kIPv6CSumStart);
            tcpConfig = ((kUDPv6CSumEnd << 16) | (kUDPv6CSumOffset << 8) | kUDPv6CSumStart);
            len = E1000_TXD_CMD_DEXT;
            mss = 0;

            word2 = E1000_TXD_OPTS_TXSM;
        }
    }

    // "Setup the context descriptor for TSO or checksum offload": if (offloadFlags)
    return RefOffload { numDescs, cmd, word2, len, mss, ipConfig, tcpConfig, offloadFlags != 0 };
}

static inline void intelGetChecksumResult(mbuf_t m, UInt32 status)
{
    if (!(status & (E1000_RXDEXT_STATERR_IPE | E1000_RXDEXT_STATERR_TCPE))) {
        mbuf_csum_performed_flags_t performed = 0;
        UInt32 value = 0;

        if (status & E1000_RXD_STAT_IPPCS)
            performed |= (MBUF_CSUM_DID_IP | MBUF_CSUM_IP_GOOD);

        if (status & (E1000_RXD_STAT_TCPCS | E1000_RXD_STAT_UDPCS)) {
            performed |= (MBUF_CSUM_DID_DATA | MBUF_CSUM_PSEUDO_HDR);
            value = 0xffff; // fake a valid checksum value
        }
        if (performed)
            mbuf_set_csum_performed(m, performed, value);
    }
}


static bool isKdpPacket(UInt8 *data, UInt32 len)
{
    struct kdp_ether_header *eh = NULL;
    struct kdp_udpiphdr aligned_ui, *ui = &aligned_ui;
    struct kdp_ip aligned_ip, *ip = &aligned_ip;
    unsigned int off = 0;

    if (len < (sizeof (struct kdp_ether_header) + sizeof (struct kdp_udpiphdr)))
        return false;

    eh = (struct kdp_ether_header *)&data[off];

    off += sizeof (struct kdp_ether_header);
    if (ntohs(eh->ether_type) != ETHERTYPE_IP) {
        return false;
    }

    bcopy((char *)&data[off], (char *)ui, sizeof(*ui));
    bcopy((char *)&data[off], (char *)ip, sizeof(*ip));

    if (ui->ui_pr != IPPROTO_UDP) {
        return false;
    }

    if (ip->ip_hl > (sizeof (struct kdp_ip) >> 2)) {
        return false;
    }

    if (ntohs(ui->ui_dport) != KDP_REMOTE_PORT) {
        return false;
    }

    return true;
}


// ---- mac.c
static u32 e1000_hash_mc_addr(struct e1000_hw *hw, u8 *mc_addr)
{
    u32 hash_value, hash_mask;
    u8 bit_shift = 0;

    /* Register count multiplied by bits per register */
    hash_mask = (hw->mac.mta_reg_count * 32) - 1;

    /* For a mc_filter_type of 0, bit_shift is the number of left-shifts
     * where 0xFF would still fall within the hash mask.
     */
    while (hash_mask >> bit_shift != 0xFF)
        bit_shift++;

    /* The portion of the address that is used for the hash table
     * is determined by the mc_filter_type setting.
     * The algorithm is such that there is a total of 8 bits of shifting.
     * The bit_shift for a mc_filter_type of 0 represents the number of
     * left-shifts where the MSB of mc_addr[5] would still fall within
     * the hash_mask.  Case 0 does this exactly.  Since there are a total
     * of 8 bits of shifting, then mc_addr[4] will shift right the
     * remaining number of bits. Thus 8 - bit_shift.  The rest of the
     * cases are a variation of this algorithm...essentially raising the
     * number of bits to shift mc_addr[5] left, while still keeping the
     * 8-bit shifting total.
     *
     * For example, given the following Destination MAC Address and an
     * mta register count of 128 (thus a 4096-bit vector and 0xFFF mask),
     * we can see that the bit_shift for case 0 is 4.  These are the hash
     * values resulting from each mc_filter_type...
     * [0] [1] [2] [3] [4] [5]
     * 01  AA  00  12  34  56
     * LSB           MSB
     *
     * case 0: hash_value = ((0x34 >> 4) | (0x56 << 4)) & 0xFFF = 0x563
     * case 1: hash_value = ((0x34 >> 3) | (0x56 << 5)) & 0xFFF = 0xAC6
     * case 2: hash_value = ((0x34 >> 2) | (0x56 << 6)) & 0xFFF = 0x163
     * case 3: hash_value = ((0x34 >> 0) | (0x56 << 8)) & 0xFFF = 0x634
     */
    switch (hw->mac.mc_filter_type) {
    default:
    case 0:
        break;
    case 1:
        bit_shift += 1;
        break;
    case 2:
        bit_shift += 2;
        break;
    case 3:
        bit_shift += 4;
        break;
    }

    hash_value = hash_mask & (((mc_addr[4] >> (8 - bit_shift)) |
                   (((u16)mc_addr[5]) << bit_shift)));

    return hash_value;
}


static void e1000e_update_mc_addr_list_generic(struct e1000_hw *hw,
                    u8 *mc_addr_list, u32 mc_addr_count)
{
    u32 hash_value, hash_bit, hash_reg;
    int i;

    /* clear mta_shadow */
    memset(&hw->mac.mta_shadow, 0, sizeof(hw->mac.mta_shadow));

    /* update mta_shadow from mc_addr_list */
    for (i = 0; (u32)i < mc_addr_count; i++) {
        hash_value = e1000_hash_mc_addr(hw, mc_addr_list);

        hash_reg = (hash_value >> 5) & (hw->mac.mta_reg_count - 1);
        hash_bit = hash_value & 0x1F;

        hw->mac.mta_shadow[hash_reg] |= BIT(hash_bit);
        mc_addr_list += (ETH_ALEN);
    }

    /* replace the entire MTA table: registers, left out here */
}

#endif /* CORE_REFERENCE_HPP */
