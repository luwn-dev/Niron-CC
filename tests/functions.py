"""Cross-target runtime checks. Only the test driver uses host tools."""
import os
from pathlib import Path
import subprocess as sp
import sys
import tempfile


def compile_source(source, *opts, status=0):
    p = sp.run([sys.argv[1], *opts], input=source.encode(), capture_output=True, timeout=5)
    if p.returncode != status or (status and p.stdout):
        raise SystemExit(f'{opts}: expected {status}, got {p.returncode} for {source[:80]}')
    return p.stdout


cases = [
    (Path('tests/probe.c').read_text(), 42),
    ('int f(void){return 21;} int main(void){return f()+f();}', 42),
    ('int sub(int a,int b){return a-b;} int main(void){int x=sub(3,10);return x*6;}', 214),
    ('unsigned wrap(unsigned x){return x-3;} int main(void){return wrap(1)*wrap(2);}', 2),
    ('int mix(int a,int b,int c,int d){return a+b*2+c*3+d*4;}'
     'int main(void){unsigned int x=mix(1,2,3,4);int z=x+mix(4,3,2,1);'
     'return z-mix(1,mix(1,0,0,0),1,1)*2;}', 30),
    ('int sum(int a,int b){return a+b;} int main(void){'
     + ''.join(f'int n{i}={i};' for i in range(32))
     + 'return sum(n31,n11);}', 42),
]
targets = ['x86_64']
if os.environ.get('NIRON_CROSS_TESTS') == '1':
    targets += ['aarch64', 'riscv64']
with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)/'app'
    for arch in targets:
        runner = [] if arch == 'x86_64' else ['qemu-'+arch]
        for src, expected in cases:
            raw = compile_source(src, '--target', arch+'-linux')
            if len(raw) <= 132 or compile_source(src, '--target', arch+'-linux') != raw:
                raise SystemExit('expected deterministic function code')
            app.write_bytes(raw)
            app.chmod(0o700)
            actual = sp.run([*runner, app], timeout=5).returncode
            if actual != expected:
                raise SystemExit(f'{arch}: expected {expected}, got {actual} for {src}')
        print(arch, len(cases), 'function programs passed')

for bad in [
    'int main(int x){return x;}', 'unsigned main(void){return 0;}',
    'int main(void){int x=x+1;return x;}', 'int main(void){int x=1;int x=2;return x;}',
    'int main(void){int x;return 0;}', 'int main(void){return main();}',
    'int f(int x,int x){return x;} int main(void){return 1;}',
    'int main(void){return g();} int g(void){return 1;}',
    'int f(void); int main(void){return f();}', 'int main(void){int for=4;return for;}',
    'int f(int a,int b,int c,int d,int e){return e;} int main(void){return 1;}',
    'int f(void){return 0;} int f(void){return 1;} int main(void){return f();}',
    *['int f(int a){return a;} int main(void){return '+x+';}' for x in
      ['f()', 'f(1,2)', 'f', 'a', 'f(1)+', 'f(1)/2', 'f('*33+'1'+')'*33]],
]:
    compile_source(bad, status=2)
compile_source('int main(void){' + ''.join(f'int x{i}=0;' for i in range(33))
               + 'return 0;}', status=3)
compile_source(''.join(f'int f{i}(void);' for i in range(65)), '-c', status=3)
compile_source('int main(void){return '+'1+('*32+'1*1'+')'*32+';}', status=0)
compile_source('int main(void){' + ''.join(f'int x{i}=0;' for i in range(32))
               + 'return '+'1+('*32+'1*1'+')'*32+';}', status=3)
print('Signature, scope, nesting and resource checks passed')
