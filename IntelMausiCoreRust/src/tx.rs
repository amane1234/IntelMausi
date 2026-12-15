//! Checksum offload setup of a transmitted packet: the context descriptor and the command bits of its data
//! descriptors, from the offload flags the network stack requested (mbuf_get_csum_requested()). This was the same
//! block of code in outputPacket(), outputStart() and sendPacket() of IntelMausiEthernet.cpp.
//!
//! One difference from that code, made on purpose: it wrote a context descriptor whenever the flags were not 0,
//! but counted one in numDescs only for the five flags it handles. Flags with none of them (a request the driver
//! does not offer, such as MBUF_CSUM_PARTIAL) wrote one descriptor more than it reserved, so the data descriptors
//! ran one past the reserved range. Here ctx_descs says whether to write the context descriptor, and it is counted.

/// mausi_tx_offload in mausi_core.h (filled by mausi_tx_offload_setup())
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct TxOffload {
    /// 1: write a context descriptor (and count it), 0: none
    pub ctx_descs: u32,
    /// command bits of every data descriptor (lower.data, ORed with the segment length)
    pub cmd: u32,
    /// upper.data of every data descriptor, before the VLAN tag
    pub word2: u32,
    /// the context descriptor: lower_setup.ip_config, upper_setup.tcp_config, cmd_and_length, tcp_seg_setup.data
    pub ip_config: u32,
    pub tcp_config: u32,
    pub cmd_and_length: u32,
    pub mss: u32,
}

// IONetworkController.h (the same values as MBUF_CSUM_REQ_* in kpi_mbuf.h)
pub const CHECKSUM_IP: u32 = 0x0001;
pub const CHECKSUM_TCP: u32 = 0x0002;
pub const CHECKSUM_UDP: u32 = 0x0004;
pub const CHECKSUM_TCP_IPV6: u32 = 0x0020;
pub const CHECKSUM_UDP_IPV6: u32 = 0x0040;

// defines.h, IntelMausiEthernet.h
const TXD_CMD_DEXT: u32 = 0x2000_0000;
const TXD_DTYP_D: u32 = 0x0010_0000;
const TXD_CMD_TCP: u32 = 0x0100_0000;
const TXD_CMD_IP: u32 = 0x0200_0000;
const TXD_OPTS_IXSM: u32 = 0x0000_0100;
const TXD_OPTS_TXSM: u32 = 0x0000_0200;

/// (end << 16) | (offset << 8) | start: where the hardware sums and where it puts the checksum, from the start
/// of the frame. IPv4 header: 14..=33, checksum at 14 + 10. TCP/UDP after a 20-byte IPv4 header at 34 or a 40-byte
/// IPv6 header at 54, checksum at +16 (TCP) or +6 (UDP), to the end of the packet (end 0).
const fn csum(start: u32, offset: u32, end: u32) -> u32 {
    (end << 16) | (offset << 8) | start
}
const ETH_HLEN: u32 = 14;
const L4_V4: u32 = 34;
const L4_V6: u32 = 54;
const IPV4: u32 = csum(ETH_HLEN, ETH_HLEN + 10, ETH_HLEN + 20 - 1);
const IPV6: u32 = csum(ETH_HLEN, 0, 0);
const TCPV4: u32 = csum(L4_V4, L4_V4 + 16, 0);
const UDPV4: u32 = csum(L4_V4, L4_V4 + 6, 0);
const TCPV6: u32 = csum(L4_V6, L4_V6 + 16, 0);
const UDPV6: u32 = csum(L4_V6, L4_V6 + 6, 0);

/// The setup for the requested offload flags. The first of TCP, UDP, IP, TCP/IPv6, UDP/IPv6 that is set decides,
/// in that order.
pub fn offload(flags: u32) -> TxOffload {
    let (ip_config, tcp_config, cmd_and_length, word2) = if flags & CHECKSUM_TCP != 0 {
        (IPV4, TCPV4, TXD_CMD_DEXT | TXD_CMD_IP | TXD_CMD_TCP, TXD_OPTS_TXSM | TXD_OPTS_IXSM)
    } else if flags & CHECKSUM_UDP != 0 {
        (IPV4, UDPV4, TXD_CMD_DEXT | TXD_CMD_IP, TXD_OPTS_TXSM | TXD_OPTS_IXSM)
    } else if flags & CHECKSUM_IP != 0 {
        (IPV4, 0, TXD_CMD_DEXT | TXD_CMD_IP, TXD_OPTS_IXSM)
    } else if flags & CHECKSUM_TCP_IPV6 != 0 {
        (IPV6, TCPV6, TXD_CMD_DEXT | TXD_CMD_TCP, TXD_OPTS_TXSM)
    } else if flags & CHECKSUM_UDP_IPV6 != 0 {
        (IPV6, UDPV6, TXD_CMD_DEXT, TXD_OPTS_TXSM)
    } else {
        return TxOffload::default();
    };
    TxOffload {
        ctx_descs: 1,
        cmd: TXD_CMD_DEXT | TXD_DTYP_D,
        word2,
        ip_config,
        tcp_config,
        cmd_and_length,
        mss: 0,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn values() {
        // kIPv4CSum*: start 14, offset 24, end 33
        assert_eq!(IPV4, 33 << 16 | 24 << 8 | 14);
        assert_eq!(TCPV4, 50 << 8 | 34);
        assert_eq!(UDPV6, 60 << 8 | 54);
        assert_eq!(offload(0), TxOffload::default());
        assert_eq!(offload(0x1000).ctx_descs, 0);
        // TCP wins over IP
        assert_eq!(offload(CHECKSUM_TCP | CHECKSUM_IP).tcp_config, TCPV4);
        assert_eq!(offload(CHECKSUM_UDP_IPV6).cmd_and_length, TXD_CMD_DEXT);
    }
}
