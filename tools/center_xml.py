# Center unedited 1280x1024 full-screen GUI layouts on a WxH screen by shifting the root ObjectRect.
import os, re
RX = re.compile(r'(ObjectRect=")([^"]*)"')
def center(orig, dst, W, H, files):
    ox, oy = (W - 1280) // 2, (H - 1024) // 2
    for rel in files:
        b = open(os.path.join(orig, rel), 'rb').read()
        t = b.decode('utf-8')
        m = RX.search(t)
        a = [int(v) for v in m.group(2).split()]
        t = t[:m.start()] + m.group(1) + '%d %d %d %d"' % (a[0] + ox, a[1] + oy, a[2] + ox, a[3] + oy) + t[m.end():]
        t = re.sub(r'<!--.*?-->', '', t, flags=re.S)
        t = re.sub(r'>\s+<', '><', t).strip()
        data = t.encode('utf-8')
        assert len(data) <= len(b), ('too big', rel, len(data), len(b))
        q = os.path.join(dst, rel); os.makedirs(os.path.dirname(q), exist_ok=True)
        open(q, 'wb').write(data)
