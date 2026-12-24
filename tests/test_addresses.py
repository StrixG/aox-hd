# Every game address in src\\ goes through at() and has a pair in the table of each supported build.
import glob, os, re
import match_exe, mkexe
from paths import GAMES, ROOT

def run():
    for f in glob.glob(os.path.join(ROOT, 'src', '*.cpp')) + glob.glob(os.path.join(ROOT, 'src', '*.h')):
        for n, line in enumerate(open(f, encoding='utf-8'), 1):
            for m in re.finditer(r'(\bat\()?\b0x([0-9a-f]{6,7})\b', line.split('//')[0]):
                assert m.group(1) or not 0x401000 <= int(m.group(2), 16) < 0x10f5000, '%s:%d: address without at(): %s' % (f, n, m.group())
    need = match_exe.used()
    for g in GAMES[1:]:
        table = mkexe.addresses(g); miss = [hex(a) for a in need if a not in table]
        assert not miss, 'run tools/match_exe.py %s, no address for %s' % (g['id'], miss)
        assert list(table) == sorted(table), 'at() needs a sorted table'
    print('test: %d addresses, %d builds OK' % (len(need), len(GAMES)))
