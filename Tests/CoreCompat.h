// Stand-ins for the kernel headers that the code in CoreReference.hpp uses, so the host test builds without
// MacKernelSDK. Layouts and values are those of the SDK (IONetworkController.h, kpi_mbuf.h, kdp_support.h).

#ifndef CORE_COMPAT_H
#define CORE_COMPAT_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <arpa/inet.h>
#include <netinet/ip.h>
#include <netinet/tcp.h>
#include <netinet/udp.h>
#include <sys/types.h>

#ifndef __LITTLE_ENDIAN__
#define __LITTLE_ENDIAN__ 1
#endif

typedef uint8_t UInt8;
typedef uint16_t UInt16;
typedef uint32_t UInt32;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

#define BIT(n) (1UL << (n))
#include "../IntelMausiEthernet/defines.h"

#define ETH_HLEN 14
#define ETH_ALEN 6
#define ETHER_ADDR_LEN 6
#define ETHERTYPE_IP 0x0800
#define KDP_REMOTE_PORT 41139

enum { kChecksumIP = 0x0001, kChecksumTCP = 0x0002, kChecksumUDP = 0x0004, kChecksumTCPIPv6 = 0x0020,
       kChecksumUDPIPv6 = 0x0040 };

typedef uint32_t mbuf_csum_performed_flags_t;
enum { MBUF_CSUM_DID_IP = 0x0100, MBUF_CSUM_IP_GOOD = 0x0200, MBUF_CSUM_DID_DATA = 0x0400,
       MBUF_CSUM_PSEUDO_HDR = 0x0800 };

// mbuf_set_csum_performed() records what intelGetChecksumResult() set
struct FakeMbuf { bool set; uint32_t flags, value; };
typedef FakeMbuf *mbuf_t;
static inline int mbuf_set_csum_performed(mbuf_t m, mbuf_csum_performed_flags_t flags, uint32_t value) {
    m->set = true; m->flags = flags; m->value = value;
    return 0;
}

#define MAX_MTA_REG 128
struct e1000_mac_info { u32 mc_filter_type; u16 mta_reg_count; u32 mta_shadow[MAX_MTA_REG]; };
struct e1000_hw { struct e1000_mac_info mac; };

#endif /* CORE_COMPAT_H */
