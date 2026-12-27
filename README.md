# NironCC

Compact C compiler project. The first milestone checks the compiler used to
build NironCC. No NironCC executable is available yet.

On Linux x86-64, prepare the pinned Puppy sources and run the offline test.

```sh
git submodule update --init --checkout -- bootstrap/puppy
sh bootstrap/check.sh
```

The check materializes Puppy's 220-byte seed, reproduces Core and compiles
a small C program with Core D. Python only writes the initial seed.
The next milestone is a minimal C-to-ELF compiler built by Core.
