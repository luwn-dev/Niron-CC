# NironCC

First Linux x86-64 bootstrap compiler. Puppy Core D builds src/nironcc.c.
It reads a small C subset from stdin and writes a 132-byte ELF executable
to stdout. It accepts a single int main(void) returning an unsigned decimal
constant or a sum of them, in the range 0 through 255. No leading zeroes
except for zero itself. No comments, declarations or other expressions.
This is a fixed-address experiment without libc or a linker.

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
