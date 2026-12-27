"""Generate bounded unsigned computations and compare exit codes with host C."""
import os
from pathlib import Path
import random
import subprocess as sp
import sys
import tempfile


def programs():
    rng = random.Random(437)
    for _ in range(32):
        values = ','.join(str(rng.randrange(256)) for _ in range(8))
        op = rng.choice(['<', '<=', '==', '!=', '>', '>='])
        a, b = rng.sample(['+', '*', '-'], 2)
        factor = rng.randrange(2, 256)
        pivot = rng.randrange(256)
        yield f"""
        unsigned update(unsigned *p, unsigned x) {{
            if (*p {op} {pivot}) *p = (*p {a} x) * {factor};
            else *p = x {b} *p;
            return *p;
        }}
        int main(void) {{
            unsigned data[8] = {{{values}}};
            unsigned x = {factor};
            for (int i=0; i<8; i++) {{
                x = update(&data[i], x);
            }}
            int j = 8;
            while (j > 0) {{
                j--;
                x = x + data[j] * {factor};
            }}
            if (x > data[0]) x = x + 1;
            return x;
        }}
        """.encode()


def run(argv):
    result = sp.run(argv, timeout=5).returncode
    if result < 0:
        raise SystemExit(f'{argv} terminated by signal {-result}')
    return result


with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)/'app'
    ref = Path(tmp)/'reference'
    targets = ['x86_64']
    if os.environ.get('NIRON_CROSS_TESTS') == '1':
        targets += ['aarch64', 'riscv64']
    for count, source in enumerate(programs(), 1):
        outcomes = {}
        for cc in sys.argv[2:] or ['gcc']:
            sp.run([cc, '-O2', '-std=c99', '-x', 'c', '-', '-o', ref],
                   input=source, check=True, timeout=15)
            outcomes[cc] = run([ref])
        for arch in targets:
            app.write_bytes(sp.check_output([sys.argv[1], '--target', arch+'-linux'],
                                            input=source, timeout=5))
            app.chmod(0o700)
            outcomes[arch] = run([app] if arch == 'x86_64' else ['qemu-'+arch, app])
        if len(set(outcomes.values())) > 1:
            raise SystemExit(f'{count}: {outcomes}\n{source.decode()}')
    print(count, 'generated programs agree across', ', '.join(outcomes))
