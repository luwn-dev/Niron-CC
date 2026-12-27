# NironCC

Puppy Core D builds NironCC on Linux x86-64. The compiler reads a single
translation unit from stdin. By default stdout receives a fixed-address
Linux ELF64 executable with one RX load segment and a direct exit syscall.
Select `--target x86_64-linux` (default), `aarch64-linux` or `riscv64-linux`.
The last two are cross targets. A single constant-only main still produces
132 bytes. Other programs call main and use ordinary function calls.

## Current C subset

- Define functions before use. Each takes `void` or up to four named parameters.
  Use `int`, `unsigned` or `unsigned int` for results, parameters and locals.
  Executables require `int main(void)`. Recursion is unsupported.
- Each body has zero or more initialized local declarations and one return.
  Expressions allow identifiers, calls, parentheses and binary +, - and *
  with C precedence. Decimal literals and constant subexpressions must be
  in 0–255 with no leading zeroes except zero itself. Runtime operations
  use the low 32 bits. Avoid signed overflow. No general type checking,
  comments, preprocessor, pointers, control flow or aggregate types yet.
- Maximum 4096 input bytes, 64 functions, 32 parameters and locals combined
  per function, 32 nested calls/parentheses, 64 live four-byte slots per
  frame, 512 external call sites and 128 KiB of output.
- `-c` alone emits an AMD64 ELF relocatable object. Declare external callees
  with named prototypes. Each name may be declared or defined only once.
  External calls use R_X86_64_PLT32. Internal calls are bound directly.
  The external linker is used only for the interoperability tests.

## Build and test

On Linux x86-64, prepare the pinned Puppy sources and run the offline test.

```sh
git submodule update --init --checkout -- bootstrap/puppy
sh bootstrap/check.sh
```

The test runner uses Python for seed preparation and black-box checks.
It executes generated programs for all 256 exit statuses. To use an existing
Puppy Core D from the root of this repository, choose a fresh directory.

```sh
set -eu
d=$(mktemp -d)
"$CORE_D" -o "$d/nironcc" src/nironcc.c
"$d/nironcc" < tests/probe.c > "$d/app"
chmod +x "$d/app"
rc=0
"$d/app" || rc=$?
test "$rc" = 42
```

Compiler status codes are 0 for success, 1 for I/O error, 2 for invalid
or unsupported input, 3 for resource limits. Only publish the
output after success.


## Platform and empty-root tests

With qemu-aarch64 and qemu-riscv64 installed for verification, set
NIRON_CROSS_TESTS=1 when running sh bootstrap/check.sh. The test compiles
and executes all 256 exit values and six function programs per target.
Set NIRON_ABI_TESTS=1 to check AMD64 integer calls in both directions
with GCC and Clang. These tests use host tools outside the bootstrap.
Stack arguments, variadic calls, floating point, a static linker and
self-compilation remain open.

To build twice through Puppy Lite and run the native function probe:

```sh
unshare -Urn python3 tests/isolated.py
```

The Python fixture prepares the inputs, starts G0 and Lite, then redirects
the probe into the freshly built NironCC and launches its output. Each
program runs inside the root with an empty environment. The fixture and
Lite image remain part of the [trust boundary](bootstrap/puppy/docs/LITE.md).
