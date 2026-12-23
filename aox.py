#!/usr/bin/env python3
"""Armies of Exigo HD: build and deploy.

  python aox.py exe         Exigo.exe -> build/ExigoHD.exe
  python aox.py dll         src/*.cpp -> build/aoxhook.dll (MSVC x86)
  python aox.py layouts     layouts/  -> build/xmlmod/layouts/
  python aox.py test        hook helpers; crash dumps; interface scale; glyph cells; bone blending; camera smoothing; the DLL's template evaluator against the generator
  python aox.py build       all of the above
  python aox.py deploy      copy build/ into the game folder (refuses while the game is running)
  python aox.py installer   build + Inno Setup -> build/installer/

Several commands can be given at once. The game folder comes from the registry or from AOX_GAME.
"""
import glob, os, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.join(ROOT, 'tests')]
from paths import BUILD, MOD_VERSION, game_dir, game_exe

EXE, DLL = os.path.join(BUILD, 'ExigoHD.exe'), os.path.join(BUILD, 'aoxhook.dll')
LAYOUTS = os.path.join(BUILD, 'xmlmod', 'layouts')

def msvc(args):
    vswhere = os.path.join(os.environ['ProgramFiles(x86)'], 'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
    vs = subprocess.run([vswhere, '-latest', '-products', '*', '-property', 'installationPath'], capture_output=True, text=True).stdout.strip()
    bat = os.path.join(vs, 'VC', 'Auxiliary', 'Build', 'vcvars32.bat')
    if not vs or not os.path.isfile(bat): sys.exit('Visual Studio with C++ tools not found')
    obj = os.path.join(BUILD, 'obj'); os.makedirs(obj, exist_ok=True)
    if subprocess.run('call "%s" >nul 2>nul && cl /nologo /W3 /D_CRT_SECURE_NO_WARNINGS /DMOD_VERSION=%s %s' % (bat, MOD_VERSION, args), shell=True, cwd=obj).returncode: sys.exit('build failed')

def exe():
    import mkexe
    os.makedirs(BUILD, exist_ok=True)
    mkexe.build(game_exe(), EXE); print('exe: ' + EXE)

def dll():
    src = os.path.join(ROOT, 'src')
    files = ' '.join('"%s"' % f for f in sorted(glob.glob(os.path.join(src, '*.cpp'))))
    msvc('/O2 /EHsc /GL /Gy /GS- /Zi /FS /LD /MT /MP %s /Fe:"%s" /link /NOLOGO /DEBUG /PDB:"%s" /PDBALTPATH:aoxhook.pdb /LTCG /OPT:REF /OPT:ICF /DEF:"%s" /IMPLIB:aoxhook.lib kernel32.lib user32.lib shell32.lib'
         % (files, DLL, DLL[:-3] + 'pdb', os.path.join(src, 'aoxhook.def')))

def layouts():
    import make_layouts
    make_layouts.make(LAYOUTS)

def test():
    import test_templates
    h = os.path.join(BUILD, 'obj', 'test_hook.exe')
    msvc('/O2 /MT "%s" "%s" /Fe:"%s"' % (os.path.join(ROOT, 'tests', 'test_hook.cpp'), os.path.join(ROOT, 'src', 'hook.cpp'), h))
    if subprocess.run([h]).returncode: sys.exit('hook test failed')
    d = os.path.join(BUILD, 'obj', 'test_crash.exe')
    msvc('/O2 /MT "%s" "%s" "%s" /Fe:"%s" /link user32.lib shell32.lib' % (os.path.join(ROOT, 'tests', 'test_crash.cpp'),
         *(os.path.join(ROOT, 'src', f) for f in ('crash_dump.cpp', 'hook.cpp')), d))
    if subprocess.run([d]).returncode: sys.exit('crash dump test failed')
    s = os.path.join(BUILD, 'obj', 'test_scale.exe')
    msvc('/O2 /MT "%s" "%s" "%s" "%s" /Fe:"%s" /link user32.lib' % (os.path.join(ROOT, 'tests', 'test_scale.cpp'),
         *(os.path.join(ROOT, 'src', f) for f in ('resolution.cpp', 'cvars.cpp', 'hook.cpp')), s))
    if subprocess.run([s]).returncode: sys.exit('scale test failed')
    g = os.path.join(BUILD, 'obj', 'test_gui_scale.exe')
    msvc('/O2 /EHsc /MT "%s" "%s" "%s" "%s" "%s" "%s" "%s" /Fe:"%s" /link user32.lib' % (os.path.join(ROOT, 'tests', 'test_gui_scale.cpp'),
         *(os.path.join(ROOT, 'src', f) for f in ('gui_scale.cpp', 'font_hires.cpp', 'glyph_cell.cpp', 'resolution.cpp', 'cvars.cpp', 'hook.cpp')), g))
    if subprocess.run([g]).returncode: sys.exit('gui scale test failed')
    y = os.path.join(BUILD, 'obj', 'test_glyph.exe')
    msvc('/O2 /EHsc /MT "%s" "%s" /Fe:"%s"' % (os.path.join(ROOT, 'tests', 'test_glyph.cpp'), os.path.join(ROOT, 'src', 'glyph_cell.cpp'), y))
    if subprocess.run([y]).returncode: sys.exit('glyph test failed')
    m = os.path.join(BUILD, 'obj', 'test_interp.exe')
    msvc('/O2 /MT "%s" "%s" /Fe:"%s"' % (os.path.join(ROOT, 'tests', 'test_interp.cpp'), os.path.join(ROOT, 'src', 'interp_math.cpp'), m))
    if subprocess.run([m]).returncode: sys.exit('interpolation test failed')
    c = os.path.join(BUILD, 'obj', 'test_camera.exe')
    msvc('/O2 /MT "%s" "%s" /Fe:"%s"' % (os.path.join(ROOT, 'tests', 'test_camera.cpp'), os.path.join(ROOT, 'src', 'camera_math.cpp'), c))
    if subprocess.run([c]).returncode: sys.exit('camera test failed')
    t = os.path.join(BUILD, 'obj', 'eval_templates.exe')
    msvc('/O2 /MT "%s" "%s" "%s" "%s" "%s" /Fe:"%s" /link user32.lib' % (os.path.join(ROOT, 'tests', 'eval_templates.cpp'),
         *(os.path.join(ROOT, 'src', f) for f in ('layout_template.cpp', 'resolution.cpp', 'cvars.cpp', 'hook.cpp')), t))
    test_templates.run(t, LAYOUTS)

def build(): exe(); dll(); layouts(); test()

def deploy():
    for p in (EXE, DLL, LAYOUTS):
        if not os.path.exists(p): sys.exit('not built: ' + p)
    if 'exigo' in subprocess.run(['tasklist'], capture_output=True, text=True, errors='replace').stdout.lower(): sys.exit('the game is running, not deployed')
    game = game_dir(); dst = os.path.join(game, 'xmlmod', 'layouts')
    shutil.copy2(EXE, game); shutil.copy2(DLL, game)
    if os.path.isdir(dst): shutil.rmtree(dst)
    shutil.copytree(LAYOUTS, dst); print('deployed to ' + game)

def installer():
    build()
    iscc = os.path.join(os.environ['LOCALAPPDATA'], 'Programs', 'Inno Setup 6', 'ISCC.exe')
    subprocess.run([iscc, '/Q', '/DGameDir=' + game_dir(), '/DAppVer=' + MOD_VERSION, os.path.join(ROOT, 'installer', 'AoX_HD.iss')], check=True)
    print('installer: ' + os.path.join(BUILD, 'installer'))

COMMANDS = dict(exe=exe, dll=dll, layouts=layouts, test=test, build=build, deploy=deploy, installer=installer)
if __name__ == '__main__':
    todo = sys.argv[1:]
    if not todo or any(c not in COMMANDS for c in todo): sys.exit(__doc__)
    for c in todo: COMMANDS[c]()
