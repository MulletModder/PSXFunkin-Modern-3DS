"""Losing animations, sounds and music of the current game's players, for src/boot/death.c (format: tools/singstar/death.py).
usage: deaths.py ASSETS_DIR ISO_DIR PREVIEW_DIR"""
import sys, os, struct, subprocess, shutil
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from PIL import Image
from chars import Char
from chr import shrink, tim4, lz
from common import palette, quant
A, ISO, PV = sys.argv[1:4]; S = 4; os.makedirs(ISO + '/death', exist_ok=True)
for name, cid, suf in (('pico', 'pico-playable', '-pico'), ('bfp', 'bf-pixel', '-pixel'), ('picop', 'pico-pixel', '-pixel-pico')):
    c = Char(A, cid, True); seqs = []; got = {}
    for an in ('firstDeath', 'deathLoop', 'deathConfirm'):
        st = max(1, round(c.fps(an) / 12)); f = c.frames(an)[::st][:60]; seqs.append([(an, i) for i in f])
        for i in f: got.setdefault((an, i), c.draw(an, i, (0, 0)))
    t = max(1 if c.pixel else S / c.scale, max(max(g[0].size) for g in got.values()) / 250); k = t * c.scale / S; out = []; uniq = {}; ix = {}
    for key, (im, x, y, z) in got.items():
        rgb, m, tx, ty = shrink(im, t); q = rgb.tobytes() + repr((x, y)).encode()
        if q not in uniq: uniq[q] = len(out); out.append((rgb, m, round(x / S + tx * k), round(y / S + ty * k)))
        ix[key] = uniq[q]
    pal = palette(np.concatenate([o[0][o[1]] for o in out]), 15); data = b''; table = []; prev = []
    for rgb, m, x, y in out:
        h, w = m.shape; im = Image.new('RGBA', ((w + 15) // 16 * 16, h + (h & 1))); im.paste(quant(rgb, m, 15, pal), (0, 0)); d = lz(tim4(im, (448, 0, 0, 480))); d += b'\0' * (-len(d) % 4); table.append((len(data), w, h, x, y)); data += d; prev.append(im)
    st = [[ix[q] for q in s] for s in seqs]; _, m, x, y = out[st[1][0]]; b = bytes(sum(st, [])); b += b'\0' * (-len(b) % 4); base = 12 + len(b) + 12 * len(table); assert base <= 2048 and len(table) < 256
    f = struct.pack('<4B2h2H', len(table), *map(len, st), round(x + m.shape[1] * k / 2), round(y + m.shape[0] * k / 2), round(k * 1024), 0) + b + b''.join(struct.pack('<I2H2h', base + p, *q) for p, *q in table) + data
    open(f'{ISO}/death/{name}.dth', 'wb').write(f); print(name, len(f), len(table), [len(s) for s in st], 'scale %.2f' % k)
    w = max(i.width for i in prev); h = max(i.height for i in prev); sh = Image.new('RGB', (w * 12, h * -(-len(prev) // 12)), (60, 60, 80)); [sh.paste(i, (n % 12 * w, n // 12 * h), i) for n, i in enumerate(prev)]; sh.save(f'{PV}/death-{name}.png')
    G = A + '/shared/%s/gameplay/gameover/'; subprocess.run([HERE + '/../funkinsfxpak/funkinsfxpak', f'{ISO}/death/{name}.sfx', f'{G % "music"}gameOverEnd{suf}.ogg', f'{G % "sounds"}fnf_loss_sfx{suf}.ogg'], check=True)
    d = f'{ISO}/music/gameover-{name}'; os.makedirs(d, exist_ok=True); shutil.copy(f'{G % "music"}gameOver{suf}.ogg', d + '/gameOver.ogg'); open(f'{d}/gameover-{name}.txt', 'w').write('2\n"gameOver.ogg" 1.0 0.0\n"gameOver.ogg" 0.0 1.0\n0\n')
