/* First freestanding NironCC stage. Linux AMD64, compiled by Puppy Core. */
typedef unsigned char byte;
typedef signed long word;
word puppy_syscall(word n, word a, word b, word c);
byte source[4097];
byte image[132];
int pos;

int space(int c) {
    return c == 32 || (c >= 9 && c <= 13);
}

void skip(void) {
    while (space(source[pos])) pos = pos + 1;
}

int take(char *s) {
    int i;
    skip();
    i = 0;
    while (s[i]) {
        if (source[pos] != s[i]) return 0;
        pos = pos + 1;
        i = i + 1;
    }
    return 1;
}

int digit(int c) {
    return c >= 48 && c <= 57;
}

int number(void) {
    int x;
    skip();
    if (!digit(source[pos])) return -1;
    if (source[pos] == 48 && digit(source[pos + 1])) return -1;
    x = 0;
    while (digit(source[pos])) {
        x = x * 10 + source[pos] - 48;
        if (x > 255) return -1;
        pos = pos + 1;
    }
    return x;
}

/* Constant expressions. Bound recursion and every intermediate value. */
int expr(int depth);

int factor(int depth) {
    int value;
    skip();
    if (source[pos] != 40) return number();
    if (depth >= 32) return -1;
    pos = pos + 1;
    value = expr(depth + 1);
    if (!take(")")) return -1;
    return value;
}

int product(int depth) {
    int x;
    int y;
    x = factor(depth);
    if (x < 0) return -1;
    skip();
    while (source[pos] == 42) {
        pos = pos + 1;
        y = factor(depth);
        if (y < 0 || x * y > 255) return -1;
        x = x * y;
        skip();
    }
    return x;
}

int expr(int depth) {
    int x;
    int y;
    int op;
    x = product(depth);
    if (x < 0) return -1;
    skip();
    while (source[pos] == 43 || source[pos] == 45) {
        op = source[pos];
        pos = pos + 1;
        y = product(depth);
        if (y < 0) return -1;
        if (op == 43) x = x + y;
        else x = x - y;
        if (x < 0 || x > 255) return -1;
        skip();
    }
    return x;
}

int parse(int size) {
    int x;
    if (!take("int") || !space(source[pos])) return -1;
    if (!take("main") || !take("(") || !take("void")) return -1;
    if (!take(")") || !take("{") || !take("return")) return -1;
    if (!space(source[pos]) && source[pos] != 40) return -1;
    x = expr(0);
    if (x < 0 || !take(";") || !take("}")) return -1;
    skip();
    if (pos != size) return -1;
    return x;
}

int same(char *a, char *b) {
    int i;
    i = 0;
    while (a[i] && a[i] == b[i]) i = i + 1;
    return a[i] == b[i];
}

int target(int argc, char **argv) {
    if (argc == 1) return 62;
    if (argc != 3 || !same(argv[1], "--target")) return 0;
    if (same(argv[2], "x86_64-linux")) return 62;
    if (same(argv[2], "aarch64-linux")) return 183;
    if (same(argv[2], "riscv64-linux")) return 243;
    return 0;
}

/* Static storage is zero-filled. ELF64, one RX segment, no interpreter. */
void emit(int status, int machine) {
    image[0] = 127;
    image[1] = 69;
    image[2] = 76;
    image[3] = 70;
    image[4] = 2;
    image[5] = 1;
    image[6] = 1;
    image[16] = 2;
    image[18] = machine;
    image[20] = 1;
    image[24] = 120;
    image[26] = 64;
    image[32] = 64;
    image[52] = 64;
    image[54] = 56;
    image[56] = 1;
    image[64] = 1;
    image[68] = 5;
    image[82] = 64;
    image[90] = 64;
    image[96] = 132;
    image[104] = 132;
    image[113] = 16;
    if (machine == 183) {
        /* movz w0, status / movz x8, 93 / svc 0 */
        image[112] = 0;
        image[113] = 0;
        image[114] = 1;
        image[120] = status * 32;
        image[121] = status / 8;
        image[122] = 128;
        image[123] = 82;
        image[124] = 168;
        image[125] = 11;
        image[126] = 128;
        image[127] = 210;
        image[128] = 1;
        image[131] = 212;
        return;
    }
    if (machine == 243) {
        /* addi a0, zero, status / addi a7, zero, 93 / ecall */
        image[120] = 19;
        image[121] = 5;
        image[122] = status * 16;
        image[123] = status / 16;
        image[124] = 147;
        image[125] = 8;
        image[126] = 208;
        image[127] = 5;
        image[128] = 115;
        return;
    }
    /* mov edi, status / mov eax, 60 / syscall */
    image[120] = 191;
    image[121] = status;
    image[125] = 184;
    image[126] = 60;
    image[130] = 15;
    image[131] = 5;
}

int main(int argc, char **argv) {
    word n;
    int size;
    int result;
    int machine;
    machine = target(argc, argv);
    if (!machine) return 2;
    size = 0;
    while (size <= 4096) {
        n = puppy_syscall(0, 0, (word)(source + size), 4097 - size);
        if (n == 0) break;
        if (n < 0 && n != -4) return 1;
        if (n > 0) size = size + n;
    }
    if (size > 4096) return 3;
    result = parse(size);
    if (result < 0) return 2;
    emit(result, machine);
    size = 0;
    while (size < 132) {
        n = puppy_syscall(1, 1, (word)(image + size), 132 - size);
        if (n <= 0 && n != -4) return 1;
        if (n > 0) size = size + n;
    }
    return 0;
}
