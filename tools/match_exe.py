# Finds the addresses of one Exigo.exe build in another: functions are compared as instructions with the addresses masked, equal ones
# tell where the addresses they use went, those lead to further functions.
#   python tools\match_exe.py <id> <va>...    where the addresses of the Russian exe are in the build <id> (see GAMES in paths.py)
#   python tools\match_exe.py <id>            write src\addresses_<id>.inc: every at(0x...) of src\ and mkexe.py; run it after adding one
import bisect, collections, difflib, glob, os, pickle, re, sys, hashlib
import capstone, pefile
from paths import BUILD, GAMES, ROOT, game_exe
B = 0x400000
# not found automatically: functions whose twins look the same or that are called only through tables, checked by hand
FUNCS = dict(en14={0x43f540: 0x44f450, 0x52f2c0: 0x53f480, 0x564460: 0x59a3b0, 0x78ab90: 0x7bded0, 0x493750: 0x4a3460})
# from, to, new place of the start: cvar names of the Options window; the loop of its 0x488eb0, which is not seen as a function
DATA = dict(en14=[(0xa70b20, 0xa70bc0, 0xadbed8), (0x488ecb, 0x488f4f, 0x498bdb)])
ADDR = re.compile(r'0x[0-9a-f]{6,8}')

class Exe:
    def __init__(s, path):
        pe = pefile.PE(path, fast_load=True); s.img = bytes(pe.get_memory_mapped_image()); s.end = B + pe.OPTIONAL_HEADER.SizeOfImage
        s.code_end = max(B + x.VirtualAddress + x.Misc_VirtualSize for x in pe.sections if x.VirtualAddress == 0x1000)
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32); md.skipdata = True
        s.ins = list(md.disasm_lite(s.img[0x1000:s.code_end-B], B + 0x1000))
        s.at = [i[0] for i in s.ins]; pos = set(s.at); starts = {s.at[0]}; pad = False
        for a, n, m, o in s.ins:
            if m == 'call' and o.startswith('0x') and int(o, 16) in pos: starts.add(int(o, 16))
            if pad and m not in ('int3', 'nop') and a % 16 == 0: starts.add(a)
            pad = m in ('int3', 'nop')
        s.starts = sorted(starts); s.fn = {}
        for k, a in enumerate(s.starts):
            e = s.starts[k+1] if k+1 < len(s.starts) else s.code_end
            i, j = bisect.bisect_left(s.at, a), bisect.bisect_left(s.at, e)
            while j > i and s.ins[j-1][2] in ('int3', 'nop'): j -= 1
            s.fn[a] = (i, j)
    def norm(s, a):
        # [(text with masked addresses, [addresses])] of the function
        i, j = s.fn[a]; e = s.ins[j-1][0] if j > i else a; out = []
        for va, n, m, o in s.ins[i:j]:
            refs = []
            def f(x):
                v = int(x.group(), 16)
                if a <= v <= e and m[0] == 'j': return '+j'                    # inside the function
                if B + 0x1000 <= v < s.end: refs.append(v); return 'A'
                return x.group()
            out.append((m + ' ' + ADDR.sub(f, o), refs))
        return out
    def func(s, va): return s.starts[bisect.bisect_right(s.starts, va) - 1]

def match(old, new, seeds):
    N = {id(x): {a: x.norm(a) for a in x.starts} for x in (old, new)}; O, W = N[id(old)], N[id(new)]
    def index(t):
        d = collections.defaultdict(list)
        for a, f in t.items():
            if len(f) >= 6: d[hash(tuple(x[0] for x in f))].append(a)
        return d
    io, iw = index(O), index(W)
    fmap = {v[0]: iw[h][0] for h, v in io.items() if len(v) == 1 and len(iw.get(h, ())) == 1}
    fmap.update(seeds)
    votes = collections.defaultdict(collections.Counter); ratio = {}; todo = list(fmap.items())
    while todo:
        nxt = set()
        for a, b in todo:
            fa, fb = O[a], W[b]; ta, tb = [x[0] for x in fa], [x[0] for x in fb]
            if ta == tb: blocks = [(0, 0, len(ta))]; ratio[a] = 1
            else:
                sm = difflib.SequenceMatcher(None, ta, tb, False); blocks = sm.get_matching_blocks(); ratio[a] = sm.ratio()
                if ratio[a] < .6: continue
            for x, y, n in blocks:
                if n < 3 and ratio[a] < 1: continue
                for k in range(n):
                    for ra, rb in zip(fa[x+k][1], fb[y+k][1]):
                        votes[ra][rb] += 1
                        if ra in O and rb in W: nxt.add(ra)
        todo = []
        for ra in nxt:
            rb = votes[ra].most_common(1)[0][0]
            if ra not in fmap and rb in W: fmap[ra] = rb; todo.append((ra, rb))
    return fmap, votes, ratio

def load(gid):
    p, q = (game_exe(g) for g in (GAMES[0], next(g for g in GAMES if g['id'] == gid)))
    key = hashlib.sha1(open(p, 'rb').read() + open(q, 'rb').read() + open(__file__, 'rb').read()).hexdigest()[:12]
    c = os.path.join(BUILD, 'obj', 'match_%s.pkl' % key)
    if os.path.exists(c): return pickle.load(open(c, 'rb'))
    old, new = Exe(p), Exe(q); r = (old, new, *match(old, new, FUNCS[gid]))
    os.makedirs(os.path.dirname(c), exist_ok=True); pickle.dump(r, open(c, 'wb')); return r

def find(r, va, gid):
    # -> (new address or None, how sure: text)
    for a, b, n in DATA[gid]:
        if a <= va < b: return va - a + n, 'data by hand'
    old, new, fmap, votes, ratio = r
    if va in votes and not (va in old.fn and va in fmap):
        t = votes[va].most_common(2); return t[0][0], 'data %d votes%s' % (t[0][1], ', next %x %d' % t[1] if len(t) > 1 else '')
    if va < old.code_end:
        a = old.func(va); b = fmap.get(a)
        if b is None: return None, 'function %x not matched' % a
        q = 'function %x -> %x, same %.3f' % (a, b, ratio.get(a, 0))
        if va == a: return b, q
        i, j = old.fn[a]; k = bisect.bisect_left(old.at, va)
        inner = 0
        if old.at[k] != va: k -= 1; inner = va - old.at[k]                      # an operand
        ta, tb = [x[0] for x in old.norm(a)], [x[0] for x in new.norm(b)]
        for x, y, n in difflib.SequenceMatcher(None, ta, tb, False).get_matching_blocks():
            if x <= k - i < x + n:
                w = new.fn[b][0] + y + k - i - x
                if new.ins[w][1] == old.ins[k][1]: return new.at[w] + inner, q
        return None, q + ', the instruction differs'
    return None, 'no references'

def used():
    # every address the sources need
    files = [f for e in ('*.cpp', '*.h') for f in glob.glob(os.path.join(ROOT, 'src', e))] + [os.path.join(ROOT, 'tools', 'mkexe.py')]
    return sorted({int(x, 16) for f in files for x in re.findall(r'\bat\((0x[0-9a-f]+)\)', open(f, encoding='utf-8').read())})

if __name__ == '__main__':
    import pefile
    if len(sys.argv) < 2 or sys.argv[1] not in FUNCS: sys.exit(open(__file__, encoding='utf-8').read().split('\nimport')[0])
    gid = sys.argv[1]; r = load(gid); vas = [int(x, 16) for x in sys.argv[2:]]
    if vas:
        for va in vas: n, how = find(r, va, gid); print('%x -> %s   %s' % (va, n and '%x' % n, how))
        sys.exit()
    found = {va: find(r, va, gid) for va in used()}; bad = {hex(va): h for va, (n, h) in found.items() if not n}
    if bad: sys.exit('not found, add them to FUNCS or DATA: %s' % bad)
    pe = pefile.PE(game_exe(next(g for g in GAMES if g['id'] == gid)), fast_load=True); U = gid.upper()
    out = ['// Generated by tools\\match_exe.py %s: address in the Russian exe, address in this one.' % gid,
           '#define %s_STAMP 0x%08x' % (U, pe.FILE_HEADER.TimeDateStamp), '#define %s_ENTRY 0x%x' % (U, pe.OPTIONAL_HEADER.AddressOfEntryPoint)]
    out += ['{ 0x%x, 0x%x },' % (va, n) for va, (n, h) in found.items()]
    p = os.path.join(ROOT, 'src', 'addresses_%s.inc' % gid); open(p, 'w', newline='\r\n').write('\n'.join(out) + '\n')
    print('%s: %d addresses' % (p, len(found)))
