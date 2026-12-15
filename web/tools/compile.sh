#!/bin/sh
# Freestanding C with no libc, allocator or JS glue. A local Rust toolchain also ships wasm-ld.
set -eu
cd "$(dirname "$0")/.."
linker=${WASM_LD:-$(command -v wasm-ld || true)}
if [ -z "$linker" ] && command -v rustc >/dev/null; then
  host=$(rustc -vV | sed -n 's/^host: //p')
  linker="$(rustc --print sysroot)/lib/rustlib/$host/bin/gcc-ld/wasm-ld"
fi
if [ ! -x "$linker" ]; then echo 'Set WASM_LD to a wasm-ld executable.' >&2; exit 1; fi
obj=$(mktemp)
trap 'rm -f "$obj"' EXIT
clang --target=wasm32 -std=c11 -O3 -Wall -Wextra -Werror -ffreestanding -c sim/move.c -o "$obj"
"$linker" --no-entry --strip-all --export-memory --export=spawn --export=advance --export=jump_state --export=restore_jump \
  --export=add_box --export=clear_boxes --export=configure "$obj" -o public/move.wasm
