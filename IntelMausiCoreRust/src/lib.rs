//! The parts of IntelMausi that only compute on numbers and packet bytes, in Rust, with the C ABI of
//! IntelMausiEthernet/mausi_core.h:
//!   - tx.rs:  checksum offload setup of a transmitted packet (outputPacket(), outputStart(), sendPacket())
//!   - rx.rs:  decoding of a received descriptor and its checksum result (rxInterrupt(), intelGetChecksumResult())
//!   - mta.rs: the multicast table array (e1000e_update_mc_addr_list_generic() in mac.c)
//!   - kdp.rs: the kernel debugger packet check (isKdpPacket())
//!
//! `no_std`, no allocation, no globals; the object needs nothing from the kernel except memset/memcpy.
//! `panic=abort` with a trapping panic handler. Every module says where it differs from the code it replaced;
//! Tests/CoreDiff.cpp compares the two.

// `fuzzing` is set by cargo-fuzz (fuzz/): the crate then links into a std binary and uses its panic handler
#![cfg_attr(not(any(test, fuzzing)), no_std)]
#![allow(clippy::missing_safety_doc)]

pub mod kdp;
pub mod mta;
pub mod rx;
pub mod tx;

#[cfg(not(any(test, fuzzing)))]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo) -> ! {
    // Nothing here should panic. Should one slip in, trap (a kernel panic with a fault address) instead of hanging.
    #[cfg(target_arch = "x86_64")]
    unsafe {
        core::arch::asm!("ud2", options(noreturn))
    }
    #[cfg(not(target_arch = "x86_64"))]
    loop {}
}

/// A byte slice from a C pointer and length; an empty slice for NULL or 0.
unsafe fn bytes<'a>(p: *const u8, len: usize) -> &'a [u8] {
    if p.is_null() || len == 0 {
        &[]
    } else {
        core::slice::from_raw_parts(p, len)
    }
}

#[no_mangle]
pub unsafe extern "C" fn mausi_tx_offload_setup(offload_flags: u32, out: *mut tx::TxOffload) {
    if let Some(out) = out.as_mut() {
        *out = tx::offload(offload_flags);
    }
}

#[no_mangle]
pub unsafe extern "C" fn mausi_rx_decode(
    status: u32,
    length: u16,
    vlan: u16,
    crc_size: u32,
    buffer_size: u32,
    jumbo: bool,
    out: *mut rx::RxInfo,
) {
    if let Some(out) = out.as_mut() {
        *out = rx::decode(status, length, vlan, crc_size, buffer_size, jumbo);
    }
}

#[no_mangle]
pub unsafe extern "C" fn mausi_mta_shadow(
    reg_count: u32,
    filter_type: u32,
    list: *const u8,
    count: u32,
    shadow: *mut u32,
    shadow_size: u32,
) -> bool {
    if shadow.is_null() {
        return false;
    }
    let Some(len) = (count as usize).checked_mul(6) else { return false };
    let list = bytes(list, len);
    if list.len() != len {
        return false;
    }
    let shadow = core::slice::from_raw_parts_mut(shadow, shadow_size as usize);
    mta::shadow(reg_count, filter_type, list, shadow)
}

#[no_mangle]
pub unsafe extern "C" fn mausi_is_kdp_packet(data: *const u8, len: u32) -> bool {
    kdp::is_kdp_packet(bytes(data, len as usize))
}
