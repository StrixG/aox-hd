#!/usr/bin/env python3
"""Armies of Exigo HD: build and deploy.

  python aox.py exe         Exigo.exe -> build/<game id>/ExigoHD.exe for every supported game version
  python aox.py dll         src/*.cpp -> build/aoxhook.dll (MSVC x86)
  python aox.py layouts     layouts/  -> build/xmlmod/layouts/ and, for the English game, build/layouts_en/
  python aox.py test        game addresses; hook helpers; crash dumps; interface scale; glyph cells; bone blending; camera smoothing; the DLL's template evaluator against the generator
  python aox.py build       all of the above
  python aox.py deploy      copy build/ into the game folder, for the version found there (refuses while the game is running)
  python aox.py installer   build + Inno Setup -> build/installer/ (patches the player's Exigo.exe, carries no exe) + check of the patching

Several commands can be given at once. The game folder comes from the registry or from AOX_GAME.
"""
import concurrent.futures, glob, os, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
from paths import BUILD, MOD_VERSION, GAMES, game_dir, installed_game

DLL = os.path.join(BUILD, 'aoxhook.dll')
LAYOUTS, LAYOUTS_EN = os.path.join(BUILD, 'xmlmod', 'layouts'), os.path.join(BUILD, 'layouts_en')
def exe_of(game): return os.path.join(BUILD, game['id'], 'ExigoHD.exe')

def msvc(args, sub=''):
    vswhere = os.path.join(os.environ['ProgramFiles(x86)'], 'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
    vs = subprocess.run([vswhere, '-latest', '-products', '*', '-property', 'installationPath'], capture_output=True, text=True).stdout.strip()
    bat = os.path.join(vs, 'VC', 'Auxiliary', 'Build', 'vcvars32.bat')
    if not vs or not os.path.isfile(bat): sys.exit('Visual Studio with C++ tools not found')
    obj = os.path.join(BUILD, 'obj', sub); os.makedirs(obj, exist_ok=True)
    if subprocess.run('call "%s" >nul 2>nul && cl /nologo /utf-8 /W3 /D_CRT_SECURE_NO_WARNINGS /DMOD_VERSION=%s %s' % (bat, MOD_VERSION, args), shell=True, cwd=obj).returncode: sys.exit('build failed')

def exe():
    import mkexe
    for g in GAMES:
        os.makedirs(os.path.dirname(exe_of(g)), exist_ok=True)
        mkexe.build(g, exe_of(g)); print('exe: ' + exe_of(g))

def dll():
    src = os.path.join(ROOT, 'src')
    files = ' '.join('"%s"' % f for f in sorted(glob.glob(os.path.join(src, '*.cpp'))))
    msvc('/O2 /EHsc /GL /Gy /GS- /Zi /FS /LD /MT /MP %s /Fe:"%s" /link /NOLOGO /DEBUG /PDB:"%s" /PDBALTPATH:aoxhook.pdb /LTCG /OPT:REF /OPT:ICF /DEF:"%s" /IMPLIB:aoxhook.lib kernel32.lib user32.lib shell32.lib advapi32.lib'
         % (files, DLL, DLL[:-3] + 'pdb', os.path.join(src, 'aoxhook.def')))

def layouts():
    import make_layouts
    make_layouts.make(LAYOUTS); make_layouts.make_english(LAYOUTS, LAYOUTS_EN)

# test program: compiler flags, sources in src/, linker options
TESTS = dict(hook=('/O2 /MT', 'hook', ''), crash=('/O2 /MT', 'crash_dump hook', 'user32.lib shell32.lib'), scale=('/O2 /MT', 'resolution cvars hook', 'user32.lib'),
             gui_scale=('/O2 /EHsc /MT', 'gui_scale font_hires glyph_cell resolution cvars hook', 'user32.lib'), glyph=('/O2 /EHsc /MT', 'glyph_cell', ''),
             interp=('/O2 /MT', 'interp_math', ''), camera=('/O2 /MT', 'camera_math', ''),
             monitor=('/O2 /MT', 'monitor early_setting', 'user32.lib advapi32.lib'))

def test():
    import test_addresses, test_templates
    test_addresses.run()
    def compile(name, source, flags, src, link):                # each in its own folder: the object files have the same names
        out = os.path.join(BUILD, 'obj', name, name + '.exe')
        files = ' '.join('"%s"' % f for f in [os.path.join(ROOT, 'tests', source)] + [os.path.join(ROOT, 'src', f + '.cpp') for f in src.split()])
        msvc('%s %s /Fe:"%s"%s' % (flags, files, out, link and ' /link ' + link), name)
        return out
    def one(name):
        p = compile('test_' + name, 'test_%s.cpp' % name, *TESTS[name])
        r = subprocess.run([p], capture_output=True, text=True, errors='replace')
        return name, r.returncode, r.stdout + r.stderr
    def templates():
        t = compile('eval_templates', 'eval_templates.cpp', '/O2 /MT', 'layout_template labels resolution monitor language early_setting cvars hook', 'user32.lib advapi32.lib')
        test_templates.run(t, LAYOUTS); test_templates.run(t, LAYOUTS_EN)
        return 'templates', 0, ''
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        jobs = [pool.submit(templates)] + [pool.submit(one, n) for n in TESTS]
        failed = []
        for j in jobs:
            name, code, out = j.result(); print(out, end='')
            if code: failed.append(name)
    if failed: sys.exit('failed: ' + ', '.join(failed))

def build(): exe(); dll(); layouts(); test()

def deploy():
    version = installed_game(); EXE = exe_of(version)
    for p in (EXE, DLL, LAYOUTS, LAYOUTS_EN):
        if not os.path.exists(p): sys.exit('not built: ' + p)
    if 'exigo' in subprocess.run(['tasklist'], capture_output=True, text=True, errors='replace').stdout.lower(): sys.exit('the game is running, not deployed')
    game = game_dir(); dst = os.path.join(game, 'xmlmod', 'layouts')
    shutil.copy2(EXE, game); shutil.copy2(DLL, game)
    if os.path.isdir(dst): shutil.rmtree(dst)
    shutil.copytree(LAYOUTS, dst)
    if version['id'] == 'en14': shutil.copytree(LAYOUTS_EN, dst, dirs_exist_ok=True)
    print('deployed %s to %s' % (version['id'], game))

def iscc(*args):
    subprocess.run([os.path.join(os.environ['LOCALAPPDATA'], 'Programs', 'Inno Setup 6', 'ISCC.exe'), '/Q', *args], check=True)

def test_installer(patches):
    # the installer's own code must give the same exe as mkexe.py and refuse an unknown one
    import mkexe
    obj = os.path.join(BUILD, 'obj'); src, dst, res = (os.path.join(obj, 'installer_' + n) for n in ('src.exe', 'dst.exe', 'result.txt'))
    iscc('/DPatches=' + patches, '/O' + obj, os.path.join(ROOT, 'tests', 'test_installer.iss'))
    def run(data):
        for p in (dst, res):
            if os.path.exists(p): os.remove(p)
        open(src, 'wb').write(data)
        subprocess.run([os.path.join(obj, 'test_installer.exe'), '/VERYSILENT', '/SUPPRESSMSGBOXES', '/src=' + src, '/dst=' + dst, '/result=' + res])
        if not os.path.exists(res): sys.exit('installer test did not run')
        return open(res, 'rb').read()
    for g in GAMES:
        old, new = mkexe.patched(g)
        err = run(old)
        if err or open(dst, 'rb').read() != new: sys.exit('installer test failed: %s %s' % (g['id'], err.decode('mbcs')))
    if not run(old[:-1] + bytes([old[-1] ^ 1])) or os.path.exists(dst): sys.exit('installer test failed: an unknown exe was accepted')
    for p in (src, dst, res):
        if os.path.exists(p): os.remove(p)
    print('installer test: ok')

def installer():
    build()
    import mkexe
    patches = os.path.join(BUILD, 'exe_patches')
    mkexe.installer_patches(patches); test_installer(patches)
    iscc('/DGameDir=' + game_dir(), '/DAppVer=' + MOD_VERSION, os.path.join(ROOT, 'installer', 'AoX_HD.iss'))
    print('installer: ' + os.path.join(BUILD, 'installer'))

COMMANDS = dict(exe=exe, dll=dll, layouts=layouts, test=test, build=build, deploy=deploy, installer=installer)
if __name__ == '__main__':
    todo = sys.argv[1:]
    if not todo or any(c not in COMMANDS for c in todo): sys.exit(__doc__)
    for c in todo: COMMANDS[c]()
