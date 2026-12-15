//! cargo +nightly fuzz run mta: any register count, filter type and address list.
#![no_main]
use intelmausi_core::mta;
use libfuzzer_sys::fuzz_target;

fuzz_target!(|d: (u8, u8, &[u8])| {
    let (regs, ty, list) = d;
    let mut shadow = [0u32; mta::MAX_MTA_REG];
    if mta::shadow(regs as u32, ty as u32, list, &mut shadow) {
        assert!(shadow[regs as usize..].iter().all(|&w| w == 0));
    }
});
