//! cargo +nightly fuzz run rx: any descriptor must decode without a panic (a trap in the kext), and a packet's
//! size must fit the buffer.
#![no_main]
use intelmausi_core::rx;
use libfuzzer_sys::fuzz_target;

fuzz_target!(|d: (u32, u16, u16, bool, bool)| {
    let (status, length, vlan, crc4, jumbo) = d;
    let crc = if crc4 && !jumbo { 4 } else { 0 };
    let i = rx::decode(status, length, vlan, crc, 2048, jumbo);
    if i.kind == rx::RX_PACKET || i.kind == rx::RX_PART {
        assert!(i.size + crc <= 2048);
        assert!(i.vlan <= 0x0fff);
    } else {
        assert_eq!(i.size, 0);
    }
});
