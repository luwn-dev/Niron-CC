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

int parse(int size) {
    int x;
    int y;
    if (!take("int") || !space(source[pos])) return -1;
    if (!take("main") || !take("(") || !take("void")) return -1;
    if (!take(")") || !take("{") || !take("return")) return -1;
    if (!space(source[pos])) return -1;
    x = number();
    if (x < 0) return -1;
    skip();
    while (source[pos] == 43) {
        pos = pos + 1;
        y = number();
        if (y < 0 || x + y > 255) return -1;
        x = x + y;
        skip();
    }
    if (!take(";") || !take("}")) return -1;
    skip();
    if (pos != size) return -1;
    return x;
}

/* Static storage is zero-filled. ELF64 header, one RX segment, then
   mov edi, imm32 / mov eax, SYS_exit / syscall. */
void emit(int status) {
    image[0] = 127;
    image[1] = 69;
    image[2] = 76;
    image[3] = 70;
    image[4] = 2;
    image[5] = 1;
    image[6] = 1;
    image[16] = 2;
    image[18] = 62;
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
    image[120] = 191;
    image[121] = status;
    image[125] = 184;
    image[126] = 60;
    image[130] = 15;
    image[131] = 5;
}

int main(void) {
    word n;
    int size;
    int result;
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
    emit(result);
    size = 0;
    while (size < 132) {
        n = puppy_syscall(1, 1, (word)(image + size), 132 - size);
        if (n <= 0 && n != -4) return 1;
        if (n > 0) size = size + n;
    }
    return 0;
}
