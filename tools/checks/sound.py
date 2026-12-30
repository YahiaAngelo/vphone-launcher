#!/usr/bin/env python3
"""sound.py FILE [FROM]: the gaps in the tones that tools/checks/Sound plays. FILE is what IOSRUN_SOUND=FILE wrote (32-bit floats, two channels, 48000 Hz); FROM: the byte to begin at."""
import array, sys
R = 48000; f = open(sys.argv[1], 'rb'); f.seek(int(sys.argv[2]) // 8 * 8 if len(sys.argv) > 2 else 0); b = f.read(); a = array.array('f', b[:len(b) // 8 * 8])[::2]
loud = [i for i in range(len(a)) if abs(a[i]) > .02]
if not loud: sys.exit(f'{len(a) / R:.1f} s, and all of it silence')
tones, start = [], loud[0]
for x, y in zip(loud, loud[1:] + [None]):
    if y is None or y - x > R // 2: tones.append((start, x)); start = y            # half a second of silence lies between two tones
for s, e in tones:
    near = [i for i in loud if s <= i <= e]; gaps = [((x - s) / R, (y - x) / R * 1000) for x, y in zip(near, near[1:]) if y - x > 48]
    up = [i for i in range(s + 1, e + 1) if a[i - 1] < 0 <= a[i]]; w = sorted(y - x for x, y in zip(up, up[1:])); hz = R / w[len(w) // 2] if w else 0; odd = sum(abs(x - w[len(w) // 2]) > 2 for x in w)
    print(f'{(e - s) / R:.2f} s of {hz:.0f} Hz, loudest {max(abs(v) for v in a[s:e + 1]):.2f}: {len(gaps)} gaps' + ''.join(f', {g:.0f} ms at {t:.1f} s' for t, g in gaps[:9]) + f', {odd} waves of another length')
