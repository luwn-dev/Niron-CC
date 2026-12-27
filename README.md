# NironCC

Puppy Core D builds the compiler on Linux x86-64. It accepts a single
int main(void) returning a constant expression with decimal literals,
parentheses, addition, subtraction and multiplication. Multiplication has
higher precedence. Each intermediate result must fit 0–255. At most 32
parenthesis levels. No leading zeroes except zero itself. No comments,
declarations or other expressions.

The compiler reads stdin and emits a 132-byte fixed-address ELF to stdout.
Select --target x86_64-linux (default), aarch64-linux or riscv64-linux.
The ARM64 and RV64I profiles are cross targets. The ELF performs the
Linux exit syscall directly. The compiler does not yet implement a general
function ABI, static linker or self-compilation.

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
printf 'int main(void) { return 19 + 23; }' | "$d/nironcc" > "$d/app"
chmod +x "$d/app"
rc=0
"$d/app" || rc=$?
test "$rc" = 42
```

Compiler status codes are 0 for success, 1 for I/O error, 2 for invalid
or unsupported input, 3 for input exceeding 4096 bytes. Only publish the
output after success. The next steps are a typed frontend and AMD64 ABI tests.


## Platform and empty-root tests

With qemu-aarch64 and qemu-riscv64 installed for verification, set
NIRON_CROSS_TESTS=1 when running sh bootstrap/check.sh. The test compiles
and executes all 256 exit values per target. To build NironCC through
Puppy Lite and run a generated native program without TinyCC or glibc:

```sh
unshare -Urn python3 bootstrap/puppy/tests/lite.py --nironcc src/nironcc.c
```

The Python harness prepares the inputs and starts the seed and Lite.
The compiler and program execute inside the fresh root. See the
[trust boundary](bootstrap/puppy/docs/LITE.md).
