# Build resolution-independent GUI layout templates (build\xmlmod\layouts\, installed as xmlmod\layouts\).
# Every coordinate that depends on the screen size is written as an expression in {...} (W, H = screen size,
# + - * / (integer floor division), max, min; {f:...} = float with 6 decimals; {RES}, {SCALES}, {MONITORS}, {LANGUAGES} = lists for Options,
# {T:...} = a label in the language of the game, src\labels.inc;
# {ALL} = the template also applies at 1280x1024). aoxhook.dll evaluates them when the game opens the file.
# How: the layouts are built for many sample resolutions with the transformations below, then every number
# that differs between the samples is fitted as c + kx*(W-1280)/2 + ky*(H-1024)/2 and checked on all samples.
import os, re, shutil, tempfile
from anchor_xml import anchor
from center_xml import center
from paths import ROOT, VERSION_LABEL
ORIG, V1 = os.path.join(ROOT, 'layouts', 'orig'), os.path.join(ROOT, 'layouts', 'v1')
ORIG_EN = os.path.join(ROOT, 'layouts', 'orig_en')              # files of the English game that differ from orig

# sample resolutions for fitting (even sizes; several aspect ratios so that nothing fits by coincidence)
SAMPLES = [(1920, 1080), (2560, 1440), (3440, 1440), (3840, 2160), (1600, 1200), (2560, 1600), (1680, 1050),
           (2048, 1536), (5120, 2880), (2560, 1080), (5120, 1440),
           (3840, 1600), (5120, 2160), (7680, 2160)]
CUR = [1280, 1024]                                              # resolution being built (for the size checks)
SKIPINTRO = ('<CGuiObject Class="CGuiCheckBox" Name="ui_SkipIntro" ObjectRect="21 368 621 398">'
             '<Property Name="Text">{T:Skip Intro Movies}</Property>'
             '<Property Name="Icon">Gui\\Controls\\check-right-on.gtex</Property>'
             '<Property Name="Font">GameFontNormal</Property><Property Name="FontColor">e6c054</Property>'
             '<Property Name="Checked">yes</Property></CGuiObject>')
TALLER = [('OptionsWindow', '107 74 951 627', '107 74 951 667'), ('GameTab', '12 49 833 467', '12 49 833 507'),
          ('winsubdiv', '-3 445 833 477', '-3 485 833 517'), ('OK', '33 479 213 527', '33 519 213 567'),
          ('Cancel', '612 479 792 527', '612 519 792 567'), ('ApplyBtn', '226 479 406 527', '226 519 406 567'),
          ('Reset', '325 479 505 527', '325 519 505 567')]
TALLER_PROPS = [('OptionsWindow', 'ClientRect', '7 6 838 546', '7 6 838 586'), ('OptionsWindow', 'PickupRect', '0 0 844 553', '0 0 844 593'),
                ('GameTab', 'PickupRect', '0 0 821 418', '0 0 821 458')]
# gfx_AntiAliasing combo (cvar registered by aoxhook.dll; item index = value) under Texture Detail on the Video tab
ANTIALIAS = ('<CGuiObject Class="CGuiLabel" Name="AntiAliasingTag" ObjectRect="354 362 598 398"><Property Name="ClientRect">0 0 238 36</Property>'
             '<Property Name="Text">{T:Anti-Aliasing:}</Property><Property Name="Align">MidRight</Property><Property Name="Font">GameFontNormal</Property>'
             '<Property Name="FontColor">e6c054</Property></CGuiObject>'
             '<CGuiObject Class="CGuiComboBox" Name="gfx_AntiAliasing" ObjectRect="610 362 788 398"><Property Name="Background">Gui\\Frame\\win_main_008.gtex</Property>'
             '<Property Name="TextureFrame">Gui\\Frame\\Win_tex_000.gtex</Property><Property Name="ClientRect">7 7 171 29</Property>'
             '<Property Name="Items">{T:Off}&#10;MSAA 2x&#10;MSAA 4x&#10;MSAA 8x</Property><Property Name="FontColor">fefefe</Property>'
             '<Property Name="HighlightedFontColor">fffffff</Property><Property Name="Font">GameFontNormal</Property></CGuiObject>')
# gfx_Interpolation checkbox (cvar registered by aoxhook.dll) under Draw Portraits on the Video tab (VIDEO_ROWS moves that one row down)
INTERPOLATION = ('<CGuiObject Class="CGuiCheckBox" Name="gfx_Interpolation" ObjectRect="13 259 363 287">'
                 '<Property Name="Text">{T:Smooth Motion}</Property>'
                 '<Property Name="Icon">Gui\\Controls\\check-right-on.gtex</Property>'
                 '<Property Name="Font">GameFontNormal</Property><Property Name="FontColor">e6c054</Property>'
                 '<Property Name="Checked">yes</Property></CGuiObject>')
# gfx_Borderless checkbox under it
BORDERLESS = INTERPOLATION.replace('gfx_Interpolation', 'gfx_Borderless').replace('13 259 363 287', '13 299 363 327') \
    .replace('{T:Smooth Motion}', '{T:Borderless Window}').replace('<Property Name="Checked">yes</Property>', '')
# cam_MoveSway checkbox right under Camera Idle Move
MOVESWAY = INTERPOLATION.replace('gfx_Interpolation', 'cam_MoveSway').replace('13 259 363 287', '13 139 363 167') \
    .replace('{T:Smooth Motion}', '{T:Camera Sway When Moving}')
# ui_Scale combo; {SCALES} = the steps possible at the current resolution (scaleList in src\resolution.cpp)
SCALE = ANTIALIAS.replace('AntiAliasingTag', 'ScaleTag').replace('gfx_AntiAliasing', 'ui_Scale').replace('{T:Anti-Aliasing:}', '{T:Interface Scale:}') \
    .replace('{T:Off}&#10;MSAA 2x&#10;MSAA 4x&#10;MSAA 8x', '{SCALES}').replace(' 362 ', ' 259 ').replace(' 398"', ' 295"')
# gfx_Monitor combo under Borderless Window; {MONITORS} = monitorList in src\monitor.cpp
MONITOR = SCALE.replace('ScaleTag', 'MonitorTag').replace('ui_Scale', 'gfx_Monitor').replace('{T:Interface Scale:}', '{T:Monitor:}').replace('{SCALES}', '{MONITORS}') \
    .replace('354 259 598 295', '13 339 163 375').replace('610 259 788 295', '175 339 353 375').replace('0 0 238 36', '0 0 150 36')
# ui_Language combo in the first row of the Game tab, right of the shortened Detailed Tooltips; {LANGUAGES} = languageList in src\language.cpp
LANGUAGE = SCALE.replace('ScaleTag', 'LanguageTag').replace('ui_Scale', 'ui_Language').replace('{T:Interface Scale:}', '{T:Language (Restart Required):}').replace('{SCALES}', '{T:As Installed}{LANGUAGES}') \
    .replace('354 259 598 295', '284 9 598 45').replace('610 259 788 295', '610 9 788 45').replace('0 0 238 36', '0 0 308 36')
TOOLTIP_ROW = ('Name="ui_DetailedTooltip" ObjectRect="21 9 621 39"', 'Name="ui_DetailedTooltip" ObjectRect="21 9 281 39"')
GAME_WIDER = ('GameTab', 'ClientRect', '3 23 718 506', '3 23 803 506')      # it would cut the combo off
# left column of the Video tab: two rows go down to make room for cam_MoveSway; right column: a row every 50 px instead of 60, so that the scale fits between resolution and textures
VIDEO_ROWS = [('gfx_DrawAirEntityGroundPos', '13 139 363 167', 179), ('ui_UnitPortraitOn', '13 179 363 207', 219),
              ('gfx_AnimationQuality', '610 59 786 95', 59), ('Animation_Quality', '354 60 598 96', 60), ('gfx_ShadowLevel', '610 119 786 155', 109),
              ('Label4', '354 120 598 156', 110), ('gfx_FogShaderDetail', '610 179 786 215', 159), ('Label3', '354 180 598 216', 160),
              ('ui_Resolution', '610 239 788 275', 209), ('Resolution:', '354 240 598 276', 210), ('TextureDetailTag', '354 302 598 338', 310),
              ('gfx_TextureDetail', '610 302 788 338', 309), ('AntiAliasingTag', '354 362 598 398', 360), ('gfx_AntiAliasing', '610 362 788 398', 359)]
# the Video tab grows by the same 40 px as the window so the extra row fits
VIDEO_TALLER = ('VideoTab', '20 59 826 438', '20 59 826 478')
VIDEO_TALLER_PROPS = [('VideoTab', 'ClientRect', '3 3 803 376', '3 3 803 416'), ('VideoTab', 'PickupRect', '0 0 806 379', '0 0 806 419')]

# game version in the bottom left corner of the screen; the game's own label sits inside the centred menu window and
# is emptied above 1280 (src\version_label.cpp, same text)
VERSION = ('<CGuiObject Class="CGuiLabel" Name="HDVersion" ObjectRect="10 %d +300 +200"><Property Name="Text">' + VERSION_LABEL + '</Property>'
           '<Property Name="Align">BottomLeft</Property><Property Name="Font">GameFontNormal</Property>'
           '<Property Name="FontColor">d0b040</Property></CGuiObject>')

# ---- template expressions (same semantics as evalTemplate in src\layout_template.cpp) ----
PH = re.compile(r'\{([^{}]*)\}')
# the longest list (whole gRes of src\resolution.cpp + a desktop mode), only for size checks
RES_SAMPLE = '&#10;'.join('''1280x1024 1600x1200 1680x1050 1920x1080 1920x1200 1920x1440 2048x1152 2560x1080 2560x1440 2560x1600 2880x1800
3200x1800 3440x1440 3840x1080 3840x1600 3840x2160 5120x1440 5120x2160 5120x2880 7680x2160 7680x4320 8192x4608'''.split())
SCALE_SAMPLE = '&#10;'.join('%d%%' % p for p in (100, 125, 150, 175, 200, 250, 300))      # the longest list
MONITOR_SAMPLE = '&#10;'.join('%d: 3840x2160' % i for i in range(1, 10))
LANGUAGE_SAMPLE = ''.join('&#10;' + s for s in 'English German French Spanish Italian Polish Czech Hungarian Russian'.split() + ['Chinese (Traditional)', 'Chinese (Simplified)'])
LISTS = dict(LANGUAGES=LANGUAGE_SAMPLE, ALL='', RES=RES_SAMPLE, SCALES=SCALE_SAMPLE, MONITORS=MONITOR_SAMPLE)
# labels of the mod's options: English text -> its translations, in the order of LABEL_IDS (kLabelIds in src\labels.cpp)
LABEL_IDS = [0x407, 0x40c, 0xc0a, 0x410, 0x415, 0x405, 0x40e, 0x419, 0x404, 0x804]
LABELS = {}
for row in re.findall(r'^\{ (.*?) \} \},', open(os.path.join(ROOT, 'src', 'labels.inc'), encoding='utf-8').read(), re.M | re.S):
    row = re.findall(r'"([^"]*)"', row); LABELS[row[0]] = row[1:]
    assert len(row) == len(LABEL_IDS) + 1 and all(row) and not re.search('[&<{\\\\]', ''.join(row)), row
def label(s, lang):                             # lang: a Windows id, None = the longest one, for the size checks
    if lang is None: return max([s] + LABELS[s], key=lambda x: len(x.encode('utf-8')))
    return LABELS[s][LABEL_IDS.index(lang)] if lang in LABEL_IDS else s
def ev(e, W, H):
    if e.startswith('f:'): return '%.6f' % eval(e[2:], {'__builtins__': {}}, {'W': float(W), 'H': float(H), 'max': max, 'min': min})
    return str(eval(e.replace('/', '//'), {'__builtins__': {}}, {'W': W, 'H': H, 'max': max, 'min': min}))
def expand(t, W, H, lang=None):
    def value(m):
        e = m.group(1)
        return LISTS[e] if e in LISTS else label(e[2:], lang) if e.startswith('T:') else ev(e, W, H)
    return PH.sub(value, t)

CENTER = '''Gui/MainMenu1280.xml Gui/SinglePlayerMenu1280.xml Gui/CampaignMenu1280.xml
Gui/Campaign1StageMenu.xml Gui/Campaign2StageMenu.xml Gui/Campaign3StageMenu.xml Gui/CreditsMenu1280.xml
Gui/DemoMapsMenu1280.xml Gui/EndGameMenu1280.xml Gui/Statistics/EndGameMenu1280.xml Gui/LanCreateGameMenu1280.xml
Gui/LanMenu1280.xml Gui/LanStagingRoomMenu1280.xml Gui/MultiplayerMenu1280.xml Gui/SinglePlayerCreateGameMenu1280.xml
Gui/inet/InternetCreateGameWnd.xml Gui/inet/InternetStagingRoomWnd.xml Gui/Legal/LegalScreen_rus.xml
Gui/Legal/LegalScreen_eng.xml Gui/Legal/LegalScreen_eur.xml Gui/Legal/LegalScreen_ger.xml Gui/Legal/LegalScreen_cht.xml'''.split()

DESKTOPS = ['Gui/MainDesktop1280.xml', 'Gui/LanDesktop1280.xml', 'Gui/CreditsDesktop1280.xml',
            'Gui/Campaign1Desktop1280.xml', 'Gui/Campaign2Desktop1280.xml', 'Gui/Campaign3Desktop1280.xml']

def put(dst, rel, text):
    orig = open(os.path.join(ORIG, rel), 'rb').read()
    text = re.sub(r'<!--.*?-->', '', text, flags=re.S)
    text = re.sub(r'>\s+<', '><', text).strip()
    data = text.encode('utf-8')
    n = len(expand(text, *CUR).encode('utf-8'))
    assert n <= len(orig), (rel, n, len(orig))
    p = os.path.join(dst, rel); os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, 'wb').write(data)

def desktop(dst, rel, W, H):
    # full-screen desktop with 3D background: every full-screen rect -> WxH
    t = open(os.path.join(ORIG, rel), 'rb').read().decode('utf-8')
    def full(m):
        v = [int(x) for x in m.group(2).split()]
        if len(v) == 4 and v[0] <= 2 and v[1] <= 2 and v[2] >= 1270 and v[3] >= 1000:
            return m.group(1) + '%d %d %d %d' % (v[0], v[1], W - (1280 - v[2]), H - (1024 - v[3])) + m.group(3)
        if len(v) == 4 and v[0] == 2 and v[1] == 2 and v[2] == 1280:  # title-bar pickup
            return m.group(1) + '2 2 %d %d' % (W, v[3]) + m.group(3)
        return m.group(0)
    t = re.sub(r'(ObjectRect=")([^"]*)(")', full, t)
    t = re.sub(r'(Rect">)\s*([-0-9 ]+?)\s*(<)', full, t)
    t = re.sub(r'(MaxSize">)\s*2048 2048\s*(<)', r'\g<1>8192 8192\2', t)
    asp = '{f:W/H*0.84375}' if 'MainDesktop' in rel else '{f:W/H}'  # 0.84375 = v1 framing of the main-menu scene
    t = re.sub(r'(Aspect">)[^<]*(<)', lambda m: m.group(1) + asp + m.group(2), t)
    if 'MainDesktop' in rel or 'LanDesktop' in rel: t = version(t, H)
    put(dst, rel, t)

def version(t, H):
    # the text must not grow, so properties without effect make room for the label
    # AppVersion: the game looks it up and hides it, its text is always empty
    t = re.sub(r'(Name="AppVersion" ObjectRect="[^"]*">).*?(</CGuiObject>)', r'\1\2', t)
    root, sep, view = t.partition('<Children>')
    root = re.sub(r'<Property Name="(Background|FrameSize|MinSize)">[^<]*</Property>', '', root)   # covered by the 3D view
    view = re.sub(r'<Property Name="(Caption|MinSize|Sizeable|Moveable)">[^<]*</Property>', '', view)
    i = view.rindex('</Children>')
    return root + sep + view[:i] + VERSION % (H - 206) + view[i:]

LOADSCREENS = ['Gui/Load/LoadScreen_campaign.xml', 'Gui/Load/LoadScreen_tutorial.xml',
               'Gui/Load/LoadScreen_multiplayer_beast.xml', 'Gui/Load/LoadScreen_multiplayer_fallen.xml',
               'Gui/Load/LoadScreen_multiplayer_human.xml', 'Gui/Load/LoadScreen_multiplayer_random.xml']

def loadscreen(dst, rel, W, H):
    # full-screen loading screen: picture (1280x736 art) covers the whole screen keeping its aspect
    # (edges cropped), top bar/title stay on top, progress + description sit on a dark band at the bottom
    t = open(os.path.join(ORIG, rel), 'rb').read().decode('utf-8')
    cx, dy = (W - 1280) // 2, H - 1024
    # cover scaling s = max(W/1280, H/736), as expressions (not linear in W, H)
    iw, ih = 'max(W,(H*1280+368)/736)', 'max(H,(W*736+640)/1280)'
    ix, iy = '(W-%s)/2' % iw, '(H-%s)/2' % ih
    R = lambda *v: ' '.join(('{%s}' % x) if isinstance(x, str) else str(x) for x in v)
    rects = {
        'Load_mapdescription': R(110 + cx, 837 + dy, 1190 + cx, 1007 + dy),
        'Load_Mapplaceholder': R(ix, iy, ix + '+' + iw, iy + '+' + ih),
        'Load_border down': R(1, 798 + dy, W - 1, 813 + dy),
        'Load_border_up2': R(1, 48, W, 63),
        'Load_border_up': R(0, 0, W, 6),
        'Load_border_down2': R(0, H - 8, W, H),
        'LoadProgress': R(305 + cx, 789 + dy, 976 + cx, 825 + dy),
        'LoadTitlebg': R(321 + cx, 38, 953 + cx, 74),
        'Load_Titlelabel': R(305 + cx, 32, 976 + cx, 79),
    }
    root = re.search(r'<CGuiObject Class="CGuiWindow" Name="[^"]*" ObjectRect="([^"]*)"', t)
    t = t[:root.start(1)] + R(0, 1, W, H + 1) + t[root.end(1):]
    t = t.replace('<Property Name="ClientRect">0 0 1280 1024<', '<Property Name="ClientRect">0 0 %d %d<' % (W, H), 1)
    t = t.replace('<Property Name="PickupRect">0 0 1280 1024<', '<Property Name="PickupRect">0 0 %d %d<' % (W, H), 1)
    t = t.replace('<Property Name="PickupRect">0 0 1280 736<', '<Property Name="PickupRect">0 0 {%s} {%s}<' % (iw, ih))
    t = t.replace('<Property Name="ClientRect">16 3 1262 12<', '<Property Name="ClientRect">16 3 %d 12<' % (W - 18))
    t = t.replace('<Property Name="ClientRect">16 3 1263 12<', '<Property Name="ClientRect">16 3 %d 12<' % (W - 17))
    for name, r in rects.items():
        t, n = re.subn(r'(Name="%s" ObjectRect=")[^"]*' % re.escape(name), lambda m: m.group(1) + r, t)
        assert n == 1, (rel, name)
    # picture first (drawn under everything), stretched to its rect
    m = re.search(r'<CGuiObject Class="CGuiWindow" Name="Load_Mapplaceholder".*?</CGuiObject>\s*', t, re.S)
    pic = m.group(0).replace('<Property Name="Frame">', '<Property Name="BackgroundMode">Streched</Property><Property Name="Frame">', 1)
    t = t[:m.start()] + t[m.end():]
    band = ('<CGuiObject Class="CGuiLabel" Name="Load_descbg" ObjectRect="%s"><Property Name="Background">Gui\\white.gtex</Property>'
            '<Property Name="BackgroundColor">c0010101</Property><Property Name="FocusMode">8</Property></CGuiObject>') % R(0, 798 + dy, W, H)
    t = t.replace('<Children>', '<Children>' + pic + band, 1)
    put(dst, rel, t)

def remoteplayers(dst, W, H):
    # multiplayer player list (right column of the 1280 picture area) -> keep it at the right edge
    rel = 'Gui/Load/Load_RemotePlayers.xml'
    t = open(os.path.join(ORIG, rel), 'rb').read().decode('utf-8')
    t, n = re.subn(r'(Name="Load_RemotePlayers" ObjectRect=")[^"]*', lambda m: m.group(1) + '%d 89 %d 787' % (W - 1278, W - 2), t, count=1)
    assert n == 1
    put(dst, rel, t)

def options(dst, W):
    p = os.path.join(dst, 'Gui', 'Options.xml')
    t = open(p if os.path.exists(p) else os.path.join(ORIG, 'Gui', 'Options.xml'), 'rb').read().decode('utf-8')
    t, n = re.subn(r'(Name="ui_Resolution".*?<Property Name="Items">)[^<]*', lambda m: m.group(1) + '{RES}', t, count=1, flags=re.S)
    assert n == 1
    # ui_SkipIntro checkbox (cvar registered by aoxhook.dll) under the scroll-speed slider on the Game tab
    i = t.find('Name="Define mouse Scrollspeed"'); assert i > 0
    i = t.find('</CGuiObject>', i) + len('</CGuiObject>')
    t = t[:i] + SKIPINTRO + LANGUAGE + t[i:]
    assert t.count(TOOLTIP_ROW[0]) == 1; t = t.replace(*TOOLTIP_ROW)
    i = t.find('Name="gfx_TextureDetail"'); assert i > 0
    i = t.find('</CGuiObject>', i) + len('</CGuiObject>')
    t = t[:i] + ANTIALIAS + SCALE + INTERPOLATION + BORDERLESS + MOVESWAY + MONITOR + t[i:]
    for name, old, y in VIDEO_ROWS:
        x1, y1, x2, y2 = map(int, old.split())
        t, n = re.subn(r'(Name="%s" ObjectRect=")%s"' % (re.escape(name), old), lambda m: m.group(1) + '%d %d %d %d"' % (x1, y, x2, y + y2 - y1), t)
        assert n == 1, name
    # 40 px taller window so the Game tab (now one row longer) has room above the divider and the OK/Cancel row
    for name, old, new in TALLER + [VIDEO_TALLER]:
        t, n = re.subn(r'(Name="%s" ObjectRect=")%s"' % (name, old), lambda m: m.group(1) + new + '"', t, count=1)
        assert n == 1, name
    for name, prop, old, new in TALLER_PROPS + VIDEO_TALLER_PROPS + [GAME_WIDER]:
        i = t.find('Name="%s"' % name); assert i > 0, name
        j = t.find('<Property Name="%s">%s<' % (prop, old), i); assert 0 < j < t.find('<CGuiObject', i + 1), (name, prop)
        j += len('<Property Name="%s">' % prop)
        t = t[:j] + new + t[j + len(old):]
    put(dst, 'Gui/Options.xml', '{ALL}' + t)

def build(dst, W, H):
    CUR[:] = [W, H]
    if os.path.isdir(dst): shutil.rmtree(dst)
    os.makedirs(dst)
    if (W, H) != (1280, 1024):
        anchor(ORIG, V1, dst, W, H, CENTER + DESKTOPS + LOADSCREENS)
        center(ORIG, dst, W, H, CENTER)
        for rel in DESKTOPS: desktop(dst, rel, W, H)
        for rel in LOADSCREENS: loadscreen(dst, rel, W, H)
        remoteplayers(dst, W, H)
    options(dst, W)

# ---- fitting: one template per file from the sample builds ----
NUM = re.compile(r'(-?\d+(?:\.\d+)?)')
def split(t):                                    # alternating text / number tokens; {...} stays inside text tokens
    out = ['']
    for k, part in enumerate(PH.split(t)):
        if k % 2: out[-1] += '{' + part + '}'; continue
        sub = NUM.split(part)
        out[-1] += sub[0]; out += sub[1:]
    return out
def lin(c, kx, ky):                              # c + kx*(W-1280)/2 + ky*(H-1024)/2 as an expression
    def term(k, v): return '' if k == 0 else ('+' if k > 0 else '-') + ('' if abs(k) == 1 else '%d*' % abs(k)) + v
    if kx % 2 == 0 and ky % 2 == 0:
        a, b = kx // 2, ky // 2; k0 = c - a * 1280 - b * 1024
        e = (term(a, 'W') + term(b, 'H')).lstrip('+')
        return e + ('%+d' % k0 if k0 else '')
    k0 = 2 * c - kx * 1280 - ky * 1024
    e = (term(kx, 'W') + term(ky, 'H')).lstrip('+')
    return '(%s%s)/2' % (e, '%+d' % k0 if k0 else '')
def fit(vals):
    v = [int(x) for x in vals]
    for kx in range(-4, 5):
        for ky in range(-4, 5):
            c2 = {2 * v[j] - kx * (SAMPLES[j][0] - 1280) - ky * (SAMPLES[j][1] - 1024) for j in range(len(v))}
            if len(c2) == 1 and next(iter(c2)) % 2 == 0: return lin(next(iter(c2)) // 2, kx, ky)
    return None

def make(OUT):
    tmp = tempfile.mkdtemp(prefix='aoxlayouts_')
    try:
        for W, H in SAMPLES + [(1280, 1024)]: build(os.path.join(tmp, '%dx%d' % (W, H)), W, H)
        sdirs = [os.path.join(tmp, '%dx%d' % r) for r in SAMPLES]
        rels = sorted(os.path.relpath(os.path.join(d, f), sdirs[0]) for d, _, fs in os.walk(sdirs[0]) for f in fs)
        if os.path.isdir(OUT): shutil.rmtree(OUT)
        nvar = 0
        for rel in rels:
            texts = [open(os.path.join(d, rel), encoding='utf-8', newline='').read() for d in sdirs]
            toks = [split(t) for t in texts]
            assert len({len(t) for t in toks}) == 1 and all(toks[0][i] == t[i] for t in toks for i in range(0, len(t), 2)), ('structure differs', rel)
            out = list(toks[0])
            for i in range(1, len(out), 2):
                vals = [t[i] for t in toks]
                if len(set(vals)) == 1: continue
                e = fit(vals); assert e, ('not linear', rel, vals); out[i] = '{%s}' % e; nvar += 1
            tpl = ''.join(out)
            orig = len(open(os.path.join(ORIG, rel), 'rb').read())
            for (W, H), t in zip(SAMPLES, texts):          # the template must reproduce every sample
                assert expand(tpl, W, H) == expand(t, W, H), ('mismatch', rel, W, H)
                assert len(expand(tpl, W, H).encode('utf-8')) <= orig, ('too big', rel, W, H)
            p = os.path.join(OUT, rel); os.makedirs(os.path.dirname(p), exist_ok=True)
            open(p, 'w', encoding='utf-8', newline='').write(tpl)
        # at 1280x1024 only {ALL} templates are used: they must reproduce the 1280 build
        d1280 = os.path.join(tmp, '1280x1024')
        for d, _, fs in os.walk(d1280):
            for f in fs:
                rel = os.path.relpath(os.path.join(d, f), d1280)
                tpl = open(os.path.join(OUT, rel), encoding='utf-8', newline='').read()
                assert tpl.startswith('{ALL}') and expand(tpl, 1280, 1024) == expand(open(os.path.join(d, f), encoding='utf-8', newline='').read(), 1280, 1024), rel
        print('%d templates, %d expressions' % (len(rels), nvar))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

def make_english(layouts, OUT):
    # the templates that differ in the English game: those made from layouts/orig_en (its own files)
    global ORIG
    ru = ORIG; tmp = tempfile.mkdtemp(prefix='aoxlayouts_en_')
    try:
        ORIG = os.path.join(tmp, 'orig'); shutil.copytree(ru, ORIG); shutil.copytree(ORIG_EN, ORIG, dirs_exist_ok=True)
        full = os.path.join(tmp, 'out'); make(full)
        if os.path.isdir(OUT): shutil.rmtree(OUT)
        for d, _, fs in os.walk(full):
            for f in fs:
                rel = os.path.relpath(os.path.join(d, f), full)
                if open(os.path.join(d, f), 'rb').read() == open(os.path.join(layouts, rel), 'rb').read(): continue
                os.makedirs(os.path.dirname(os.path.join(OUT, rel)), exist_ok=True); shutil.copyfile(os.path.join(d, f), os.path.join(OUT, rel))
    finally:
        ORIG = ru; shutil.rmtree(tmp, ignore_errors=True)
