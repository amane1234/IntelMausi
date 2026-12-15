//! isKdpPacket() of IntelMausiEthernet.cpp: whether a received frame is a UDP packet for the kernel debugger
//! (KDP_REMOTE_PORT). The frame comes from the network. Same result for every input.

const ETHER_HEADER: usize = 14;
/// struct kdp_udpiphdr: an IPv4 header without options (20 bytes, read as struct kdp_ipovly) and a UDP header
const UDPIP_HEADER: usize = 28;
const ETHERTYPE_IP: u16 = 0x0800;
const IPPROTO_UDP: u8 = 17;
/// kdp_support.h
pub const KDP_REMOTE_PORT: u16 = 41139;

pub fn is_kdp_packet(frame: &[u8]) -> bool {
    if frame.len() < ETHER_HEADER + UDPIP_HEADER {
        return false;
    }
    if u16::from_be_bytes([frame[12], frame[13]]) != ETHERTYPE_IP {
        return false;
    }
    let ip = &frame[ETHER_HEADER..ETHER_HEADER + UDPIP_HEADER];
    // ui_pr (ih_pr of struct kdp_ipovly) is the protocol byte of the IPv4 header
    if ip[9] != IPPROTO_UDP {
        return false;
    }
    // ip_hl, the low 4 bits of the first byte: no IP options (the original accepts a shorter header too)
    if ip[0] & 0x0f > 5 {
        return false;
    }
    // ui_dport: the UDP destination port, right after the 20-byte header
    u16::from_be_bytes([ip[22], ip[23]]) == KDP_REMOTE_PORT
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn frames() {
        let mut f = [0u8; 42];
        f[12] = 0x08;
        f[14] = 0x45;
        f[14 + 9] = 17;
        f[14 + 22..14 + 24].copy_from_slice(&KDP_REMOTE_PORT.to_be_bytes());
        assert!(is_kdp_packet(&f));
        assert!(!is_kdp_packet(&f[..41]));
        f[14] = 0x46;
        assert!(!is_kdp_packet(&f));
    }
}
