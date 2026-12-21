//! What a received descriptor says (the write-back of an extended RX descriptor): whether its buffer is a packet,
//! part of one, or to be dropped, how many bytes of the buffer hold it, its VLAN tag and the checksum result to
//! put on the mbuf. This was spread over both rxInterrupt() and intelGetChecksumResult() in IntelMausiEthernet.cpp.
//!
//! The descriptor is written by the device, so its length is not trusted. Difference from that code, made on
//! purpose: a length larger than the receive buffer, or (when the CRC is not stripped) smaller than the CRC,
//! makes the buffer an error, counted and dropped like a frame error. Before, a length below 4 wrapped around
//! to a packet size of about 4 GB, and a length above the buffer size made replaceOrCopyPacket() and
//! mbuf_setlen() use bytes past the 2048-byte buffer.
//!
//! A second one: with the "ignore checksum" bit (IXSM) set the hardware has not checked anything, so there is no
//! checksum result, whatever the other bits say (as in e1000_rx_checksum() of the Linux driver). Before, the bit
//! was not looked at.

/// mausi_rx_info in mausi_core.h
#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct RxInfo {
    /// RX_ERROR, RX_PACKET, RX_PART or RX_FRAGMENT
    pub kind: u32,
    /// bytes of the buffer that belong to the packet (without the CRC)
    pub size: u32,
    /// VLAN tag, 0 for none
    pub vlan: u16,
    pub reserved: u16,
    /// for mbuf_set_csum_performed() when not 0
    pub csum_flags: u32,
    pub csum_value: u32,
}

/// a frame error or an impossible length: count it and drop the buffer (and any packet it continues)
pub const RX_ERROR: u32 = 0;
/// the last (or only) buffer of a packet
pub const RX_PACKET: u32 = 1;
/// a buffer of a packet that goes on in the next descriptor (jumbo frames)
pub const RX_PART: u32 = 2;
/// a buffer without end of packet when jumbo frames are off: dropped as too long
pub const RX_FRAGMENT: u32 = 3;

// defines.h, IntelMausiEthernet.h
const STAT_EOP: u32 = 0x02;
const STAT_IXSM: u32 = 0x04;
const STAT_VP: u32 = 0x08;
const STAT_UDPCS: u32 = 0x10;
const STAT_TCPCS: u32 = 0x20;
const STAT_IPPCS: u32 = 0x40;
const STATERR_TCPE: u32 = 0x2000_0000;
const STATERR_IPE: u32 = 0x4000_0000;
/// CE | SE | SEQ | CXE | RXE
const FRAME_ERR_MASK: u32 = 0x0100_0000 | 0x0200_0000 | 0x0400_0000 | 0x1000_0000 | 0x8000_0000;
const SPC_VLAN_MASK: u16 = 0x0fff;

// kpi_mbuf.h
pub const MBUF_CSUM_DID_IP: u32 = 0x0100;
pub const MBUF_CSUM_IP_GOOD: u32 = 0x0200;
pub const MBUF_CSUM_DID_DATA: u32 = 0x0400;
pub const MBUF_CSUM_PSEUDO_HDR: u32 = 0x0800;

/// status: status_error of the write-back, length and vlan: its length and vlan fields (host order).
/// crc: bytes of CRC at the end of the buffer (4, or 0 when the hardware strips it), buffer: the size of the
/// receive buffer. jumbo: packets may span buffers (the __PRIVATE_SPI__ rxInterrupt()).
pub fn decode(status: u32, length: u16, vlan: u16, crc: u32, buffer: u32, jumbo: bool) -> RxInfo {
    let mut info = RxInfo::default();
    let eop = status & STAT_EOP != 0;

    if !jumbo && !eop {
        info.kind = RX_FRAGMENT;
        return info;
    }
    let length = length as u32;
    if status & FRAME_ERR_MASK != 0 || length > buffer || length < crc {
        info.kind = RX_ERROR;
        return info;
    }

    info.kind = if eop { RX_PACKET } else { RX_PART };
    info.size = length - crc;
    if status & STAT_VP != 0 {
        info.vlan = vlan & SPC_VLAN_MASK;
    }
    if status & (STAT_IXSM | STATERR_IPE | STATERR_TCPE) == 0 {
        if status & STAT_IPPCS != 0 {
            info.csum_flags |= MBUF_CSUM_DID_IP | MBUF_CSUM_IP_GOOD;
        }
        if status & (STAT_TCPCS | STAT_UDPCS) != 0 {
            info.csum_flags |= MBUF_CSUM_DID_DATA | MBUF_CSUM_PSEUDO_HDR;
            // a valid checksum
            info.csum_value = 0xffff;
        }
    }
    info
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn cases() {
        let ok = 0x01 | STAT_EOP;
        let i = decode(ok | STAT_VP | STAT_IPPCS | STAT_TCPCS, 64, 0xf123, 4, 2048, false);
        assert_eq!((i.kind, i.size, i.vlan), (RX_PACKET, 60, 0x123));
        assert_eq!((i.csum_flags, i.csum_value), (0xf00, 0xffff));
        // a checksum error: no result
        assert_eq!(decode(ok | STAT_IPPCS | STATERR_IPE, 64, 0, 4, 2048, false).csum_flags, 0);
        // checksums ignored by the hardware: no result, but still a packet
        let i = decode(ok | STAT_IXSM | STAT_IPPCS | STAT_TCPCS, 64, 0, 4, 2048, false);
        assert_eq!((i.kind, i.size, i.csum_flags, i.csum_value), (RX_PACKET, 60, 0, 0));
        assert_eq!(decode(0x01, 64, 0, 4, 2048, false).kind, RX_FRAGMENT);
        assert_eq!(decode(0x01, 64, 0, 0, 2048, true).kind, RX_PART);
        assert_eq!(decode(ok | 0x8000_0000, 64, 0, 4, 2048, false).kind, RX_ERROR);
        // lengths the hardware should not write
        assert_eq!(decode(ok, 3, 0, 4, 2048, false).kind, RX_ERROR);
        assert_eq!(decode(ok, 2049, 0, 0, 2048, true).kind, RX_ERROR);
        assert_eq!(decode(ok, 4, 0, 4, 2048, false).size, 0);
    }
}
