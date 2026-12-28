# The DLL's template evaluator (C) must give the same text as the generator's one (Python), incl. sizes not used for fitting.
import os, subprocess, tempfile
import make_layouts
SIZES = make_layouts.SAMPLES + [(1280, 1024), (1366, 1024), (1921, 1081), (7680, 4320)]

def run(exe, layouts):
    rels = [os.path.relpath(os.path.join(d, f), layouts) for d, _, fs in os.walk(layouts) for f in fs]
    with tempfile.TemporaryDirectory(prefix='aoxtest_') as tmp:
        for W, H in SIZES: os.makedirs(os.path.join(tmp, '%dx%d' % (W, H)))
        r = subprocess.run([exe, layouts, tmp] + ['%dx%d' % s for s in SIZES], input='\n'.join(rels), text=True, capture_output=True)
        assert r.returncode == 0, r.stdout + r.stderr
        res = open(os.path.join(tmp, 'res.txt'), encoding='utf-8').read()
        scales = open(os.path.join(tmp, 'scales.txt'), encoding='utf-8').read()
        monitors = open(os.path.join(tmp, 'monitors.txt'), encoding='utf-8').read()
        for k, rel in enumerate(rels):
            t = open(os.path.join(layouts, rel), encoding='utf-8', newline='').read()
            for W, H in SIZES:
                want = make_layouts.expand(t.replace('{RES}', res).replace('{SCALES}', scales).replace('{MONITORS}', monitors).replace('{LANGUAGES}', ''), W, H).encode('utf-8')
                got = open(os.path.join(tmp, '%dx%d' % (W, H), '%d.txt' % k), 'rb').read()
                assert got == want, (rel, W, H)
    print('test: %d templates x %d sizes OK' % (len(rels), len(SIZES)))
