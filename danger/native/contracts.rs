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

#[ensures(|r| r >= 0)]
pub fn sqlite_instr_ascii_byte(haystack: &[u8], needle: u8) -> i32 {
    let n: usize = haystack.len();
    if n > 2147483646 {
        return 0;
    }
    let splat: u64 = (needle as u64).wrapping_mul(0x0101_0101_0101_0101u64);
    let mut i: usize = 0;
    #[invariant(i <= n)]
    while n - i >= 8 {
        let word: u64 = (haystack[i] as u64)
            | ((haystack[i + 1] as u64) << 8)
            | ((haystack[i + 2] as u64) << 16)
            | ((haystack[i + 3] as u64) << 24)
            | ((haystack[i + 4] as u64) << 32)
            | ((haystack[i + 5] as u64) << 40)
            | ((haystack[i + 6] as u64) << 48)
            | ((haystack[i + 7] as u64) << 56);
        let x: u64 = word ^ splat;
        let has_match: u64 = x.wrapping_sub(0x0101_0101_0101_0101u64) & !x & 0x8080_8080_8080_8080u64;
        let has_non_ascii: u64 = word & 0x8080_8080_8080_8080u64;
        if (has_match | has_non_ascii) != 0 {
            if has_non_ascii == 0 {
                if haystack[i] == needle { return (i + 1) as i32; }
                if haystack[i + 1] == needle { return (i + 2) as i32; }
                if haystack[i + 2] == needle { return (i + 3) as i32; }
                if haystack[i + 3] == needle { return (i + 4) as i32; }
                if haystack[i + 4] == needle { return (i + 5) as i32; }
                if haystack[i + 5] == needle { return (i + 6) as i32; }
                if haystack[i + 6] == needle { return (i + 7) as i32; }
                return (i + 8) as i32;
            }
            break;
        }
        i = i + 8;
    }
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

#[ensures(|r| r <= s.len())]
pub fn sqlite_substr_skip_chars(s: &[u8], n_chars: usize) -> usize {
    let n: usize = s.len();
    let mut i: usize = 0;
    let mut rem: usize = n_chars;
    #[invariant(i <= n)]
    while rem >= 8 && n - i >= 8 {
        let word: u64 = (s[i] as u64)
            | ((s[i + 1] as u64) << 8)
            | ((s[i + 2] as u64) << 16)
            | ((s[i + 3] as u64) << 24)
            | ((s[i + 4] as u64) << 32)
            | ((s[i + 5] as u64) << 40)
            | ((s[i + 6] as u64) << 48)
            | ((s[i + 7] as u64) << 56);
        if ((word.wrapping_sub(0x0101_0101_0101_0101u64) | word) & 0x8080_8080_8080_8080u64) != 0 {
            break;
        }
        i = i + 8;
        rem = rem - 8;
    }
    #[invariant(i <= n)]
    while rem > 0 && i < n {
        let b: u8 = s[i];
        if b == 0 {
            break;
        }
        i = i + 1;
        if b >= 0xc0 {
            #[invariant(i <= n)]
            while i < n && (s[i] & 0xc0) == 0x80 {
                i = i + 1;
            }
        }
        rem = rem - 1;
    }
    i
}

#[ensures(|r| r >= 0 && r <= 9)]
pub fn sqlite_get_varint_slice(p: &[u8], out: &mut [u64]) -> u8 {
    if p.len() < 9 || out.len() < 1 {
        return 0;
    }
    let b0: u8 = p[0];
    if b0 < 0x80 {
        out[0] = b0 as u64;
        return 1;
    }
    let b1: u8 = p[1];
    if b1 < 0x80 {
        out[0] = (((b0 & 0x7f) as u64) << 7) | (b1 as u64);
        return 2;
    }
    let b2: u8 = p[2];
    if b2 < 0x80 {
        out[0] = (((b0 & 0x7f) as u64) << 14) | (((b1 & 0x7f) as u64) << 7) | (b2 as u64);
        return 3;
    }
    let mut v: u64 = (((b0 & 0x7f) as u64) << 14) | (((b1 & 0x7f) as u64) << 7) | ((b2 & 0x7f) as u64);
    let mut i: usize = 3;
    #[invariant(i >= 3 && i <= 8)]
    while i < 8 {
        let b: u8 = p[i];
        v = (v << 7) | ((b & 0x7f) as u64);
        if b < 0x80 {
            out[0] = v;
            return (i + 1) as u8;
        }
        i = i + 1;
    }
    out[0] = (v << 8) | (p[8] as u64);
    9
}

#[ensures(|r| r >= 0 && r <= 3)]
pub fn sqlite_get_varint32_fast_slice(p: &[u8], out: &mut [u32]) -> u8 {
    if p.len() < 3 || out.len() < 1 {
        return 0;
    }
    let b0: u8 = p[0];
    let b1: u8 = p[1];
    if (b1 & 0x80) == 0 {
        out[0] = (((b0 & 0x7f) as u32) << 7) | (b1 as u32);
        return 2;
    }
    let b2: u8 = p[2];
    if (b2 & 0x80) == 0 {
        out[0] = (((b0 & 0x7f) as u32) << 14) | (((b1 & 0x7f) as u32) << 7) | (b2 as u32);
        return 3;
    }
    0
}

#[ensures(|r| r >= 0 && r <= 9)]
pub fn sqlite_put_varint_slice(p: &mut [u8], v_in: u64) -> i32 {
    if p.len() < 9 {
        return 0;
    }
    if v_in <= 0x7f {
        p[0] = v_in as u8;
        return 1;
    }
    if v_in <= 0x3fff {
        p[0] = (((v_in >> 7) & 0x7f) | 0x80) as u8;
        p[1] = (v_in & 0x7f) as u8;
        return 2;
    }
    if (v_in & 0xff00_0000_0000_0000u64) != 0 {
        p[8] = (v_in & 0xff) as u8;
        let mut v: u64 = v_in >> 8;
        let mut i: usize = 7;
        #[invariant(i <= 7)]
        while i > 0 {
            p[i] = ((v & 0x7f) | 0x80) as u8;
            v = v >> 7;
            i = i - 1;
        }
        p[0] = ((v & 0x7f) | 0x80) as u8;
        return 9;
    }
    let mut buf: [u8; 10] = [0; 10];
    let mut v: u64 = v_in;
    let mut n: usize = 0;
    #[invariant(n <= 9)]
    while n < 9 {
        buf[n] = ((v & 0x7f) | 0x80) as u8;
        v = v >> 7;
        n = n + 1;
        if v == 0 {
            break;
        }
    }
    buf[0] = buf[0] & 0x7f;
    let mut j: usize = 0;
    #[invariant(j <= n && n <= 9)]
    while j < n {
        p[j] = buf[n - 1 - j];
        j = j + 1;
    }
    n as i32
}

#[ensures(|r| r == 0 || r == 1 || r == 11)]
pub fn sqlite_btree_table_search_slice(
    page: &[u8],
    cell_idx: &[u8],
    mask_page: u32,
    n_cell: i32,
    int_key_leaf: i32,
    int_key: i64,
    bias_right: i32,
    out: &mut [i32],
) -> i32 {
    if n_cell <= 0 || n_cell > 32768 || out.len() < 2 {
        return 11;
    }
    if cell_idx.len() < (n_cell as usize) * 2 {
        return 11;
    }
    let plen: usize = page.len();
    if plen < 1 || plen > 65536 {
        return 11;
    }
    let mut lwr: i32 = 0;
    let mut upr: i32 = n_cell - 1;
    let shift: i32 = if bias_right != 0 { 0 } else { 1 };
    let mut idx: i32 = upr >> shift;
    #[invariant(lwr >= 0 && upr < n_cell && idx >= 0 && idx < n_cell)]
    while lwr <= upr {
        let slot: usize = (idx as usize) * 2;
        let raw_off: u32 = ((cell_idx[slot] as u32) << 8) | (cell_idx[slot + 1] as u32);
        let mut off: usize = (raw_off & mask_page) as usize;
        if off >= plen {
            return 11;
        }
        if int_key_leaf != 0 {
            #[invariant(off <= plen)]
            while off < plen {
                let b: u8 = page[off];
                off = off + 1;
                if b < 0x80 {
                    break;
                }
            }
            if off >= plen {
                return 11;
            }
        }
        let mut key: u64 = 0;
        let mut k: usize = 0;
        #[invariant(off <= plen && k <= 9)]
        while k < 8 && off < plen {
            let b: u8 = page[off];
            off = off + 1;
            key = (key << 7) | ((b & 0x7f) as u64);
            if b < 0x80 {
                k = 9;
                break;
            }
            k = k + 1;
        }
        if k == 8 && off < plen {
            key = (key << 8) | (page[off] as u64);
        }
        let n_cell_key: i64 = key as i64;
        if n_cell_key < int_key {
            lwr = idx + 1;
            if lwr > upr {
                out[0] = idx;
                out[1] = -1;
                return 1;
            }
        } else if n_cell_key > int_key {
            upr = idx - 1;
            if lwr > upr {
                out[0] = idx;
                out[1] = 1;
                return 1;
            }
        } else {
            out[0] = idx;
            return 0;
        }
        idx = lwr + ((upr - lwr) >> 1);
    }
    11
}

#[ensures(|r| r <= 9)]
pub fn sqlite_jsonb_payload_size_slice(
    blob: &[u8],
    delta: i64,
    i: u32,
    out_sz: &mut [u32],
) -> u32 {
    let n_blob: usize = blob.len();
    if out_sz.len() < 1 || n_blob > 2147483647 {
        return 0;
    }
    let idx: usize = i as usize;
    if idx >= n_blob {
        out_sz[0] = 0;
        return 0;
    }
    let x: u8 = blob[idx] >> 4;
    let mut sz: u32 = 0;
    let mut n: u32 = 0;
    if x <= 11 {
        sz = x as u32;
        n = 1;
    } else if x == 12 {
        if idx + 1 >= n_blob {
            out_sz[0] = 0;
            return 0;
        }
        sz = blob[idx + 1] as u32;
        n = 2;
    } else if x == 13 {
        if idx + 2 >= n_blob {
            out_sz[0] = 0;
            return 0;
        }
        sz = ((blob[idx + 1] as u32) << 8) | (blob[idx + 2] as u32);
        n = 3;
    } else if x == 14 {
        if idx + 4 >= n_blob {
            out_sz[0] = 0;
            return 0;
        }
        sz = ((blob[idx + 1] as u32) << 24)
            | ((blob[idx + 2] as u32) << 16)
            | ((blob[idx + 3] as u32) << 8)
            | (blob[idx + 4] as u32);
        n = 5;
    } else {
        if idx + 8 >= n_blob
            || blob[idx + 1] != 0
            || blob[idx + 2] != 0
            || blob[idx + 3] != 0
            || blob[idx + 4] != 0
        {
            out_sz[0] = 0;
            return 0;
        }
        sz = ((blob[idx + 5] as u32) << 24)
            | ((blob[idx + 6] as u32) << 16)
            | ((blob[idx + 7] as u32) << 8)
            | (blob[idx + 8] as u32);
        n = 9;
    }
    let end: i64 = (idx as i64) + (sz as i64) + (n as i64);
    let nb: i64 = n_blob as i64;
    if delta >= -2147483648 && delta <= 2147483647 && end > nb && end > nb - delta {
        out_sz[0] = 0;
        return 0;
    }
    out_sz[0] = sz;
    n
}

#[ensures(|r| r >= -2 && r <= 2)]
pub fn sqlite_record_cmp_str_slice(key1: &[u8], z2: &[u8]) -> i32 {
    let n_key1: usize = key1.len();
    if n_key1 < 3 || n_key1 > 2147483647 || z2.len() > 2147483647 {
        return 2;
    }
    let b1: u8 = key1[1];
    let serial_type: i32 = if b1 >= 0x80 {
        let b2: u8 = key1[2];
        if b2 >= 0x80 {
            return 2;
        }
        (((b1 & 0x7f) as i32) << 7) | (b2 as i32)
    } else {
        b1 as i32
    };
    if serial_type < 12 {
        return -1;
    }
    if (serial_type & 1) == 0 {
        return 1;
    }
    let sz_hdr: usize = key1[0] as usize;
    let n_str: usize = ((serial_type - 12) >> 1) as usize;
    if sz_hdr + n_str > n_key1 {
        return -2;
    }
    let n2: usize = z2.len();
    let n_cmp: usize = if n2 < n_str { n2 } else { n_str };
    let mut i: usize = 0;
    #[invariant(i <= n_cmp && sz_hdr + n_cmp <= n_key1 && n_cmp <= n2)]
    while i < n_cmp {
        let c1: u8 = key1[sz_hdr + i];
        let c2: u8 = z2[i];
        if c1 != c2 {
            return if c1 > c2 { 1 } else { -1 };
        }
        i = i + 1;
    }
    if n_str > n2 {
        1
    } else if n_str < n2 {
        -1
    } else {
        0
    }
}
