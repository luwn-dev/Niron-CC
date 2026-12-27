"""Black-box checks for the initial NironCC subset."""
from pathlib import Path
import subprocess as sp
import sys
import tempfile

def compile_source(data, expected=0):
    p = sp.run([sys.argv[1]], input=data, capture_output=True, timeout=5)
    if p.returncode != expected or (expected and p.stdout):
        raise SystemExit(f'bad status/output for {data[:60]!r}: {p.returncode}')
    return p.stdout

with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp) / 'app'
    for i in range(256):
        text = f'int main(void) {{ return {i//2} + {i-i//2}; }}'.encode()
        raw = compile_source(text)
        if len(raw) != 132 or compile_source(text.ljust(4096)) != raw:
            raise SystemExit('unexpected size or unstable output')
        app.write_bytes(raw)
        app.chmod(0o700)
        if sp.run([app], timeout=5).returncode != i:
            raise SystemExit(f'wrong result for {i}')
    for bad in [b'', b'intmain(void){return 1;}', b'int main(void){return 4;}x',
                b'int main(void){return 4;}\0', b'int main(void){return 42;'] + [
                b'int main(void){return '+x+b';}' for x in
                [b'', b'01', b'255+1', b'256', b'1+', b'2++3', b'foo', b'-1', b'2*3']]:
        compile_source(bad, 2)
    compile_source(b' ' * 4097, 3)
print('256 ELF executions, boundary, deterministic output and rejection tests passed')
