//! The multicast table array (MTA) for a list of multicast addresses: e1000_hash_mc_addr() and the first half of
//! e1000e_update_mc_addr_list_generic() in mac.c. The caller writes the result to the MTA registers.
//!
//! Same result as mac.c for every register count it is used with (32 on the supported chips). A register count
//! that is not a power of two from 8 to 128 is refused: mac.c looped there forever looking for its bit shift.

/// MAX_MTA_REG in hw.h
pub const MAX_MTA_REG: usize = 128;

/// Fills shadow[..reg_count] with the hash bits of the 6-byte addresses in list (list.len() / 6 of them).
/// false, with nothing written, when reg_count is not one of 8, 16, 32, 64, 128 or shadow is shorter.
pub fn shadow(reg_count: u32, filter_type: u32, list: &[u8], shadow: &mut [u32]) -> bool {
    let regs = reg_count as usize;
    if !(8..=MAX_MTA_REG).contains(&regs) || !regs.is_power_of_two() || shadow.len() < regs {
        return false;
    }
    let shadow = &mut shadow[..regs];
    shadow.fill(0);

    // the number of left shifts that keep 0xff inside the mask: 0 for 8 registers .. 4 for 128
    let hash_mask = reg_count * 32 - 1;
    let mut bit_shift = 0u32;
    while hash_mask >> bit_shift != 0xff {
        bit_shift += 1;
    }
    bit_shift += match filter_type {
        1 => 1,
        2 => 2,
        3 => 4,
        _ => 0,
    };
    // at most 4 + 4

    for addr in list.chunks_exact(6) {
        let hash = hash_mask & (((addr[4] as u32) >> (8 - bit_shift)) | ((addr[5] as u32) << bit_shift));
        let reg = (hash >> 5) as usize & (regs - 1);
        shadow[reg] |= 1 << (hash & 0x1f);
    }
    true
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn example_of_mac_c() {
        // the example in the comment of e1000_hash_mc_addr(): 128 registers, address 01:AA:00:12:34:56. That
        // comment gives 0x163 for type 2, but its own formula, ((0x34 >> 2) | (0x56 << 6)) & 0xFFF, is 0x58D.
        let addr = [0x01, 0xaa, 0x00, 0x12, 0x34, 0x56];
        for (ty, hash) in [(0u32, 0x563u32), (1, 0xac6), (2, 0x58d), (3, 0x634)] {
            let mut s = [0u32; MAX_MTA_REG];
            assert!(shadow(128, ty, &addr, &mut s));
            assert_eq!(s[(hash >> 5) as usize], 1 << (hash & 0x1f));
            assert_eq!(s.iter().filter(|&&w| w != 0).count(), 1);
        }
        let mut s = [0u32; MAX_MTA_REG];
        assert!(!shadow(0, 0, &addr, &mut s));
        assert!(!shadow(48, 0, &addr, &mut s));
        assert!(!shadow(32, 0, &addr, &mut s[..31]));
    }
}
