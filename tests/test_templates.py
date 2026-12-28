# The DLL's template evaluator (C) must give the same text as the generator's one (Python), incl. sizes not used for fitting.
import os, subprocess, tempfile
import make_layouts
SIZES = make_layouts.SAMPLES + [(1280, 1024), (1366, 1024), (1921, 1081), (7680, 4320)]
LANGS = make_layouts.LABEL_IDS + [0x409, 0x411]                  # 0x411: not translated, so English; every size gets one of them
CASES = [(W, H, LANGS[i % len(LANGS)]) for i, (W, H) in enumerate(SIZES)]
assert len(SIZES) >= len(LANGS)

def run(exe, layouts):
    rels = [os.path.relpath(os.path.join(d, f), layouts) for d, _, fs in os.walk(layouts) for f in fs]
    with tempfile.TemporaryDirectory(prefix='aoxtest_') as tmp:
        for c in CASES: os.makedirs(os.path.join(tmp, '%dx%d@%x' % c))
        r = subprocess.run([exe, layouts, tmp] + ['%dx%d@%x' % c for c in CASES], input='\n'.join(rels), text=True, capture_output=True)
        assert r.returncode == 0, r.stdout + r.stderr
        res = open(os.path.join(tmp, 'res.txt'), encoding='utf-8').read()
        scales = open(os.path.join(tmp, 'scales.txt'), encoding='utf-8').read()
        monitors = open(os.path.join(tmp, 'monitors.txt'), encoding='utf-8').read()
        for k, rel in enumerate(rels):
            t = open(os.path.join(layouts, rel), encoding='utf-8', newline='').read()
            for W, H, lang in CASES:
                want = make_layouts.expand(t.replace('{RES}', res).replace('{SCALES}', scales).replace('{MONITORS}', monitors).replace('{LANGUAGES}', ''), W, H, lang).encode('utf-8')
                got = open(os.path.join(tmp, '%dx%d@%x' % (W, H, lang), '%d.txt' % k), 'rb').read()
                assert got == want, (rel, W, H, lang)
    print('test: %d templates x %d sizes OK' % (len(rels), len(SIZES)))
