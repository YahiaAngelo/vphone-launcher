"""What `ios setup` does now, in a file: so that the app shows a setup that was started in a terminal, too, and no second one starts beside it. `ios` names the file in VPHONE_SETUP
and takes it away at the end."""
import json, os
def read(f):
    try: return json.load(open(f))
    except (OSError, ValueError): return {}
def tell(step=None, part=-1, **more):
    """STEP: a sentence. PART: how much of a download is there, 0 to 1. MORE: pid, model, ios."""
    f = os.environ.get('VPHONE_SETUP')
    if not f: return
    try:
        j = read(f); j.update({'step': step, 'part': part} if step else {}, **more)
        with open(f + '.new', 'w') as o: o.write(json.dumps(j))
        os.replace(f + '.new', f)
    except OSError: pass                                                       # on Windows the app may be reading it just now: the next step is told again
def running(f):
    """Whether the setup that wrote F still runs: one that was cut off leaves its file."""
    pid = read(f).get('pid')
    if not pid: return False
    if os.name != 'nt':
        try: return b'setup' in open(f'/proc/{pid}/cmdline', 'rb').read().split(b'\0')
        except OSError: return False
    import ctypes; k = ctypes.windll.kernel32; k.OpenProcess.restype = ctypes.c_void_p; h = k.OpenProcess(0x100000, False, pid)      # SYNCHRONIZE: it waits as long as it runs
    if not h: return False
    h = ctypes.c_void_p(h); r = k.WaitForSingleObject(h, 0); k.CloseHandle(h); return r == 0x102
