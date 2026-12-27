/* Freestanding NironCC, built by Puppy Core D on Linux AMD64.
   One translation unit so Lite needs no external C preprocessor. */
typedef unsigned char byte;
typedef signed long word;
word puppy_syscall(word n, word a, word b, word c);
byte source[4097];
byte image[131072];
int pos;
int pc;
int machine;
int object;
int text_start;

void fail(int status) {
    puppy_syscall(60, status, 0, 0);
}

/* Target-independent bounded output. All patch sites precede publication. */
void put(int at, word value, int width) {
    if (at < 0 || at > 131072 - width) fail(3);
    while (width > 0) {
        image[at] = value;
        value = value >> 8;
        at = at + 1;
        width = width - 1;
    }
}

void out(int x) {
    put(pc, x, 1);
    pc = pc + 1;
}

void ins(word x) {
    put(pc, x, 4);
    pc = pc + 4;
}

/* 64 four-byte stack slots. Locals occupy the low slots. Temporaries
   grow above them and survive nested calls. Keep SP 16-byte aligned. */
void enter(void) {
    if (machine == 62) {
        out(0x48); out(0x81); out(0xec); ins(264);
    } else if (machine == 183) {
        ins(0xd10443ff); /* sub sp,sp,272 */
        ins(0xf90083fe); /* str x30,[sp,256] */
    } else {
        ins(0xef010113); /* addi sp,sp,-272 */
        ins(0x10113023); /* sd ra,256(sp) */
    }
}

void leave(void) {
    if (machine == 62) {
        out(0x48); out(0x81); out(0xc4); ins(264); out(0xc3);
    } else if (machine == 183) {
        ins(0xf94083fe); ins(0x910443ff); ins(0xd65f03c0);
    } else {
        ins(0x10013083); ins(0x11010113); ins(0x00008067);
    }
}

/* reg is argument index 0..3, or 4 for the result accumulator. */
void transfer(int load, int reg, int index, int wide) {
    int r;
    int offset;
    if (index < 0 || index >= 64) fail(3);
    if (wide && (index & 1)) fail(3);
    offset = 4 * index;
    if (machine == 62) {
        if (wide) out(0x48);
        r = 0;
        if (reg == 0) r = 7;
        if (reg == 1) r = 6;
        if (reg == 2) r = 2;
        if (reg == 3) r = 1;
        if (load) out(0x8b);
        else out(0x89);
        out(0x84 + 8*r); out(0x24); ins(offset);
        return;
    }
    if (reg == 4) reg = 0;
    if (machine == 183) {
        if (wide) {
            if (load) ins(0xf94003e0 + index*512 + reg);
            else ins(0xf90003e0 + index*512 + reg);
        } else if (load) ins(0xb94003e0 + index*1024 + reg);
        else ins(0xb90003e0 + index*1024 + reg);
    } else {
        r = 10 + reg;
        if (load) ins(0x12003 + (wide << 12) + r*128 + (offset << 20));
        else ins(0x12023 + (wide << 12) + (r << 20) + ((offset >> 5) << 25) + ((offset & 31) << 7));
    }
}

void slot(int load, int reg, int index) {
    transfer(load,reg,index,0);
}

void literal(int value) {
    if (machine == 62) { out(0xb8); ins(value); }
    else if (machine == 183) ins(0x52800000 + value*32);
    else ins(0x513 + (value << 20));
}

/* First operand is stored in the frame, second in eax/w0/a0. */
void arithmetic(int left, int op) {
    if (machine == 62) {
        out(0x89); out(0xc1); /* ecx = eax */
        slot(1,4,left);
        if (op == 43) { out(0x01); out(0xc8); }
        else if (op == 45) { out(0x29); out(0xc8); }
        else { out(0x0f); out(0xaf); out(0xc1); }
    } else if (machine == 183) {
        slot(1,1,left);
        if (op == 43) ins(0x0b000020);
        else if (op == 45) ins(0x4b000020);
        else ins(0x1b007c20);
    } else {
        slot(1,1,left);
        if (op == 43) ins(0x00a5853b); /* addw a0,a1,a0 */
        else if (op == 45) ins(0x40a5853b);
        else {
            /* RV64I has no mul. Shift and add modulo 2^32, at most 32 turns. */
            ins(0x00050293); /* mv t0,a0 */
            ins(0x00000513); /* li a0,0 */
            ins(0x0015f313); /* andi t1,a1,1 */
            ins(0x00030463); /* beqz t1,+8 */
            ins(0x0055053b); /* addw a0,a0,t0 */
            ins(0x0012929b); /* slliw t0,t0,1 */
            ins(0x0015d59b); /* srliw a1,a1,1 */
            ins(0xfe0596e3); /* bnez a1,-20 */
        }
    }
}

word rv_jump(int d) {
    return 0x6f | ((d & 0x100000) << 11) | ((d & 0x7fe) << 20)
            | ((d & 0x800) << 9) | (d & 0xff000);
}

/* Address in rax/x0/a0. Pointers use two aligned slots, int arrays
   keep the C element stride of four bytes. */
void address(int index) {
    if (machine == 62) {
        out(0x48); out(0x8d); out(0x84); out(0x24); ins(4*index);
    } else if (machine == 183) ins(0x910003e0 + (index << 12));
    else ins(0x10513 + (index << 22));
}

void indirect(int store, int base) {
    if (store) transfer(1,1,base,1);
    if (machine == 62) {
        if (store) { out(0x89); out(0x06); } /* [rsi] = eax */
        else { out(0x8b); out(0x00); }
    } else if (machine == 183) {
        if (store) ins(0xb9000020);
        else ins(0xb9400000);
    } else {
        if (store) ins(0x00a5a023);
        else ins(0x00052503);
    }
}

void scaled(int base, int kind) {
    transfer(1,1,base,1);
    if (machine == 62) {
        if (kind == 1) { out(0x48); out(0x98); } /* cdqe */
        else { out(0x89); out(0xc0); }
        out(0x48); out(0x8d); out(0x04); out(0x86); /* rsi+rax*4 */
    } else if (machine == 183) {
        if (kind == 1) ins(0x8b20c820); /* add x0,x1,w0,sxtw #2 */
        else ins(0x8b204820);
    } else {
        if (kind == 2) {
            ins(0x02051513); ins(0x02055513); /* zero extend */
        }
        ins(0x00251513); ins(0x00a58533);
    }
}

/* op: 0 ==, 1 !=, 2 <, 3 >=, 4 >, 5 <=. Odd op inverts the test. */
void compare(int left, int op, int uns) {
    int code;
    slot(1,1,left);
    if (machine == 62) {
        out(0x39); out(0xc6); /* cmp esi,eax */
        code = 0x94;
        if (op >= 2) {
            code = 0x9c;
            if (uns) code = 0x92;
        }
        if (op >= 4) {
            code = 0x9f;
            if (uns) code = 0x97;
        }
        out(0x0f); out(code ^ (op & 1)); out(0xc0);
        out(0x0f); out(0xb6); out(0xc0);
    } else if (machine == 183) {
        ins(0x6b00003f); /* cmp w1,w0 */
        code = 1; /* cset uses the inverse condition */
        if (op >= 2) {
            code = 10;
            if (uns) code = 2;
        }
        if (op >= 4) {
            code = 13;
            if (uns) code = 9;
        }
        ins(0x1a9f07e0 + ((code ^ (op & 1)) << 12));
    } else {
        if (op < 2) { ins(0x00a5c533); ins(0x00153513); }
        else {
            /* LW and word ALU operations sign-extend both operands, so
               SLTU preserves the unsigned ordering of their low words. */
            if (op < 4) ins(0x00a5a533 + (uns << 12));
            else ins(0x00b52533 + (uns << 12));
        }
        if (op & 1) ins(0x00154513);
    }
}

/* Reserve a jump and patch its displacement once the target is known.
   RISC-V conditional branches only skip the following long-range JAL. */
int jump(int conditional) {
    int at;
    if (machine == 62) {
        if (conditional) {
            out(0x85); out(0xc0); out(0x0f); out(0x84);
        } else out(0xe9);
    } else if (conditional) {
        if (machine == 183) ins(0x35000040); /* cbnz w0,+8 */
        else ins(0x00051463); /* bnez a0,+8 */
    }
    at = pc;
    ins(0);
    return at;
}

void patch(int at, int dest) {
    int d;
    d = dest-at;
    if (machine == 62) put(at,d-4,4);
    else if (machine == 183) put(at,0x14000000 | ((d >> 2) & 0x3ffffff),4);
    else put(at,rv_jump(d),4);
}

void call_at(int dest) {
    int d;
    d = dest - pc;
    if (machine == 62) {
        out(0xe8); ins(d-5);
    } else if (machine == 183) {
        ins(0x94000000 + ((d >> 2) & 0x3ffffff));
    } else {
        /* jal ra, displacement. The bounded image fits its signed range. */
        ins(rv_jump(d) | 128);
    }
}

int space(int c) {
    return c == 32 || (c >= 9 && c <= 13);
}

void skip(void) {
    while (1) {
        while (space(source[pos])) pos = pos + 1;
        if (source[pos] != 47) return;
        if (source[pos+1] == 47) {
            pos = pos+2;
            while (source[pos] && source[pos] != 10 && source[pos] != 13) pos = pos+1;
        } else if (source[pos+1] == 42) {
            pos = pos+2;
            while (source[pos] && !(source[pos] == 42 && source[pos+1] == 47)) pos = pos+1;
            if (!source[pos]) fail(2);
            pos = pos+2;
        } else return;
    }
}

int take(char *s) {
    int i;
    skip();
    i = 0;
    while (s[i]) {
        if (source[pos] != s[i]) {
            pos = pos - i;
            return 0;
        }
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

/* Names refer directly to the immutable source buffer. */
int names[64];
int arity[64];
int entry[64];
int lengths[64];
int locals[32];
int nfunc;
int nlocal;
int initializing;
int mainpc;
int folded;
int fixoff[512];
int fixfn[512];
int nfix;

int letter(int c) {
    return c == 95 || (c >= 65 && c <= 90) || (c >= 97 && c <= 122);
}

int part(int c) {
    return letter(c) || digit(c);
}

int keyword(char *s) {
    int saved;
    skip();
    saved = pos;
    if (take(s) && !part(source[pos])) return 1;
    pos = saved;
    return 0;
}

int reserved(int at) {
    char *list;
    int i;
    int j;
    list = "auto break case char const continue default do double else enum extern float for goto if inline int long register restrict return short signed sizeof static struct switch typedef union unsigned void volatile while _Bool _Complex _Imaginary ";
    i = 0;
    while (list[i]) {
        j = at;
        while (list[i] == source[j] && list[i] != 32) {
            i = i + 1;
            j = j + 1;
        }
        if (list[i] == 32 && !part(source[j])) return 1;
        while (list[i] != 32) i = i + 1;
        i = i + 1;
    }
    return 0;
}

int name(void) {
    int at;
    skip();
    at = pos;
    if (!letter(source[pos]) || reserved(at)) fail(2);
    while (part(source[pos])) pos = pos + 1;
    return at;
}

int lookup(int *table, int count, int at) {
    int i;
    int j;
    i = 0;
    while (i < count) {
        j = 0;
        while (part(source[at+j]) && source[at+j] == source[table[i]+j]) j = j + 1;
        if (!part(source[at+j]) && !part(source[table[i]+j])) return i;
        i = i + 1;
    }
    return -1;
}

/* Signed and unsigned have identical low 32 bits for +, -, *. */
int scalar(void) {
    if (keyword("int")) return 1;
    if (!keyword("unsigned")) return 0;
    keyword("int");
    return 2;
}

/* Type codes 1 and 2 denote int and unsigned. Adding 2 gives the
   corresponding pointer type. Arrays decay to pointers when read. */
int types[32];
int arrays[32];
int locations[32];
int params[256];
int results[64];
int used;
int result_type;
int statements;

int aligned(int base) {
    return base + (base & 1);
}

void compatible(int kind) {
    if ((kind > 2 || result_type > 2) && kind != result_type) fail(2);
}

void integer(void) {
    if (result_type > 2) fail(2);
}

int local(int kind, int parameter) {
    int at;
    int count;
    int i;
    if (take("*")) kind = kind + 2;
    at = name();
    if (lookup(locals,nlocal,at) >= 0) fail(2);
    if (nlocal >= 32) fail(3);
    i = nlocal;
    nlocal = nlocal + 1;
    locals[i] = at;
    count = 0;
    if (take("[")) {
        if (kind > 2) fail(2);
        if (!parameter) {
            count = number();
            if (count < 1) fail(2);
        }
        if (!take("]")) fail(2);
        kind = kind + 2;
    }
    types[i] = kind;
    arrays[i] = count;
    if (kind > 2 && !count) used = aligned(used);
    locations[i] = used;
    if (count) used = used + count;
    else if (kind > 2) used = used + 2;
    else used = used + 1;
    if (used > 64) fail(3);
    return i;
}

int expr(int depth, int base);

void variable(int i) {
    if (initializing && i == nlocal-1) fail(2);
    result_type = types[i];
    if (arrays[i]) address(locations[i]);
    else transfer(1,4,locations[i],result_type > 2);
}

void index_address(int depth, int base) {
    int kind;
    kind = result_type;
    if (kind <= 2) fail(2);
    base = aligned(base);
    transfer(0,4,base,1);
    expr(depth+1,base+2);
    integer();
    if (!take("]")) fail(2);
    scaled(base,result_type);
    result_type = kind;
}

void invoke(int f, int depth, int base) {
    int i;
    int wide;
    int start;
    start = base;
    i = 0;
    while (i < arity[f]) {
        if (i && !take(",")) fail(2);
        expr(depth+1,base);
        compatible(params[f*4+i]);
        wide = result_type > 2;
        if (wide) base = aligned(base);
        transfer(0,4,base,wide);
        base = base + 1 + wide;
        i = i + 1;
    }
    if (!take(")")) fail(2);
    base = start;
    i = 0;
    while (i < arity[f]) {
        wide = params[f*4+i] > 2;
        if (wide) base = aligned(base);
        transfer(1,i,base,wide);
        base = base + 1 + wide;
        i = i + 1;
    }
    if (entry[f]) call_at(entry[f]);
    else {
        if (nfix >= 512) fail(3);
        out(0xe8);
        fixoff[nfix] = pc - text_start;
        fixfn[nfix] = f;
        nfix = nfix + 1;
        ins(0);
    }
    result_type = results[f];
}

int factor(int depth, int base) {
    int i;
    int at;
    int f;
    int x;
    if (depth > 32) fail(2);
    if (take("(")) {
        x = expr(depth+1,base);
        if (!take(")")) fail(2);
        return x;
    }
    if (take("!")) {
        factor(depth+1,base);
        integer();
        slot(0,4,base);
        literal(0);
        compare(base,0,0);
        result_type = 1;
        return -1;
    }
    if (take("&")) {
        i = lookup(locals,nlocal,name());
        if (i < 0 || (initializing && i == nlocal-1)) fail(2);
        if (take("[")) {
            variable(i);
            index_address(depth,base);
        } else {
            if (types[i] > 2) fail(2);
            address(locations[i]);
            result_type = types[i]+2;
        }
        return -1;
    }
    if (take("*")) {
        factor(depth+1,base);
        if (result_type <= 2) fail(2);
        indirect(0,0);
        result_type = result_type-2;
        return -1;
    }
    if (digit(source[pos])) {
        x = number();
        if (x < 0) fail(2);
        literal(x);
        result_type = 1;
        return x;
    }
    at = name();
    i = lookup(locals,nlocal,at);
    if (i >= 0) {
        variable(i);
        if (take("[")) {
            index_address(depth,base);
            indirect(0,0);
            result_type = result_type-2;
        }
        return -1;
    }
    f = lookup(names,nfunc,at);
    if (f < 0 || !take("(")) fail(2);
    invoke(f,depth,base);
    return -1;
}

int product(int depth, int base) {
    int x;
    int y;
    int kind;
    x = factor(depth,base);
    while (take("*")) {
        integer();
        kind = result_type;
        slot(0,4,base);
        y = factor(depth,base+1);
        integer();
        if (kind == 2) result_type = 2;
        arithmetic(base,42);
        if (x < 0 || y < 0) x = -1;
        else {
            x = x*y;
            if (x > 255) fail(2);
        }
    }
    return x;
}

int sum(int depth, int base) {
    int x;
    int y;
    int op;
    int kind;
    int tmp;
    x = product(depth,base);
    while (source[pos] == 43 || source[pos] == 45) {
        op = source[pos];
        pos = pos + 1;
        kind = result_type;
        if (kind > 2) {
            if (op != 43) fail(2);
            tmp = aligned(base);
            transfer(0,4,tmp,1);
            product(depth,tmp+2);
            integer();
            scaled(tmp,result_type);
            result_type = kind;
            x = -1;
        } else {
            slot(0,4,base);
            y = product(depth,base+1);
            integer();
            if (kind == 2) result_type = 2;
            arithmetic(base,op);
            if (x < 0 || y < 0) x = -1;
            else {
                if (op == 43) x = x+y;
                else x = x-y;
                if (x < 0 || x > 255) fail(2);
            }
        }
    }
    return x;
}

/* The right side of equality may contain a relational comparison. */
int comparison(int depth, int base, int equality) {
    int x;
    int op;
    int kind;
    if (equality) x = comparison(depth,base,0);
    else x = sum(depth,base);
    while (1) {
        if (equality) {
            if (take("==")) op = 0;
            else if (take("!=")) op = 1;
            else break;
        } else {
            if (take("<=")) op = 5;
            else if (take(">=")) op = 3;
            else if (take("<")) op = 2;
            else if (take(">")) op = 4;
            else break;
        }
        integer();
        kind = result_type;
        slot(0,4,base);
        if (equality) comparison(depth,base+1,0);
        else sum(depth,base+1);
        integer();
        compare(base,op,kind == 2 || result_type == 2);
        result_type = 1;
        x = -1;
    }
    return x;
}

/* Short circuit before parsing the right operand into the output.
   Both paths leave a normalized int. */
void truth(int base) {
    integer();
    slot(0,4,base);
    literal(0);
    compare(base,1,0);
    result_type = 1;
}

int conjunction(int depth, int base) {
    int x;
    int no;
    x = comparison(depth,base,1);
    while (take("&&")) {
        integer();
        no = jump(1);
        comparison(depth,base,1);
        truth(base);
        patch(no,pc);
        x = -1;
    }
    return x;
}

int expr(int depth, int base) {
    int x;
    int no;
    int end;
    x = conjunction(depth,base);
    while (take("||")) {
        integer();
        no = jump(1);
        literal(1);
        end = jump(0);
        patch(no,pc);
        conjunction(depth,base);
        truth(base);
        patch(end,pc);
        x = -1;
    }
    return x;
}

void declaration(int kind) {
    int i;
    int count;
    i = local(kind,0);
    if (!take("=")) fail(2);
    initializing = 1;
    if (arrays[i]) {
        if (!take("{")) fail(2);
        count = 0;
        while (1) {
            if (count >= arrays[i]) fail(2);
            expr(0,used);
            integer();
            slot(0,4,locations[i]+count);
            count = count+1;
            if (take("}")) break;
            if (!take(",")) fail(2);
            if (take("}")) break;
        }
        if (count < arrays[i]) literal(0);
        while (count < arrays[i]) {
            slot(0,4,locations[i]+count);
            count = count+1;
        }
    } else {
        expr(0,used);
        compatible(types[i]);
        transfer(0,4,locations[i],types[i] > 2);
    }
    initializing = 0;
    if (!take(";")) fail(2);
}

void assignment(void) {
    int deref;
    int at;
    int i;
    int tmp;
    int f;
    int op;
    deref = take("*");
    at = name();
    i = lookup(locals,nlocal,at);
    if (i < 0) {
        f = lookup(names,nfunc,at);
        if (deref || f < 0 || !take("(")) fail(2);
        invoke(f,0,used);
        return;
    }
    tmp = aligned(used);
    if (deref || take("[")) {
        variable(i);
        if (result_type <= 2) fail(2);
        if (!deref) index_address(0,tmp);
        transfer(0,4,tmp,1);
        if (!take("=")) fail(2);
        expr(0,tmp+2);
        integer();
        indirect(1,tmp);
        return;
    }
    if (arrays[i]) fail(2);
    if (take("=")) {
        expr(0,used);
        compatible(types[i]);
    } else {
        if (types[i] > 2) fail(2);
        if (take("++")) op = 43;
        else if (take("--")) op = 45;
        else fail(2);
        literal(1);
        arithmetic(locations[i],op);
    }
    transfer(0,4,locations[i],types[i] > 2);
}

int statement(int depth);

/* A block may reuse slots after its closing brace. Reject unreachable
   statements and any function that can fall off its end. */
int block(int depth) {
    int saved;
    int mark;
    int done;
    int kind;
    if (depth > 32) fail(3);
    saved = nlocal;
    mark = used;
    done = 0;
    while (!take("}")) {
        if (done) fail(2);
        kind = scalar();
        if (kind) {
            statements = statements+1;
            declaration(kind);
        } else done = statement(depth);
    }
    nlocal = saved;
    used = mark;
    return done;
}

int condition(void) {
    if (!take("(")) fail(2);
    expr(0,used);
    integer();
    if (!take(")")) fail(2);
    return jump(1);
}

/* Emit test, skip over increment, increment -> test, body -> increment.
   This keeps parsing single-pass even for nested for statements. */
void counted(int depth) {
    int saved;
    int mark;
    int kind;
    int test;
    int finish;
    int body;
    int step;
    saved = nlocal;
    mark = used;
    if (!take("(")) fail(2);
    kind = scalar();
    if (kind) declaration(kind);
    else {
        assignment();
        if (!take(";")) fail(2);
    }
    test = pc;
    expr(0,used);
    integer();
    if (!take(";")) fail(2);
    finish = jump(1);
    body = jump(0);
    step = pc;
    assignment();
    if (!take(")")) fail(2);
    patch(jump(0),test);
    patch(body,pc);
    statement(depth+1);
    patch(jump(0),step);
    patch(finish,pc);
    nlocal = saved;
    used = mark;
}

int statement(int depth) {
    int test;
    int no;
    int end;
    int yes_done;
    int no_done;
    int value;
    if (depth > 32) fail(3);
    statements = statements+1;
    if (take("{")) return block(depth+1);
    if (keyword("return")) {
        value = expr(0,used);
        integer();
        if (!take(";")) fail(2);
        if (statements == 1) folded = value;
        leave();
        return 1;
    }
    if (keyword("if")) {
        no = condition();
        yes_done = statement(depth+1);
        if (!keyword("else")) {
            patch(no,pc);
            return 0;
        }
        end = jump(0);
        patch(no,pc);
        no_done = statement(depth+1);
        patch(end,pc);
        return yes_done && no_done;
    }
    if (keyword("while")) {
        test = pc;
        no = condition();
        statement(depth+1);
        patch(jump(0),test);
        patch(no,pc);
        return 0;
    }
    if (keyword("for")) {
        counted(depth);
        return 0;
    }
    assignment();
    if (!take(";")) fail(2);
    return 0;
}

void function(void) {
    int kind;
    int at;
    int ismain;
    int i;
    int t;
    kind = scalar();
    if (!kind) fail(2);
    at = pos;
    ismain = keyword("main");
    pos = at;
    at = name();
    if (lookup(names,nfunc,at) >= 0 || !take("(")) fail(2);
    if (nfunc >= 64) fail(3);
    names[nfunc] = at;
    results[nfunc] = kind;
    nlocal = 0;
    used = 0;
    if (!keyword("void")) {
        while (1) {
            t = scalar();
            if (!t || nlocal >= 4) fail(2);
            i = local(t,1);
            params[nfunc*4+i] = types[i];
            if (!take(",")) break;
        }
    }
    if (!take(")")) fail(2);
    arity[nfunc] = nlocal;
    if (ismain && (kind != 1 || nlocal)) fail(2);
    if (object && take(";")) {
        nfunc = nfunc + 1;
        return;
    }
    if (!take("{")) fail(2);
    entry[nfunc] = pc;
    enter();
    i = 0;
    while (i < nlocal) {
        transfer(0,i,locations[i],types[i] > 2);
        i = i + 1;
    }
    statements = 0;
    folded = -1;
    if (!block(0)) fail(2);
    lengths[nfunc] = pc - entry[nfunc];
    if (ismain) mainpc = entry[nfunc];
    nfunc = nfunc + 1;
}

void executable(void) {
    int start;
    if (!mainpc) fail(2);
    if (nfunc == 1 && folded >= 0) {
        pc = text_start;
        start = pc;
        if (machine == 62) { out(0xbf); ins(folded); }
        else literal(folded);
    } else {
        start = pc;
        call_at(mainpc);
        if (machine == 62) { out(0x89); out(0xc7); }
    }
    if (machine == 62) { out(0xb8); ins(60); out(15); out(5); }
    else if (machine == 183) { ins(0xd2800ba8); ins(0xd4000001); }
    else { ins(0x05d00893); ins(0x73); }
    image[16] = 2;
    put(24,0x400000+start,8);
    image[32] = 64;
    image[54] = 56;
    image[56] = 1;
    image[64] = 1;
    image[68] = 5;
    put(80,0x400000,8);
    put(88,0x400000,8);
    put(96,pc,8);
    put(104,pc,8);
    if (machine == 183) put(112,65536,8);
    else put(112,4096,8);
}

/* AMD64 ET_REL. Symbol and section names share the same string table. */
int strings;
int offsets[64];

int string(char *s) {
    int at;
    int i;
    at = pc - strings;
    i = 0;
    while (s[i]) {
        out(s[i]);
        i = i + 1;
    }
    out(0);
    return at;
}

void zeros(int n) {
    while (n > 0) {
        out(0);
        n = n - 1;
    }
}

void section(int title, int kind, int flags, int offset, int size, int align) {
    int at;
    at = pc;
    zeros(64);
    put(at,title,4);
    put(at+4,kind,4);
    put(at+8,flags,8);
    put(at+24,offset,8);
    put(at+32,size,8);
    put(at+48,align,8);
}

void relocatable(void) {
    int text;
    int sym;
    int str;
    int rela;
    int stack;
    int strsize;
    int symbols;
    int fixes;
    int i;
    int j;
    strings = pc;
    out(0);
    text = string(".text");
    sym = string(".symtab");
    str = string(".strtab");
    rela = string(".rela.text");
    stack = string(".note.GNU-stack");
    i = 0;
    while (i < nfunc) {
        offsets[i] = pc - strings;
        j = names[i];
        while (part(source[j])) {
            out(source[j]);
            j = j + 1;
        }
        out(0);
        i = i + 1;
    }
    strsize = pc - strings;
    while (pc & 7) out(0);
    symbols = pc;
    zeros(24);
    i = 0;
    while (i < nfunc) {
        ins(offsets[i]);
        out(0x12); out(0); /* STB_GLOBAL, STT_FUNC */
        if (entry[i]) {
            out(1); out(0);
            ins(entry[i] - text_start); ins(0);
        } else zeros(10);
        ins(lengths[i]); ins(0);
        i = i + 1;
    }
    fixes = pc;
    i = 0;
    while (i < nfix) {
        ins(fixoff[i]); ins(0);
        ins(4); ins(fixfn[i]+1); /* R_X86_64_PLT32 */
        ins(-4); ins(-1);
        i = i + 1;
    }
    image[16] = 1;
    put(40,pc,8);
    image[58] = 64;
    image[60] = 6;
    image[62] = 3;
    zeros(64);
    section(text,1,6,text_start,strings-text_start,1);
    section(sym,2,0,symbols,fixes-symbols,8);
    put(pc-24,3,4); put(pc-20,1,4); put(pc-8,24,8);
    section(str,3,0,strings,strsize,1);
    section(rela,4,64,fixes,nfix*24,8);
    put(pc-24,2,4); put(pc-20,1,4); put(pc-8,24,8);
    section(stack,1,0,strings,0,1);
}

int main(int argc, char **argv) {
    word n;
    int size;
    object = argc == 2 && same(argv[1], "-c");
    if (object) machine = 62;
    else machine = target(argc,argv);
    if (!machine) return 2;
    size = 0;
    while (size <= 4096) {
        n = puppy_syscall(0, 0, (word)(source + size), 4097 - size);
        if (n == 0) break;
        if (n < 0 && n != -4) return 1;
        if (n > 0) size = size + n;
    }
    if (size > 4096) return 3;
    /* This subset has no preprocessor line splicing, even in comments. */
    while (pos < size) {
        if (!source[pos] || source[pos] == 92) return 2;
        pos = pos+1;
    }
    pos = 0;
    put(0,0x464c457f,4);
    image[4] = 2;
    image[5] = 1;
    image[6] = 1;
    image[18] = machine;
    image[20] = 1;
    image[52] = 64;
    text_start = 120;
    if (object) text_start = 64;
    pc = text_start;
    folded = -1;
    skip();
    while (pos < size) {
        function();
        skip();
    }
    if (!nfunc) return 2;
    if (object) relocatable();
    else executable();
    size = 0;
    while (size < pc) {
        n = puppy_syscall(1, 1, (word)(image + size), pc - size);
        if (n <= 0 && n != -4) return 1;
        if (n > 0) size = size + n;
    }
    return 0;
}
