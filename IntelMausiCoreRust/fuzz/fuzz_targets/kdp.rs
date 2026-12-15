//! cargo +nightly fuzz run kdp: any received frame.
#![no_main]
use libfuzzer_sys::fuzz_target;

fuzz_target!(|frame: &[u8]| {
    let _ = intelmausi_core::kdp::is_kdp_packet(frame);
});
