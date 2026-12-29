#!/bin/bash
# Release MIR path for arm64 macOS until danger build --lib emits staticlibs.
set -euo pipefail
out=$1
[[ $(uname -sm) == "Darwin arm64" ]]
t=${DANGER_TOOLCHAIN:-$HOME/.danger/toolchain/aarch64-apple-darwin}
emit=${MIR_LLVM:-../danger/rattle/rattle/tools/mir-llvm/target/release/mir-llvm}
"$t/mir-llvm/library.sh" --rattle "$t/bin/rattle" --sources "$t/rattle" --mode release --output "$out/std-release"
args=()
mir=()
for c in core os access heap global alloc std; do
 f=$out/std-release/$c/$c
 args+=(--interface "$f.rti" --codegen-interface "$f.rtc")
 mir+=("$f.rtm")
done
# --lib roots zero-argument functions. Reference each export for reachability.
cp danger/native/lib.dg "$out/registry.rs"
echo 'pub fn exports() -> usize { danger_register as usize ^ danger_cancel as usize ^ danger_extension_at as usize ^ danger_reset as usize }' >> "$out/registry.rs"
"$t/bin/rattle" mir --crate-name registry --no-debug-assertions registry --library-crates core,os,access,heap,global,alloc,std "${args[@]}" --output "$out/registry.rtm" "$out/registry.rs"
"$emit" emit --hosted --lib --crate registry --target aarch64 --output "$out/registry.ll" "${mir[@]}" "$out/registry.rtm"
# Publish only scalar/pointer C signatures. Keep all implementation helpers internal.
python3 - "$out/registry.ll" <<'PY'
import pathlib, re, sys
p = pathlib.Path(sys.argv[1])
s = p.read_text()
for name, result, params in [
    ('register','i32',['ptr']*4), ('cancel','i32',['ptr']*4),
    ('reset','void',['ptr']*3), ('extension_at','i32',['ptr']*3+['i32','ptr'])]:
    sig = ', '.join(f'{ty} %arg{i}' for i,ty in enumerate(params))
    symbol = rf'@"registry::danger_{name}#\d+"'
    pattern = rf'define internal {result} {symbol}\({sig}\)'
    if len(re.findall(pattern,s)) != 1:
        sys.exit(f'Unexpected ABI for {name}')
    s = re.sub(pattern, f'define {result} @danger_{name}({sig})',s)
    s = re.sub(symbol, '@danger_'+name,s)
p.write_text(s)
PY
clang -O3 -c "$out/registry.ll" -o "$out/registry.o"
nm -u "$out/registry.o" > "$out/registry.imports"
if grep -E 'rattle|unsupported' "$out/registry.imports"; then exit 1; fi
