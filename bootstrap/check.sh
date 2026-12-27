#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
tmp=$(cd "$tmp" && pwd)
trap 'rm -rf "$tmp"' EXIT
python3 -c 'from pathlib import Path
import sys
Path(sys.argv[1]).write_bytes(bytes.fromhex(Path("bootstrap/puppy/bootstrap/g0.hex").read_text()))' "$tmp/g0"
chmod +x "$tmp/g0"
sh bootstrap/puppy/scripts/native-core.sh "$tmp/g0" "$tmp/core"
"$tmp/core/core-d" -o "$tmp/probe" tests/probe.c
rc=0
"$tmp/probe" || rc=$?
[ "$rc" = 42 ]
echo 'Puppy Core D compiled the NironCC bootstrap probe (exit 42)'
"$tmp/core/core-d" -o "$tmp/nironcc" src/nironcc.c
python3 tests/first.py "$tmp/nironcc"
python3 tests/functions.py "$tmp/nironcc"
python3 tests/control.py "$tmp/nironcc"
if [ "${NIRON_ABI_TESTS:-0}" = 1 ]; then
    python3 tests/abi.py "$tmp/nironcc" gcc clang
    python3 tests/differential.py "$tmp/nironcc" gcc clang
fi
if [ "${NIRON_CROSS_TESTS:-0}" = 1 ]; then
    python3 tests/targets.py "$tmp/nironcc"
fi
