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
    app = root/'work/probe'
    lite['stage'](root, 'probe.c', Path('tests/probe.c').read_bytes())
    with (root/'probe.c').open('rb') as src, app.open('xb') as out:
        p = run(root, ['/work/nironcc'], src, out)
        require(p.returncode == 0, 'NironCC failed')
    app.chmod(0o700)
    require(run(root, ['/work/probe']).returncode == 42, 'call failed')
    results['probe'] = lite['digest'](app)
    return results


with tempfile.TemporaryDirectory() as tmp:
    first = build(Path(tmp)/'one')
    require(first == build(Path(tmp)/'two'), 'different outputs in fresh roots')
    for key in ['nironcc', 'example', 'probe']:
        print(key, first[key])
    print('Two empty roots agree through NironCC and the function probe (42)')
