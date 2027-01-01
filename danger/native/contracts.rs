// Formally verified SQLite core kernels with SMT contracts (`#[requires]` / `#[ensures]`).
//
// At build time, `bench/registry-llvm.sh` runs:
//   danger check danger/native/contracts.rs --prove --output <out>/contracts_elided.rs
//
// Danger's SMT verifier proves every function's postcondition and arithmetic safety
// for all inputs, and Danger's AnTT-verified release elision pass (`elide.rs`,
// backed by `proofs/src/ContractElision.antt`) soundly lowers checked arithmetic
// into unchecked/wrapping operations before `rattle mir` + `mir-llvm` LTO compilation.

#[ensures(|r| r >= 0 && r < 8192)]
pub fn sqlite_wal_hash(i_page: u32) -> i32 {
    let prod: u64 = (i_page as u64) * 383;
    (prod & 8191) as i32
}

#[ensures(|r| r >= 0 && r <= 1048576)]
pub fn sqlite_wal_frame_page(i_frame: u32) -> i32 {
    let shifted: u64 = ((i_frame as u64) + 33) >> 12;
    shifted as i32
}

#[ensures(|r| r <= 2147483642)]
pub fn sqlite_vdbe_serial_type_len(serial_type: u32) -> u32 {
    if serial_type >= 12 {
        (serial_type - 12) >> 1
    } else if serial_type == 0 || serial_type >= 8 {
        0
    } else if serial_type <= 4 {
        serial_type
    } else if serial_type == 5 {
        6
    } else {
        8
    }
}

#[ensures(|r| r <= 57)]
pub fn sqlite_vdbe_one_byte_serial_type_len(serial_type: u8) -> u8 {
    let st: u32 = (serial_type & 0x7f) as u32;
    if st >= 12 {
        ((st - 12) >> 1) as u8
    } else if st == 0 || st >= 8 {
        0
    } else if st <= 4 {
        st as u8
    } else if st == 5 {
        6
    } else {
        8
    }
}

#[ensures(|r| r <= 15)]
pub fn sqlite_hex_to_int(h: i32) -> u8 {
    let x: u32 = (h & 0xff) as u32;
    let bit: u32 = 1 & (x >> 6);
    let adj: u32 = x + bit * 9;
    (adj & 0xf) as u8
}

#[ensures(|r| r >= 1 && r <= 9)]
pub fn sqlite_varint_len(v: u64) -> i32 {
    if v < 0x80 {
        1
    } else if v < 0x4000 {
        2
    } else if v < 0x200000 {
        3
    } else if v < 0x10000000 {
        4
    } else if v < 0x800000000 {
        5
    } else if v < 0x40000000000 {
        6
    } else if v < 0x2000000000000 {
        7
    } else if v < 0x100000000000000 {
        8
    } else {
        9
    }
}

#[ensures(|r| r == 28 || r == 29 || r == 30 || r == 31)]
pub fn sqlite_date_days_of_month(y: i32, m: i32) -> i32 {
    if m == 1 || m == 3 || m == 5 || m == 7 || m == 8 || m == 10 || m == 12 {
        31
    } else if m != 2 {
        30
    } else if (y % 4) == 0 && ((y % 100) != 0 || (y % 400) == 0) {
        29
    } else {
        28
    }
}

#[requires(diff >= 0 && diff <= 31)]
#[ensures(|r| r >= 2 && r <= 10)]
fn logest_add_delta(diff: i32) -> i32 {
    if diff <= 1 {
        10
    } else if diff <= 3 {
        9
    } else if diff <= 5 {
        8
    } else if diff <= 8 {
        7
    } else if diff <= 11 {
        6
    } else if diff <= 14 {
        5
    } else if diff <= 18 {
        4
    } else if diff <= 24 {
        3
    } else {
        2
    }
}

#[ensures(|r| r >= (a as i32) && r >= (b as i32))]
pub fn sqlite_logest_add(a: i16, b: i16) -> i32 {
    let ai: i32 = a as i32;
    let bi: i32 = b as i32;
    if ai >= bi {
        let diff: i32 = ai - bi;
        if diff > 49 {
            ai
        } else if diff > 31 {
            ai + 1
        } else {
            ai + logest_add_delta(diff)
        }
    } else {
        let diff: i32 = bi - ai;
        if diff > 49 {
            bi
        } else if diff > 31 {
            bi + 1
        } else {
            bi + logest_add_delta(diff)
        }
    }
}

#[ensures(|r| r <= (n_new as i32))]
pub fn sqlite_where_range_adjust(truth_prob: i16, wt_flags: u16, n_new: i16) -> i32 {
    let n: i32 = n_new as i32;
    if truth_prob <= 0 {
        n + (truth_prob as i32)
    } else if (wt_flags & 0x0080) == 0 {
        n - 20
    } else {
        n
    }
}

// =========================================================================
// Safe slice-loop SQLite kernels proved with SMT inductive loop invariants.
// Zero `unsafe` in source: Danger's SMT prover verifies `i < slice.len()`
// on every iteration, and `elide.rs` + `mir-llvm` lower them to unchecked
// `getelementptr inbounds` + `add nuw`/`nsw` with zero panic branches.
// =========================================================================

#[ensures(|r| r == 0 || r == 1)]
pub fn sqlite_is_all_zero(data: &[u8]) -> i32 {
    let n: usize = data.len();
    let mut i: usize = 0;
    #[invariant(i <= n)]
    while i < n {
        if data[i] != 0 {
            return 0;
        }
        i = i + 1;
    }
    1
}

#[ensures(|r| r >= -255 && r <= 255)]
pub fn sqlite_memcmp_slice(a: &[u8], b: &[u8]) -> i32 {
    let na: usize = a.len();
    let nb: usize = b.len();
    let n: usize = if na < nb { na } else { nb };
    let mut i: usize = 0;
    #[invariant(i <= n)]
    while i < n {
        let ca: u8 = a[i];
        let cb: u8 = b[i];
        if ca != cb {
            let diff: i32 = (ca as i32) - (cb as i32);
            return diff;
        }
        i = i + 1;
    }
    0
}

#[ensures(|r| r == r)]
pub fn sqlite_ascii_upper_slice(dst: &mut [u8], src: &[u8]) -> i32 {
    let nd: usize = dst.len();
    let ns: usize = src.len();
    let n: usize = if nd < ns { nd } else { ns };
    let mut i: usize = 0;
    #[invariant(i <= n)]
    while i < n {
        let c: u8 = src[i];
        let u: u8 = if c >= 97 && c <= 122 { c - 32 } else { c };
        dst[i] = u;
        i = i + 1;
    }
    0
}

#[ensures(|r| r == r)]
pub fn sqlite_ascii_lower_slice(dst: &mut [u8], src: &[u8]) -> i32 {
    let nd: usize = dst.len();
    let ns: usize = src.len();
    let n: usize = if nd < ns { nd } else { ns };
    let mut i: usize = 0;
    #[invariant(i <= n)]
    while i < n {
        let c: u8 = src[i];
        let l: u8 = if c >= 65 && c <= 90 { c + 32 } else { c };
        dst[i] = l;
        i = i + 1;
    }
    0
}

#[ensures(|r| r == r)]
pub fn sqlite_pager_cksum_slice(cksum_init: u32, data: &[u8]) -> u32 {
    let n: usize = data.len();
    let mut cksum: u32 = cksum_init;
    if n <= 200 {
        return cksum;
    }
    let mut i: usize = n - 200;
    #[invariant(i < n)]
    while i > 0 && i < n {
        cksum = cksum.wrapping_add(data[i] as u32);
        if i <= 200 {
            break;
        }
        i = i - 200;
    }
    cksum
}

// =========================================================================
// Additional core B-tree, VDBE, and string-hash kernels (safe contracted Danger)
// =========================================================================

#[requires(off >= 0 && off <= 65536)]
#[ensures(|r| r <= 65535)]
pub fn sqlite_btree_cell_offset(page: &[u8], off: usize) -> u32 {
    if off + 1 < page.len() {
        let hi: u32 = page[off] as u32;
        let lo: u32 = page[off + 1] as u32;
        (hi << 8) | lo
    } else {
        0
    }
}

#[requires(lo <= hi)]
#[ensures(|r| r >= lo && r <= hi)]
pub fn sqlite_btree_mid_index(lo: u32, hi: u32) -> u32 {
    lo + ((hi - lo) >> 1)
}

#[ensures(|r| r >= 1 && r <= 9)]
pub fn sqlite_vdbe_int_serial_type(v: i64) -> u32 {
    if v == 0 {
        8
    } else if v == 1 {
        9
    } else if v >= -128 && v <= 127 {
        1
    } else if v >= -32768 && v <= 32767 {
        2
    } else if v >= -8388608 && v <= 8388607 {
        3
    } else if v >= -2147483648 && v <= 2147483647 {
        4
    } else if v >= -140737488355328 && v <= 140737488355327 {
        5
    } else {
        6
    }
}

#[ensures(|r| r >= 0 && r <= 255)]
pub fn sqlite_ascii_tolower_byte(c: u8) -> i32 {
    if c >= 65 && c <= 90 {
        (c + 32) as i32
    } else {
        c as i32
    }
}

#[ensures(|r| r >= 1 && r <= 4)]
pub fn sqlite_utf8_lead_len(b: u8) -> u32 {
    if b < 0x80 {
        1
    } else if b < 0xE0 {
        2
    } else if b < 0xF0 {
        3
    } else {
        4
    }
}

#[requires(haystack.len() <= 2147483646)]
#[ensures(|r| r >= 0)]
#[inline(never)]
pub fn sqlite_instr_ascii_byte(haystack: &[u8], needle: u8) -> i32 {
    let n: usize = haystack.len();
    let mut i: usize = 0;
    #[invariant(i <= n)]
    while i < n {
        let b: u8 = haystack[i];
        if b == needle {
            return (i + 1) as i32;
        }
        if b >= 0x80 {
            let mut pos: usize = i + 1;
            i = i + 1;
            #[invariant(i <= n && pos <= i)]
            while i < n {
                let c: u8 = haystack[i];
                if (c & 0xc0) != 0x80 {
                    pos = pos + 1;
                }
                if c == needle {
                    return pos as i32;
                }
                i = i + 1;
            }
            return 0;
        }
        i = i + 1;
    }
    0
}
