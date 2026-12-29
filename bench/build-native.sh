#!/bin/sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$root"
out=${1:?pass an absolute build directory}
case "$out" in /*) ;; *) exit 2;; esac
mkdir -p "$out"
rm -f "$out/llvm-release.ready"
archive="$root/danger/native/target/release/libsqlite_danger.a"
functional=no
lto=
if [ "${2-}" = --functional ]; then
  functional=yes
  "${DANGER:-danger}" build danger/native --release --backend rustc
else
  if [ "${SQLITE_DANGER_LTO:-0}" = 1 ]; then lto=-flto; fi
  archive="$out/registry.o"
  bash bench/registry-llvm.sh "$out"
fi
test -s "$archive"
cd "$out"
"$root/configure" --disable-shared >configure.log
make -j4 sqlite3.c >build.log
cache_flags=
if [ "${SQLITE_DANGER_UNIFIED_CACHE:-0}" = 1 ]; then
  cache_flags=-DSQLITE_ENABLE_MEMORY_MANAGEMENT
fi
for variant in upstream danger; do
  set --
  if [ "$variant" = danger ]; then
    set -- -DSQLITE_DANGER "$archive"
  fi
  cc -DSQLITE_MAX_WORKER_THREADS=4 -DSQLITE_ENABLE_UNLOCK_NOTIFY $lto $cache_flags -O2 -I. -c sqlite3.c ${1:-} -o "$variant.o"
  for src in "$root/bench/bitvec.c" "$root/bench/random.c" "$root/bench/heap.c" "$root/bench/memdb.c" "$root/bench/sort.c" "$root/bench/notify.c" "$root/bench/cache.c" "$root/bench/backup.c" "$root/bench/wal.c" "$root/test/speedtest1.c" "$root/bench/opens.c" "$root/bench/status.c" "$root/bench/shared.c"; do
    cc $lto -O2 -I. "$src" "$variant.o" "$@" -lm -lpthread -o "$variant-$(basename "$src" .c)"
  done
done
nm_bin=${NM:-nm}
if [ "$(uname -s)" = Darwin ] && [ -x /usr/bin/nm ]; then nm_bin=/usr/bin/nm; fi
for executable in danger-bitvec danger-random danger-heap danger-memdb danger-sort danger-notify danger-cache danger-backup danger-wal danger-shared danger-status danger-opens danger-speedtest1; do
  # LTO may eliminate every call by inlining. Check exports before linking.
  inspect=$executable
  if [ -n "$lto" ]; then inspect=$archive; fi
  "$nm_bin" "$inspect" > "$executable.symbols"
  for symbol in utf8_read pattern_compare btree_parse_cell_ptr btree_parse_cell_ptr_index defragment_page drop_cell page_find_slot page_free_space sorter_cmp_text sorter_cmp_int sorter_cmp_real substr_text_range record_cmp_int record_cmp_str btree_table_search add_i64 sub_i64 mul_i64 binary_cmp posix_lock posix_unlock posix_close wal_select_read_mark wal_ckpt_bound wal_ckpt_restart wal_snapshot_check interrupt_set interrupt_get interrupt_reset_if_idle vdbe_begin vdbe_end hash_init hash_clear hash_find hash_insert put_varint get_varint varint_value get_varint32 varint_len bitvec_test bitvec_set bitvec_clear bitvec_destroy randomness heap_alarm mem_lock mem_unlock mem_unlink merge_swap start_worker join_worker join_all wait_list wait_cycle wait_finish pin unpin unhash backup_link backup_refresh bt_all bt_enter bt_leave shm conflict acquire release downgrade extension_at register cancel reset status_up status_down status_peak status_snapshot; do
    grep -Eq " T _?danger_${symbol}$" "$executable.symbols" || exit 1
  done
done
./danger-opens
./danger-opens mixed
if [ "${functional}" = yes ]; then exit 0; fi
shasum -a 256 upstream-bitvec danger-bitvec upstream-random danger-random upstream-heap danger-heap upstream-memdb danger-memdb upstream-sort danger-sort upstream-notify danger-notify upstream-cache danger-cache upstream-backup danger-backup upstream-wal danger-wal upstream-shared danger-shared upstream-status danger-status upstream-opens danger-opens upstream-speedtest1 danger-speedtest1 > llvm-release.ready
