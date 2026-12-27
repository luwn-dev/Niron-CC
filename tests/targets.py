"""Run every exit value for each target, including emulated Linux targets."""
from pathlib import Path
import subprocess as sp
import sys
import tempfile

def compile_for(target, src):
    return sp.check_output([sys.argv[1], '--target',target], input=src, timeout=5)

with tempfile.TemporaryDirectory() as tmp:
    app = Path(tmp)/'app'
    for arch, machine in [('x86_64',62), ('aarch64',183), ('riscv64',243)]:
        target = arch+'-linux'
        runner = [] if arch == 'x86_64' else ['qemu-'+arch]
        for i in range(256):
            data = f'int main(void){{return ({i//16}*16)+{i%16};}}'.encode()
            raw = compile_for(target,data)
            if len(raw)!=132 or raw[18:20]!=machine.to_bytes(2,'little'):
                raise SystemExit(f'ELF header: {target}')
            if raw != compile_for(target,f'int main(void){{return {i};}}'.encode()):
                raise SystemExit(f'unstable output: {target} {i}')
            app.write_bytes(raw)
            app.chmod(0o700)
            status = sp.run([*runner,app],timeout=5).returncode
            if status!=i:
                raise SystemExit(f'{target}: expected {i}, got {status}')
        print(target,runner or 'native', '256 exit codes passed',flush=True)
