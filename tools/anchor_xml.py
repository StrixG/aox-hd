# Re-anchor AoX GUI layouts to WxH using the anchoring implied by the v1 (1280x1024 -> 1920x1080) edits.
import os, re
DX1, DY1 = 640, 56            # v1 growth
RX = re.compile(r'(Name="[^"]*" ObjectRect=")([^"]*)"')
def nums(s): return [int(round(float(v))) for v in s.split()]
def mapd(d, big, new):
    if d == 0: return 0
    for frac in (1.0, 0.5, -1.0, -0.5):
        if abs(d - frac*big) <= 3: return int(round(frac*new))
    return d
def reanchor(rel, o, v, W, H):
    # walks the v1 text and rewrites every ObjectRect that v1 changed
    dx, dy = W - 1280, H - 1024                                 # our growth
    ro, rv = RX.findall(o), RX.findall(v)
    assert len(ro) == len(rv), ('object count differs', rel)
    it = iter(zip(ro, rv))
    def rep(m):
        (_, so), (_, sv) = next(it)
        a, b = nums(so), nums(sv)
        if len(a) != 4 or len(b) != 4 or a == b: return m.group(0)
        if b[0] <= 1 and b[1] <= 1 and b[2] in (1919, 1920) and b[3] in (1079, 1080, 1081):
            return m.group(1) + '%d %d %d %d"' % (b[0], b[1], W - (1920 - b[2]), H - (1080 - b[3]))
        n = [a[0] + mapd(b[0]-a[0], DX1, dx), a[1] + mapd(b[1]-a[1], DY1, dy),
             a[2] + mapd(b[2]-a[2], DX1, dx), a[3] + mapd(b[3]-a[3], DY1, dy)]
        return m.group(1) + ' '.join(map(str, n)) + '"'
    t = RX.sub(rep, v)
    # root-sized client/pickup rects
    t = t.replace('>0 0 1919 1079<', '>0 0 %d %d<' % (W-1, H-1))
    t = t.replace('>0 0 1920 1080<', '>0 0 %d %d<' % (W, H))
    t = t.replace('>0 0 1919 1080<', '>0 0 %d %d<' % (W-1, H))
    return re.sub(r'<Property Name="MaxSize">\s*2048 2048\s*<', '<Property Name="MaxSize">8192 8192<', t)

SHRINK = [r'<\?xml[^>]*\?>', r'<Property Name="Caption">[^<]*</Property>', r'<Property Name="[A-Za-z]+"></Property>']
def anchor(orig, v1, dst, W, H, skip):                          # skip: files built in another way
    for root, _, files in os.walk(v1):
        for f in files:
            p = os.path.join(root, f); rel = os.path.relpath(p, v1)
            if rel.replace(os.sep, '/') in skip: continue
            a = open(p, 'rb').read(); b = open(os.path.join(orig, rel), 'rb').read()
            t = a.decode('utf-8', 'replace')
            if a == b and 'MaxSize">' not in t: continue
            if 'CGuiObject' not in t: continue
            out = reanchor(rel, b.decode('utf-8', 'replace'), t, W, H)
            out = re.sub(r'<!--.*?-->', '', out, flags=re.S)
            out = re.sub(r'>\s+<', '><', out).strip()
            if out.encode('utf-8') == re.sub(rb'>\s+<', b'><', b).strip(): continue
            for rx in SHRINK:                                   # the result must fit the game's file buffer
                if len(out.encode('utf-8')) <= len(b): break
                out = re.sub(rx, '', out)
            data = out.encode('utf-8')
            assert len(data) <= len(b), ('too big', rel, len(data), len(b))
            q = os.path.join(dst, rel); os.makedirs(os.path.dirname(q), exist_ok=True)
            open(q, 'wb').write(data)
