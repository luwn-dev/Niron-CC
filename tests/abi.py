"""Linux AMD64 external compiler / linker audit, outside the seed path."""
from pathlib import Path
import subprocess as sp
import sys
import tempfile

niron = """
int host(int a,int b,int c,int d);
int mutate(int n, int *a, unsigned mask, unsigned *out);
int dispatch(int n, int *a, unsigned mask, unsigned *out) {
    int saved = a[1];
    int result = mutate(n, a + 1, mask, out);
    a[0] = result + saved;
    return a[1];
}
int local_address(int n) {
    int a[3] = {19, 23, 0};
    unsigned m = 0;
    mutate(n, a, 17, &m);
    return a[0] + a[1] + m;
}
int combine(int a,int b,int c,int d){return a-b*2+c*3-d*4;}
unsigned wrap(unsigned x,unsigned y){return x*y+17;}
int invoke(int a,int b,int c,int d) {
    int t=host(a,b,c,d);
    return t+host(d,host(a,b,c,d),b,a);
}
"""
host = """
int combine(int,int,int,int);
unsigned wrap(unsigned,unsigned);
int invoke(int,int,int,int);
int dispatch(int,int *,unsigned,unsigned *);
int local_address(int);
int mutate(int n,int *a,unsigned mask,unsigned *out) {
    *out = mask + 1;
    a[0] += n;
    return a[1];
}
static int calls;
int host(int a,int b,int c,int d) {
    calls++;
    return a*7-b*5+c*3-d;
}
int main(void) {
    if (combine(-1287,354,28591,-14) != -1287-354*2+28591*3+14*4) return 1;
    if (wrap(0xfffffffeu,0x80000005u) != 7u) return 2;
    int a=-75001,b=5,c=120,d=-72;
    int t=host(a,b,c,d);
    int expected=t+host(d,t,b,a);
    calls=0;
    int result=invoke(a,b,c,d);
    if (result!=expected || calls!=3) return 3;
    int data[] = {99, -37, 63};
    unsigned word = 0;
    if (dispatch(12, data, 0xfffffff0u, &word) != -25) return 4;
    if (data[0] != 26 || data[1] != -25 || data[2] != 63) return 5;
    if (word != 0xfffffff1u || local_address(12) != 72) return 6;
    return 0;
}
"""

with tempfile.TemporaryDirectory() as tmp:
    prog = Path(tmp)/'audit'
    obj = Path(tmp)/'niron.o'
    obj.write_bytes(sp.check_output([sys.argv[1], '-c'], input=niron.encode(), timeout=5))
    for cc in sys.argv[2:] or ['gcc']:
        sp.run([cc, '-O2', '-std=c99', '-o', prog, obj, '-x', 'c', '-'],
               input=host.encode(), check=True, timeout=30)
        sp.run([prog], check=True, timeout=5)
        print(cc, 'and NironCC passed both AMD64 call directions')
