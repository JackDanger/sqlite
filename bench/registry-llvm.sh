#!/bin/bash
# Release MIR path for arm64 macOS until danger build --lib emits staticlibs.
set -euo pipefail
out=$1
[[ $(uname -sm) == "Darwin arm64" ]]
t=${DANGER_TOOLCHAIN:-$HOME/.danger/toolchain/aarch64-apple-darwin}
if [ -n "${MIR_LLVM:-}" ]; then
  emit=$MIR_LLVM
elif [ -x /tmp/danger-elide/rattle/rattle/tools/mir-llvm/target/release/mir-llvm ]; then
  emit=/tmp/danger-elide/rattle/rattle/tools/mir-llvm/target/release/mir-llvm
else
  emit=../danger/rattle/rattle/tools/mir-llvm/target/release/mir-llvm
fi
if [ -n "${DANGER:-}" ]; then
  danger_bin=$DANGER
elif [ -x /tmp/danger-elide/target/release/danger ]; then
  danger_bin=/tmp/danger-elide/target/release/danger
elif [ -x ../danger/target/release/danger ]; then
  danger_bin=../danger/target/release/danger
else
  danger_bin=danger
fi
"$t/mir-llvm/library.sh" --rattle "$t/bin/rattle" --sources "$t/rattle" --mode release --output "$out/std-release"
args=()
mir=()
for c in core os access heap global alloc std; do
 f=$out/std-release/$c/$c
 args+=(--interface "$f.rti" --codegen-interface "$f.rtc")
 mir+=("$f.rtm")
done
# Prove SMT function contracts and emit AnTT-sound elided Rust source + proof facts before MIR lowering.
rm -f "$out/contracts_elided.rs" "$out/contracts_elided.rs.pfacts" "$out/all.pfacts"
DANGER_HOME=${DANGER_HOME:-$(dirname "$(dirname "$(dirname "$danger_bin")")")} \
  "$danger_bin" check danger/native/contracts.rs --prove --output "$out/contracts_elided.rs"
# --lib roots zero-argument functions. Reference each export for reachability.
cat danger/native/lib.dg "$out/contracts_elided.rs" > "$out/registry.rs"
echo 'pub fn exports() -> usize { danger_mutex_enter as usize ^ danger_mutex_try as usize ^ danger_mutex_leave as usize ^ danger_int64_to_text as usize ^ danger_printf_int as usize ^ danger_where_or_insert as usize ^ danger_where_get_mask as usize ^ danger_where_range_adjust as usize ^ danger_sql_incomplete as usize ^ danger_str_ihash as usize ^ danger_hex_to_int as usize ^ danger_dec_or_hex_to_i64 as usize ^ danger_get_int32 as usize ^ danger_logest_add as usize ^ danger_logest as usize ^ danger_logest_from_double as usize ^ danger_logest_to_int as usize ^ danger_btree_insert_cell as usize ^ danger_where_sorting_cost as usize ^ danger_rowset_merge as usize ^ danger_rowset_sort as usize ^ danger_rowset_tree_to_list as usize ^ danger_rowset_list_to_tree as usize ^ danger_rowset_forest_test as usize ^ danger_btree_cell_size_check as usize ^ danger_btree_allocate_space as usize ^ danger_pager_cksum as usize ^ danger_vdbe_filter_hash as usize ^ danger_real_same_as_int as usize ^ danger_real_to_i64 as usize ^ danger_mem_compare as usize ^ danger_instr_search as usize ^ danger_ascii_upper as usize ^ danger_ascii_lower as usize ^ danger_hex_encode as usize ^ danger_trim_space as usize ^ danger_trim_charset as usize ^ danger_jsonb_payload_size as usize ^ danger_json_convert_integer as usize ^ danger_date_days_of_month as usize ^ danger_date_compute_jd as usize ^ danger_date_compute_ymd as usize ^ danger_date_compute_hms as usize ^ danger_pcache1_fetch_lookup as usize ^ danger_wal_hash as usize ^ danger_wal_frame_page as usize ^ danger_wal_frame_pgno as usize ^ danger_wal_find_frame as usize ^ danger_sorter_merge as usize ^ danger_sorter_sort as usize ^ danger_btree_index_search as usize ^ danger_int_float_compare as usize ^ danger_record_compare_with_skip as usize ^ danger_vdbe_serial_type_len as usize ^ danger_vdbe_one_byte_serial_type_len as usize ^ danger_vdbe_serial_get as usize ^ danger_utf8_read_limited as usize ^ danger_utf8_char_len as usize ^ danger_stricmp as usize ^ danger_strnicmp as usize ^ danger_atoi64 as usize ^ danger_get_token as usize ^ danger_utf8_read as usize ^ danger_pattern_compare as usize ^ danger_btree_parse_cell_ptr as usize ^ danger_btree_parse_cell_ptr_index as usize ^ danger_defragment_page as usize ^ danger_drop_cell as usize ^ danger_page_find_slot as usize ^ danger_page_free_space as usize ^ danger_sorter_cmp_text as usize ^ danger_sorter_cmp_int as usize ^ danger_sorter_cmp_real as usize ^ danger_substr_text_range as usize ^ danger_record_cmp_int as usize ^ danger_record_cmp_str as usize ^ danger_btree_table_search as usize ^ danger_add_i64 as usize ^ danger_sub_i64 as usize ^ danger_mul_i64 as usize ^ danger_binary_cmp as usize ^ danger_posix_lock as usize ^ danger_posix_unlock as usize ^ danger_posix_close as usize ^ danger_wal_select_read_mark as usize ^ danger_wal_ckpt_bound as usize ^ danger_wal_ckpt_restart as usize ^ danger_wal_snapshot_check as usize ^ danger_interrupt_set as usize ^ danger_interrupt_get as usize ^ danger_interrupt_reset_if_idle as usize ^ danger_vdbe_begin as usize ^ danger_vdbe_end as usize ^ danger_hash_init as usize ^ danger_hash_clear as usize ^ danger_hash_find as usize ^ danger_hash_insert as usize ^ danger_put_varint as usize ^ danger_get_varint as usize ^ danger_varint_value as usize ^ danger_get_varint32 as usize ^ danger_varint_len as usize ^ danger_bitvec_test as usize ^ danger_bitvec_set as usize ^ danger_bitvec_clear as usize ^ danger_bitvec_destroy as usize ^ danger_randomness as usize ^ danger_heap_alarm as usize ^ danger_mem_lock as usize ^ danger_mem_unlock as usize ^ danger_mem_unlink as usize ^ danger_merge_swap as usize ^ danger_start_worker as usize ^ danger_join_worker as usize ^ danger_join_all as usize ^ danger_wait_list as usize ^ danger_wait_cycle as usize ^ danger_wait_finish as usize ^ danger_pin as usize ^ danger_unpin as usize ^ danger_unhash as usize ^ danger_backup_link as usize ^ danger_backup_refresh as usize ^ danger_bt_all as usize ^ danger_bt_enter as usize ^ danger_bt_leave as usize ^ danger_shm as usize ^ danger_conflict as usize ^ danger_acquire as usize ^ danger_release as usize ^ danger_downgrade as usize ^ danger_register as usize ^ danger_cancel as usize ^ danger_extension_at as usize ^ danger_reset as usize ^ danger_status_up as usize ^ danger_status_down as usize ^ danger_status_peak as usize ^ danger_status_snapshot as usize }' >> "$out/registry.rs"
"$t/bin/rattle" mir --crate-name registry --no-debug-assertions registry --library-crates core,os,access,heap,global,alloc,std "${args[@]}" --output "$out/registry.rtm" "$out/registry.rs"
# Bind proof facts to format 2 using exact per-function MIR SHA-256 digests from mir-llvm
# (scanning both registry.rtm and std-release/core/core.rtm so atomic_order facts bind).
python3 - "$emit" "$out/contracts_elided.rs.pfacts" danger/native/sqlite.pfacts "$out/all.pfacts" "$out/registry.rtm" "$out/std-release/core/core.rtm" <<'PY'
import pathlib, subprocess, sys
emit, c_pfacts, s_pfacts, out_p = sys.argv[1:5]
rtms = sys.argv[5:]
by_full = {}
by_short = {}
for rtm in rtms:
    for line in subprocess.check_output([emit, "digests", rtm], text=True).splitlines():
        parts = line.split("\t")
        if len(parts) == 2:
            sha, full = parts
            by_full[full] = sha
            by_short.setdefault(full.rsplit("::", 1)[-1], []).append((full, sha))
facts_lines = []
bound = {}
for src in (c_pfacts, s_pfacts):
    p = pathlib.Path(src)
    if not p.is_file():
        continue
    for raw in p.read_text().splitlines():
        s = raw.strip()
        if not s or s.startswith("#") or s.startswith("format ") or s.startswith("bind "):
            continue
        toks = s.split()
        if len(toks) < 2:
            continue
        t = toks[1]
        if t in by_full:
            bound[t] = by_full[t]
            facts_lines.append(s)
        elif t in by_short:
            matches = by_short[t]
            if len(matches) == 1:
                bound[t] = matches[0][1]
                facts_lines.append(s)
            else:
                for full, sha in matches:
                    bound[full] = sha
                    facts_lines.append(" ".join([toks[0], full] + toks[2:]))
out = ["format 2"] + [f"bind {t} mir_sha256 {sha}" for t, sha in bound.items()] + facts_lines
pathlib.Path(out_p).write_text("\n".join(out) + "\n")
PY
# Probe host clang for native target triple, datalayout, CPU, and features so
# mir-llvm emits native Mach-O IR directly for two-way LTO inlining.
cc_bin=${CC:-clang}
read -r host_dl host_tr host_cpu host_feat < <(python3 - "$cc_bin" <<'PY'
import re, subprocess, sys
probe = subprocess.check_output(
    [sys.argv[1], '-x', 'c', '-O2', '-S', '-emit-llvm', '-', '-o', '-'],
    input='void f(void){}\n', text=True
)
dl = re.search(r'^target datalayout = "([^"]*)"$', probe, re.M).group(1)
tr = re.search(r'^target triple = "([^"]*)"$', probe, re.M).group(1)
cpu = re.search(r'"target-cpu"="([^"]*)"', probe).group(1)
feat = re.search(r'"target-features"="([^"]*)"', probe).group(1)
print(dl, tr, cpu, feat)
PY
)
"$emit" emit --hosted --lib --crate registry --target aarch64 --machine weak \
  --target-datalayout "$host_dl" --target-triple "$host_tr" \
  --target-cpu "$host_cpu" --target-feature "$host_feat" \
  --proof-facts "$out/all.pfacts" \
  --output "$out/registry.ll" "${mir[@]}" "$out/registry.rtm"
# Publish only scalar/pointer C signatures. Keep all implementation helpers internal.
python3 - "$out/registry.ll" <<'PY'
import os, pathlib, re, sys
p = pathlib.Path(sys.argv[1])
s = p.read_text()
for name, result, params in [
    ('mutex_enter','void',['ptr']),
    ('mutex_try','i32',['ptr']),
    ('mutex_leave','void',['ptr']),
    ('int64_to_text','i32',['i64','ptr']),
    ('printf_int','i64',['i64','i8','ptr','i32','i64','i8','i8','ptr','ptr']),
    ('where_or_insert','i32',['ptr','ptr','i16','i64','i16','i16']),
    ('where_get_mask','i64',['i32','ptr','i32']),
    ('where_range_adjust','i16',['i16','i16','i16']),
    ('sql_incomplete','i64',['ptr']),
    ('str_ihash','i8',['ptr']),
    ('hex_to_int','i8',['i32']),
    ('dec_or_hex_to_i64','i32',['ptr','ptr']),
    ('get_int32','i32',['ptr','ptr']),
    ('logest_add','i16',['i16','i16']),
    ('logest','i16',['i64']),
    ('logest_from_double','i16',['double']),
    ('logest_to_int','i64',['i16']),
    ('btree_insert_cell','i32',['ptr']*4+['i32']*3+['ptr']*5+['i32','ptr','i32','ptr','i32','ptr']),
    ('where_sorting_cost','i16',['i32','i32','i16','i16','i32','i32']),
    ('rowset_merge','ptr',['ptr','ptr']),
    ('rowset_sort','ptr',['ptr']),
    ('rowset_tree_to_list','void',['ptr','ptr','ptr']),
    ('rowset_list_to_tree','ptr',['ptr']),
    ('rowset_forest_test','i32',['ptr','i64']),
    ('btree_cell_size_check','i32',['ptr','ptr','i32','i32','i32','i32']),
    ('btree_allocate_space','i32',['ptr','ptr','i32','i32','i32','i32','i32','i32','ptr']),
    ('pager_cksum','i32',['i32','i32','ptr']),
    ('vdbe_filter_hash','i64',['ptr','i64','i32','i32']),
    ('real_same_as_int','i32',['double','i64']),
    ('real_to_i64','i64',['double']),
    ('mem_compare','i32',['ptr','ptr','ptr']),
    ('instr_search','i32',['ptr','i32','ptr','i32','i32']),
    ('ascii_upper','void',['ptr','ptr','i32']),
    ('ascii_lower','void',['ptr','ptr','i32']),
    ('hex_encode','void',['ptr','ptr','i32']),
    ('trim_space','void',['ptr','i32','i32','ptr','ptr']),
    ('trim_charset','void',['ptr','i32','ptr','i32','ptr','ptr']),
    ('jsonb_payload_size','i32',['ptr','i32','i64','i32','ptr']),
    ('json_convert_integer','i32',['ptr','i32','ptr','ptr']),
    ('date_days_of_month','i32',['i32','i32']),
    ('date_compute_jd','i32',['i32','i32','i32','i32','i32','i32','ptr','i32','double','i32','ptr']),
    ('date_compute_ymd','i32',['i64','ptr','ptr','ptr']),
    ('date_compute_hms','void',['i64','ptr','ptr','ptr']),
    ('pcache1_fetch_lookup','ptr',['ptr','i32','i32','ptr']),
    ('wal_hash','i32',['i32']),
    ('wal_frame_page','i32',['i32']),
    ('wal_frame_pgno','i32',['ptr','i32']),
    ('wal_find_frame','i32',['ptr','i32','i32','i32','i16','i8','ptr']),
    ('sorter_merge','ptr',['ptr','ptr','ptr']),
    ('sorter_sort','ptr',['ptr','ptr','ptr']),
    ('btree_index_search','i32',['ptr','ptr','ptr','i16','i8','i16','i16','ptr','ptr','ptr','ptr','ptr']),
    ('int_float_compare','i32',['i64','double']),
    ('record_compare_with_skip','i32',['i32','ptr','ptr','i64','i16','i8','ptr','ptr','i16','i8','ptr','ptr','ptr','i32']),
    ('vdbe_serial_type_len','i32',['i32']),
    ('vdbe_one_byte_serial_type_len','i8',['i8']),
    ('vdbe_serial_get','void',['ptr','i32','ptr']),
    ('utf8_read_limited','i32',['ptr','i32','ptr']),
    ('utf8_char_len','i32',['ptr']),
    ('stricmp','i32',['ptr','ptr']),
    ('strnicmp','i32',['ptr','ptr','i32']),
    ('atoi64','i32',['ptr','ptr','i32','i8']),
    ('get_token','i64',['ptr','ptr']),
    ('utf8_read','i32',['ptr']),
    ('pattern_compare','i32',['ptr','ptr','ptr','i32']),
    ('btree_parse_cell_ptr','void',['ptr','i16','i16','i32','ptr']),
    ('btree_parse_cell_ptr_index','void',['ptr','i8','i16','i16','i32','ptr']),
    ('defragment_page','i32',['ptr','ptr','i32','i32','i32','i32','i32','i32','ptr']),
    ('drop_cell','i32',['ptr','ptr','i32','i32','i32','i32','i32','i32','ptr','ptr']),
    ('page_find_slot','ptr',['ptr','i32','i32','i32','ptr']),
    ('page_free_space','i32',['ptr','i32','i32','i32','i32','i32','ptr']),
    ('sorter_cmp_text','i32',['ptr','ptr','i32']),
    ('sorter_cmp_int','i32',['ptr','ptr','i32']),
    ('sorter_cmp_real','i32',['ptr','ptr','i32']),
    ('substr_text_range','void',['ptr','i32','i64','i64','i32','ptr','ptr']),
    ('record_cmp_int','i32',['i32','ptr','ptr','i64','i32','i32','i32','i32','ptr']),
    ('record_cmp_str','i32',['i32','ptr','ptr','ptr','i32','i32','i32','i32','i32','ptr','ptr']),
    ('btree_table_search','i32',['ptr','ptr','ptr','i32','i32','i32','i64','i32','ptr','ptr']),
    ('add_i64','i32',['ptr','i64']), ('sub_i64','i32',['ptr','i64']),
    ('mul_i64','i32',['ptr','i64']), ('binary_cmp','i32',['i32','ptr','i32','ptr']),
    ('posix_lock','i32',['ptr']*3+['i32']),
    ('posix_unlock','i32',['ptr']*3+['i32']*2),
    ('posix_close','void',['ptr']*4),
    ('wal_select_read_mark','i32',['ptr']*4+['i32']*4+['ptr']*3),
    ('wal_ckpt_bound','i32',['ptr']*2+['i32']+['ptr']*4),
    ('wal_ckpt_restart','i32',['ptr']*2+['i32']*2+['ptr']*2),
    ('wal_snapshot_check','i32',['ptr']*4),
    ('interrupt_set','void',['ptr']), ('interrupt_get','i32',['ptr']),
    ('interrupt_reset_if_idle','void',['ptr','ptr']),
    ('vdbe_begin','void',['ptr','ptr']), ('vdbe_end','void',['ptr']),
    ('hash_init','void',['ptr']), ('hash_clear','void',['ptr']),
    ('hash_find','ptr',['ptr','ptr']), ('hash_insert','ptr',['ptr','ptr','ptr','i32']),
    ('put_varint','i32',['ptr','i64']), ('get_varint','i8',['ptr','ptr']),
    ('varint_value','i64',['ptr']), ('get_varint32','i8',['ptr','ptr']),
    ('varint_len','i32',['i64']),
    ('bitvec_test','i32',['ptr','i32']), ('bitvec_set','i32',['ptr','i32']),
    ('bitvec_clear','void',['ptr','i32']), ('bitvec_destroy','void',['ptr']),
    ('randomness','void',['ptr','ptr','i32','ptr']),
    ('heap_alarm','i32',['ptr','ptr','i32','i32']),
    ('mem_lock','i32',['ptr']*3+['i32','i32']), ('mem_unlock','void',['ptr']*3+['i32']),
    ('mem_unlink','i32',['ptr','ptr','i32','i32']),
    ('merge_swap','i32',['ptr','ptr','i64','ptr']),
    ('start_worker','void',['ptr']*4+['i32']), ('join_worker','i32',['ptr','i32','ptr','ptr']),
    ('join_all','i32',['ptr','i32','i32']),
    ('wait_list','void',['ptr','ptr','i32','i32']), ('wait_cycle','i32',['ptr','i32']),
    ('wait_finish','ptr',['ptr','i32']),
    ('pin','void',['ptr']*2), ('unpin','void',['ptr']*3), ('unhash','void',['ptr']*3),
    ('backup_link','void',['ptr','ptr','i32']), ('backup_refresh','void',['ptr','i32','ptr']),
    ('bt_all','i32',['ptr','i32','i32']), ('bt_enter','void',['ptr']), ('bt_leave','void',['ptr']),
    ('shm','i32',['ptr']*4+['i32']*4),
    ('conflict','ptr',['ptr','ptr','i32','i32']),
    ('acquire','i32',['ptr','ptr','i32','i32']),
    ('release','void',['ptr','ptr']), ('downgrade','void',['ptr']),
    ('status_up','void',['ptr','ptr','i32']),
    ('status_down','void',['ptr','i32']), ('status_peak','void',['ptr','i32']),
    ('status_snapshot','void',['ptr']*5+['i32']),
    ('register','i32',['ptr']*4), ('cancel','i32',['ptr']*4),
    ('reset','void',['ptr']*3), ('extension_at','i32',['ptr']*3+['i32','ptr'])]:
    sig = ', '.join(rf'{ty}((?: noalias)?) %arg{i}' for i,ty in enumerate(params))
    symbol = rf'@"registry::danger_{name}#[0-9a-f]+"'
    pattern = rf'define internal ((?:range\([^)]+\) )?){result} {symbol}\({sig}\)'
    m = re.search(pattern, s)
    if not m or len(re.findall(pattern,s)) != 1:
        sys.exit(f'Unexpected ABI for {name}')
    # Remove any mir-llvm auto-generated @"danger_<name>" alias before renaming
    # the internal definition to @danger_<name> so clang doesn't see a redefinition.
    s = re.sub(rf'^@"danger_{name}" = alias .*\n', '', s, flags=re.M)
    # On Darwin AAPCS64, C callers expect narrow return types to be zero/sign-extended.
    ext = 'zeroext ' if result == 'i8' else ('signext ' if result == 'i16' else '')
    ret_nd = '' if result == 'void' else 'noundef '
    nd_sig = ', '.join(f'{ty}{m.group(i+2)} noundef %arg{i}' for i,ty in enumerate(params))
    s = re.sub(pattern, rf'define {ret_nd}\1{ext}{result} @danger_{name}({nd_sig}) unnamed_addr',s)
    s = re.sub(symbol, '@danger_'+name,s)
if os.getenv('SQLITE_DANGER_LTO') == '1':
    # Only force-inline tiny leaf helpers so LTO does not bloat sqlite3VdbeExec;
    # give mutex_enter/mutex_leave `inlinehint` so LLVM inlines them into small hot
    # callers (pcache, malloc) without bloating 12k-insn sqlite3VdbeExec.
    s = re.sub(r'^(define .*@danger_(?:vdbe_serial_type_len|vdbe_one_byte_serial_type_len|get_varint32|put_varint|varint_len|add_i64|sub_i64|mul_i64|interrupt_get|interrupt_set|wal_hash|wal_frame_page|sorter_cmp_int|sorter_cmp_real)\(.*) #0 ', r'\1 alwaysinline #0 ', s, flags=re.M)
    s = re.sub(r'^(define .*@danger_(?:mutex_enter|mutex_leave)\(.*) #0 ', r'\1 inlinehint #0 ', s, flags=re.M)
    s = re.sub(r'(define internal void @"registry::danger_mutex_(?:enter|leave)_nonbiased#[0-9a-f]+"\([^)]*\)) noinline ', r'\1 cold noinline ', s)
p.write_text(s)
PY
flags=()
if [[ ${SQLITE_DANGER_LTO:-0} == 1 ]]; then flags=(-flto); fi
"$cc_bin" -O3 ${flags[@]+"${flags[@]}"} -c "$out/registry.ll" -o "$out/registry.o"
nm_bin=${NM:-nm}
if [ -z "${NM:-}" ] && [ "$(uname -s)" = Darwin ] && [ -x /usr/bin/nm ]; then nm_bin=/usr/bin/nm; fi
"$nm_bin" -u "$out/registry.o" > "$out/registry.imports"
if grep -E 'rattle|unsupported' "$out/registry.imports"; then exit 1; fi
