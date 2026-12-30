"""A-Bot's screen: works out how high its seven bars are on every step of a song, since the PS1 can't analyse its own music.
usage: viz.py WAV BPM OUT.viz   (3 bits per bar, 4 bytes per step)"""
import sys, wave, struct
import numpy as np
w = wave.open(sys.argv[1]); bpm = float(sys.argv[2]); r = w.getframerate()
x = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).mean(1) / 32768
st = 15 / bpm * r; n = int(len(x) / st); N = 2048; win = np.hanning(N)
ed = np.geomspace(40, 14000, 8) / (r / N); f = np.arange(N // 2 + 1); lv = np.zeros((n, 7))
for i in range(n):
    a = int(i * st); s = x[a:a + N]; s = np.pad(s, (0, N - len(s))); m = np.abs(np.fft.rfft(s * win))
    for b in range(7):
        k = (f >= ed[b]) & (f < max(ed[b + 1], ed[b] + 1)); lv[i, b] = m[k].max()
db = 20 * np.log10(lv + 1e-4); lo, hi = np.percentile(db, 10, axis=0), np.percentile(db, 97, axis=0)
q = ((db - lo) / (hi - lo) * 6).round().clip(0, 6).astype(int)
open(sys.argv[3], 'wb').write(struct.pack('<I', n) + b''.join(struct.pack('<I', sum(int(v) << (3 * b) for b, v in enumerate(l))) for l in q))
print(sys.argv[3], n, 'steps')
