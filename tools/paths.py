# Repository and game locations, mod version.
import hashlib, os, sys, winreg
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, 'build')
MOD_VERSION = '1.2'                                              # bump when shipping: menu label, installer, crash dumps
VERSION_LABEL = '1.4.%s HD' % MOD_VERSION                        # same text as in src\version.h; at most 23 characters
GAME_SHA1 = 'e79a7190b2a65b476b7680c211164cc151f38129'          # Exigo.exe RU 1.4, StarForce-free: all addresses are for it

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

def game_exe():
    p = os.path.join(game_dir(), 'Exigo.exe')
    if hashlib.sha1(open(p, 'rb').read()).hexdigest() != GAME_SHA1: sys.exit('unsupported Exigo.exe: ' + p)
    return p
