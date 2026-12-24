# Repository and game locations, mod version.
import hashlib, os, sys, winreg
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, 'build')
MOD_VERSION = '1.3'                                              # bump when shipping: menu label, installer, crash dumps
VERSION_LABEL = '1.4.%s HD' % MOD_VERSION                        # same text as in src\version.h; at most 23 characters
# Supported Exigo.exe builds. The sources use the addresses of the first one, src\addresses_<id>.inc (made by match_exe.py) gives those of
# the others. All of them are needed for a build: the exe is taken from the game folder or from archive\exe\Exigo_<id>.exe.
GAMES = [dict(id='ru14', sha1='e79a7190b2a65b476b7680c211164cc151f38129', ru='русская 1.4 без StarForce', en='Russian 1.4, StarForce-free'),
         dict(id='en14', sha1='7fda0c2d812bf02e4ae6d21a5d94fc94b309b093', ru='английская 1.4', en='English 1.4')]

def _registry():
    key = r'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Armies of Exigo_is1'
    for hive in (winreg.HKEY_LOCAL_MACHINE, winreg.HKEY_CURRENT_USER):
        try:
            with winreg.OpenKey(hive, key, 0, winreg.KEY_READ | winreg.KEY_WOW64_32KEY) as k:
                return winreg.QueryValueEx(k, 'InstallLocation')[0]
        except OSError: pass
    return None

def game_dir():
    # AOX_GAME, else the folder registered by the game's installer
    d = os.environ.get('AOX_GAME') or _registry()
    if not d or not os.path.isfile(os.path.join(d, 'Exigo.exe')):
        sys.exit('Exigo.exe not found (%s): set AOX_GAME to the game folder' % d)
    return os.path.abspath(d)

def _sha1(p): return hashlib.sha1(open(p, 'rb').read()).hexdigest()

def installed_game():
    # the row of GAMES for the exe in the game folder
    h = _sha1(os.path.join(game_dir(), 'Exigo.exe'))
    for g in GAMES:
        if g['sha1'] == h: return g
    sys.exit('unsupported Exigo.exe in ' + game_dir())

def game_exe(game=GAMES[0]):
    kept = os.path.join(ROOT, 'archive', 'exe', 'Exigo_%s.exe' % game['id'])
    for p in (kept, os.path.join(game_dir(), 'Exigo.exe')):
        if os.path.isfile(p) and _sha1(p) == game['sha1']: return p
    sys.exit('no %s Exigo.exe: put it to %s' % (game['id'], kept))
