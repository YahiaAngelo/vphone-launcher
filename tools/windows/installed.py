"""installed.py path | nopath | busy | data | clear: what the installer (installer.nsi) asks for, by the Python that comes with the program.

path, nopath: the command `ios` in every new terminal of this user, or no longer. The installer's own language would cut off a long PATH. busy: ends with 1 if a phone or the app of this copy runs.
data: where phones and iOS versions are. clear: deletes them, all of them."""
import ctypes, os, shutil, subprocess, sys, winreg
R = os.path.dirname(os.path.dirname(os.path.dirname(os.path.realpath(__file__)))); HIDDEN = 0x08000000
USUAL = os.environ.get('VPHONE_LAUNCHER_DATA') or (os.environ.get('XDG_DATA_HOME') or os.environ['LOCALAPPDATA']) + '\\vphone-launcher'; DATA = os.path.realpath(USUAL)      # it may be a link to a folder that was chosen in the app
def path(on):
    with winreg.CreateKeyEx(winreg.HKEY_CURRENT_USER, 'Environment', 0, winreg.KEY_READ | winreg.KEY_WRITE) as k:
        try: old, kind = winreg.QueryValueEx(k, 'Path')
        except FileNotFoundError: old, kind = '', winreg.REG_EXPAND_SZ
        same = lambda p: os.path.normcase(os.path.expandvars(p).strip().strip('"').rstrip('\\')) == os.path.normcase(R); there = any(same(p) for p in old.split(';') if p)
        if there == on: return
        new = (old.rstrip(';') + ';' if old else '') + R if on else ';'.join(p for p in old.split(';') if not p or not same(p)); winreg.SetValueEx(k, 'Path', 0, kind, new)      # what else is in it stays as it is
    ctypes.windll.user32.SendMessageTimeoutW(0xffff, 0x1a, 0, 'Environment', 2, 3000, None)                    # so that Explorer hands it to new terminals
def busy():
    for f in ('build/win/iosrun.exe', 'build/win/view.exe', 'build/app/vphone.exe'):
        try: open(f'{R}/{f}', 'r+b').close()
        except FileNotFoundError: pass
        except OSError: return True
    return False
def clear():
    for n in ('devices', 'systems', 'cache', 'sdk'):                             # by view: the names there differ in upper and lower case only, and some no program but the engine can open
        if os.path.lexists(f'{DATA}/{n}'): subprocess.run([R + '/build/win/view.exe', 'erase', f'{DATA}/{n}'.replace('\\', '/')], creationflags=HIDDEN)
    for n in ('setup.json',):
        if os.path.exists(f'{DATA}/{n}'): os.unlink(f'{DATA}/{n}')
    for d in (DATA, USUAL):                                                     # only if nothing else is in it; of a link only itself
        try:
            if d == DATA or not os.path.exists(DATA): os.rmdir(d)
        except OSError: pass
c = sys.argv[1] if len(sys.argv) == 2 else sys.exit(__doc__)
if c in ('path', 'nopath'): path(c == 'path')
elif c == 'busy': sys.exit(busy())
elif c == 'data': print(DATA if os.path.exists(DATA) else '')
elif c == 'clear': clear()
else: sys.exit(__doc__)
