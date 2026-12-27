"""Branch, scope, pointer and array checks, including invalid source."""
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile


def compile_source(source, *opts, status=0):
    p = sp.run([sys.argv[1], *opts], input=source.encode(), capture_output=True, timeout=5)
    if p.returncode != status or (status and p.stdout):
        raise SystemExit(f'expected {status}, got {p.returncode} for {source[:160]}')
    return p.stdout


cases = [
    (Path('tests/array.c').read_text(), 42),
    ("""int bump(int *p) { *p = *p + 1; return *p; }
        int main(void) {
            int x = 0;
            int a = 0 && bump(&x);
            int b = 2 || bump(&x);
            int c = !x && bump(&x) && bump(&x);
            if (a || !b || !c || x!=2) return 7;
            return 42;
        }""", 42),
    ('int main(void){int a[5]={1,2,}; int *p=a+2; p[1]=40;'
     'int i=0; i--; return p[i]+p[1]+p[2];}', 42),
    ('int main(void){int a[3]={12,30,7};int *p=a;int *q=&a[1];'
     '*p=*q+*p; q=p; return *q;}', 42),
    ('int main(void){unsigned a[3]={1,21,0}; unsigned *p=a;'
     'unsigned i=1; return *(p+i)*2;}', 42),
    ('int main(void){int s=0; /* nested */ for(int i=1; i<=6; i++){'
     'for(int j=0;j<i;j++) s=s+2;} // done\n return s;}', 42),
    ('int main(void){int a=8;int b=9;if(a) if(!b) return 1;else return 42;return 3;}', 42),
    ('int main(void){int a=0;while(a!=42){a++; if(a==42) return a;}return 1;}', 42),
    ('int main(void){int a=42; {int x=2; a=a+x;} {int x=2; a=a-x;} return a;}', 42),
    ('int main(void){int a[60]={42};int *p=a; return p[0];}', 42),
    ('int main(void){int a=0;for(a=9;a>0;a--) {if(a<4)return a;}return 2;}', 3),
    ('int main(void){if(0) return 1; else return 42;}', 42),
    ('int main(void){int x=2; return 3*x<7==1 && 0 || !0;}', 1),
    ('int main(void){if(0){' +
     ''.join('{int a[60]={42};}' for _ in range(12))+'}return 42;}', 42),
]
# Each relational operator must respect the usual signed/unsigned conversions.
for kind in ['int', 'unsigned']:
    for op in ['==', '!=', '<', '>=', '>', '<=']:
        for n in [0, 1, 2]:
            left = n-1 if kind == 'int' else (n-1) % (1 << 32)
            expected = {'==': left == 0, '!=': left != 0, '<': left < 0,
                        '>=': left >= 0, '>': left > 0, '<=': left <= 0}[op]
            cases.append((f'int main(void){{{kind} x={n};x--;return x{op}0;}}', int(expected)))

targets = ['x86_64']
if os.environ.get('NIRON_CROSS_TESTS') == '1':
    targets += ['aarch64', 'riscv64']
with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)/'app'
    for arch in targets:
        runner = [] if arch == 'x86_64' else ['qemu-'+arch]
        for src, expected in cases:
            app.write_bytes(compile_source(src, '--target', arch+'-linux'))
            app.chmod(0o700)
            actual = sp.run([*runner, app], timeout=5).returncode
            if actual != expected:
                raise SystemExit(f'{arch}: expected {expected}, got {actual} for {src}')
        print(arch, len(cases), 'control flow and memory checks passed')

for bad in [
    'int *p=1;', 'int a[0]={1};', 'int a[1]={1,2};', 'int x=0; x[0]=1;',
    'int x=0; *x=7;', 'int a[2]={1};a=a;', 'int x=1;unsigned *p=&x;',
    'int x=1;int *p=&x;int y=p;', 'int x=1;int *p=&x;*p=p;',
    'int a[2]={a[0]};', 'int a=0; int *p=&a; if(p) a++;',
    '{int x=1;}x++;', 'for(int j=0;j<1;j++){}j++;', 'if(1) int x=1;',
    'while(){}', 'if(1){', 'else return 1;', '/* unfinished', 'return 1;',
]:
    compile_source('int main(void){'+bad+'return 0;}', status=2)
for bad in ['int main(void){if(1)return 1;}',
            'int f(int *p){return *p;}int main(void){return f(1);}',
            'int main(void){int a=2;return &a;}']:
    compile_source(bad, status=2)
compile_source('int main(void){'+'{'*32+'}'*32+'return 0;}')
compile_source('int main(void){ // trailing '+chr(92)+'\nreturn 1;}', status=2)
for bad in ['int a[65]={1};', 'int a[63]={0};int *p=a;',
            '{'*33+'}'*33]:
    compile_source('int main(void){'+bad+'return 0;}', status=3)
print('Invalid type, scope, syntax and frame cases rejected before output')
