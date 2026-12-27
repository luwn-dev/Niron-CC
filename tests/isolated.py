"""Add a runtime call test to both fresh roots built by the pinned Lite fixture."""
from pathlib import Path
import runpy
import sys
import tempfile

sys.argv = ['lite.py', '--nironcc', 'src/nironcc.c']
lite = runpy.run_path('bootstrap/puppy/tests/lite.py')
require = lite['require']
run = lite['run']
interfaces = [l.split(':')[0].strip() for l in Path('/proc/net/dev').read_text().splitlines()[2:]]
require(interfaces == ['lo'], 'use a private network namespace')


def build(root):
    results = lite['check'](root)
    for name in ['probe', 'array']:
        app = root/'work'/name
        source = name+'.c'
        lite['stage'](root, source, (Path('tests')/source).read_bytes())
        with (root/source).open('rb') as src, app.open('xb') as out:
            p = run(root, ['/work/nironcc'], src, out)
            require(p.returncode == 0, 'NironCC failed on '+source)
        app.chmod(0o700)
        require(run(root, ['/work/'+name]).returncode == 42, name+' failed')
        results[name] = lite['digest'](app)
    return results


with tempfile.TemporaryDirectory() as tmp:
    first = build(Path(tmp)/'one')
    require(first == build(Path(tmp)/'two'), 'different outputs in fresh roots')
    for key in ['nironcc', 'example', 'probe', 'array']:
        print(key, first[key])
    print('Two empty roots agree through NironCC and function and array probes (42)')
