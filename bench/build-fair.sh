#!/bin/bash
# Build Stock C (-O3 -flto), Matched-LLVM Cross-LTO Rust, and Danger from ONE identical source tree.
# Supports both macOS arm64 and Linux x86_64.
set -euo pipefail

out=${1:?usage: bench/build-fair.sh <out_dir>}
repo=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$out"

host_os=$(uname -s)
host_arch=$(uname -m)
case "$host_os/$host_arch" in
  Darwin/arm64)
    CC=${CC:-/opt/homebrew/opt/llvm/bin/clang}
    NM=${NM:-/opt/homebrew/opt/llvm/bin/llvm-nm}
    RUSTC=${RUSTC:-"rustc +1.97.0"}
    ARCH_FLAG="-mcpu=native"
    LTO_LINK_FLAGS="-flto"
    ;;
  Linux/x86_64)
    CC=${CC:-clang-19}
    NM=${NM:-llvm-nm-19}
    RUSTC=${RUSTC:-"rustc +1.86.0"}
    ARCH_FLAG="-march=native"
    LTO_LINK_FLAGS="-flto -fuse-ld=lld-19"
    ;;
  *)
    echo "Unsupported host: $host_os/$host_arch" >&2
    exit 1
    ;;
esac

echo "=== Toolchain ==="
echo "Host:  $host_os $host_arch"
echo "CC:    $($CC --version | head -n1)"
echo "RUSTC: $($RUSTC -vV | tr '\n' ' ')"

# Ensure amalgamated sqlite3.c for current branch (port) and upstream master (Stock C).
if [ ! -f "$repo/sqlite3.c" ] || [ "$repo/src/mutex.c" -nt "$repo/sqlite3.c" ] || [ "$repo/src/mutex_unix.c" -nt "$repo/sqlite3.c" ] || [ "$repo/src/os_unix.c" -nt "$repo/sqlite3.c" ]; then
  (cd "$repo" && make -j4 sqlite3.c >/dev/null)
fi
cp "$repo/sqlite3.c" "$repo/sqlite3.h" "$repo/sqlite3ext.h" "$repo/test/speedtest1.c" "$out/"

if [ ! -f "$out/sqlite3_master.c" ]; then
  master_tmp="$out/master_src"
  rm -rf "$master_tmp"
  mkdir -p "$master_tmp"
  git -C "$repo" archive master | tar -x -C "$master_tmp"
  (cd "$master_tmp" && ./configure >/dev/null 2>&1 && make -j4 sqlite3.c >/dev/null 2>&1)
  cp "$master_tmp/sqlite3.c" "$out/sqlite3_master.c"
  rm -rf "$master_tmp"
fi

# 1. Build Danger registry (ONLY Z3-proved contracts_elided.rs.pfacts, zero hand-written pfacts, zero IR regex inline hacks)
(cd "$repo" && CC="$CC" NM="$NM" SQLITE_DANGER_LTO=1 bash bench/registry-llvm.sh "$out")

# 2. Build Rust registry from the EXACT SAME lib.dg + contracts.rs (contract attributes stripped)
python3 - "$repo/danger/native/lib.dg" "$repo/danger/native/contracts.rs" "$out/registry_rust.rs" <<'PY'
import pathlib, sys
src = pathlib.Path(sys.argv[1]).read_text() + "\n" + pathlib.Path(sys.argv[2]).read_text()
lines = [l for l in src.splitlines() if not l.strip().startswith(('#[requires(', '#[ensures(', '#[invariant('))]
pathlib.Path(sys.argv[3]).write_text("#![allow(warnings)]\n" + "\n".join(lines) + "\n")
PY

RFLAGS="--edition=2021 --crate-type=staticlib -C opt-level=3 -C panic=abort -C codegen-units=1 -C target-cpu=native"
$RUSTC $RFLAGS --crate-name registry_rust "$out/registry_rust.rs" -o "$out/libregistry_rust.a"
$RUSTC $RFLAGS --crate-name registry_rust --emit=llvm-ir "$out/registry_rust.rs" -o "$out/registry_rust.ll"
$CC -O3 -flto $ARCH_FLAG -c "$out/registry_rust.ll" -o "$out/registry_rust.o"

# 3. Compile C sources with IDENTICAL flags (-O3 -flto -mcpu/march=native)
CFLAGS="-DSQLITE_MAX_WORKER_THREADS=4 -DSQLITE_ENABLE_UNLOCK_NOTIFY -O3 -flto $ARCH_FLAG -I$out"
$CC $CFLAGS -c "$out/sqlite3_master.c" -o "$out/sqlite3_c.o"
$CC $CFLAGS -DSQLITE_DANGER -c "$out/sqlite3.c" -o "$out/sqlite3_port.o"
$CC -O3 -flto $ARCH_FLAG -I"$out" -c "$out/speedtest1.c" -o "$out/speedtest1.o"
$CC -O3 -flto $ARCH_FLAG -c "$repo/bench/rattle_abort.c" -o "$out/rattle_abort.o"

# 4. Link all three candidates
$CC -O3 $LTO_LINK_FLAGS $ARCH_FLAG "$out/speedtest1.o" "$out/sqlite3_c.o" -lm -lpthread -ldl -o "$out/stock-c-speedtest1"
$CC -O3 $LTO_LINK_FLAGS $ARCH_FLAG "$out/speedtest1.o" "$out/sqlite3_port.o" "$out/registry_rust.o" "$out/libregistry_rust.a" -lm -lpthread -ldl -o "$out/rust-xlto-speedtest1"
$CC -O3 $LTO_LINK_FLAGS $ARCH_FLAG "$out/speedtest1.o" "$out/sqlite3_port.o" "$out/registry.o" "$out/rattle_abort.o" -lm -lpthread -ldl -o "$out/danger-xlto-speedtest1"

echo "=== Built binaries ==="
shasum -a 256 "$out/stock-c-speedtest1" "$out/rust-xlto-speedtest1" "$out/danger-xlto-speedtest1" 2>/dev/null || \
  sha256sum "$out/stock-c-speedtest1" "$out/rust-xlto-speedtest1" "$out/danger-xlto-speedtest1"
