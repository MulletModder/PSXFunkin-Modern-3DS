#!/usr/bin/env python3
"""Packs the conversations of week 6 for src/talk/talk.c: the picture of the stage, the text box, the portraits and the words.

usage: talk.py ASSETS ISO [--preview DIR]
"""
import sys, os, json, re, struct, subprocess, tempfile
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
A, ISO = sys.argv[1:3]; PV = sys.argv[4] if len(sys.argv) > 4 else None
sys.argv = ['scenes.py', A, '', ISO]
import scenes
from scenes import Scene, Tween, REG
from chars import SparrowSrc
from common import quant
import numpy as np
from PIL import Image
scenes.OW, scenes.OH = 640, 480
DY = 40        # the game's picture is 180 lines on this screen; where its top goes
TALKS = {'SENPAI': ('senpai', 'school', ('bf-pixel', 'senpai', 'gf-pixel')), 'ROSES': ('roses', 'school', ('bf-pixel', 'senpai-angry', 'gf-pixel')), 'THORNS': ('thorns', 'schoolEvil', ('bf-pixel', 'spirit', 'gf-pixel')),
         'SENPAIP': ('senpai-pico', 'schoolErect', ('pico-pixel', 'senpai', 'nene-pixel')), 'ROSESP': ('roses-pico', 'schoolErect', ('pico-pixel', 'senpai-angry', 'nene-pixel'))}
VX, VW = 320, 576                    # where in video memory, up to where the fonts are
F_SCARY, F_BLACK, F_ANGRY = 1, 2, 4  # flags
L_APPEND, L_MUTE, L_MUSIC, L_CLICK = 1, 2, 4, 8

js = lambda p: json.load(open(f'{A}/data/dialogue/{p}.json', encoding='utf-8-sig'))
GW = [int(m.group(1)) for m in re.finditer(r'^\s*\{\d+,(\d+),', open(HERE + '/../../src/boot/font_arialmap.h').read(), re.M)]
width = lambda t: sum(GW[ord(c) - 32] for c in t)

def wrap(t, w):
    out = ['']
    for word in t.split(' '):
        n = out[-1] + (' ' if out[-1] else '') + word
        if width(n) > w and out[-1]: out.append(word)
        else: out[-1] = n
    return out

def art(src, prefix, i, x, y, k):
    """a frame of pixel art where the game shows it, on the console's 320 pixels: the pixels' edges are smooth, as they don't fit"""
    im, ox, oy = src.frame(prefix, i); X, Y = (x + ox * k) / 4, (y + oy * k) / 4; s = k / 4
    big = im.resize((im.width * 16, im.height * 16), Image.NEAREST); a = np.asarray(big, np.float32); a = np.dstack([a[..., :3] * (a[..., 3:] / 255), a[..., 3:]]).round().astype(np.uint8)
    x0, y0 = int(np.floor(X)), int(np.floor(Y)); w, h = int(np.ceil(X + im.width * s)) - x0, int(np.ceil(Y + im.height * s)) - y0
    u = 16 / s; q = Image.new('RGBA', (int((w + 2) * u), int((h + 2) * u))); q.paste(Image.fromarray(a, 'RGBA'), (int((X - x0) * u), int((Y - y0) * u)))
    q = np.asarray(q.crop((0, 0, int(w * u), int(h * u))).resize((w, h), Image.BOX), np.float32); m = q[..., 3] > 127
    rgb = np.zeros((h, w, 3)); rgb[m] = q[m][:, :3] / q[m][:, 3:] * 255; o = np.zeros((240, 320, 4), np.uint8); y0 += DY
    sx, sy = max(0, -x0), max(0, -y0); ex, ey = min(w, 320 - x0), min(h, 240 - y0)
    if ex > sx and ey > sy: o[y0 + sy:y0 + ey, x0 + sx:x0 + ex] = np.dstack([rgb, m * 255])[sy:ey, sx:ex]
    return o

def build(name):
    conv, stage, chars = TALKS[name]; d = js('conversations/' + conv); art_ = []; frames = {}; box = js('boxes/' + d['dialogue'][0]['box'])
    def frame(o):   # the same picture is only kept once
        b = o.tobytes()
        if b not in frames: frames[b] = len(art_); art_.append(o)
        return frames[b]
    # the stage behind it
    s = Scene(stage, chars, 1); s.char('bf', [(0, 'idle')]); s.char('dad', [(0, 'idle')]); s.char('gf', [(0, 'danceRight')])
    if 'nene' in chars[2]:
        D = f'{A}/shared/images/characters/abotPixel/'; b = SparrowSrc(D + 'aBotPixelBody') if os.path.exists(D + 'aBotPixelBody.xml') else SparrowSrc(D + 'aBotPixel'); n = 'idle' if b.names('idle') else 'danceLeft'
        c = Image.new('RGBA', (160, 80)); c.alpha_composite(Image.open(D + 'aBotPixelBack.png').convert('RGBA'), (27, 5)); q, x, y = b.frame(n, 0); c.alpha_composite(q, (max(0, x), max(0, y))); REG['abotp'] = c
        X, Y = s.C['gf']['position']; s.lay.append((99, lambda t: ('abotp', X - 375, Y - 295, 6), (1, 1), False))
    s.cam = Tween(((s.foc['bf'][0] + s.foc['dad'][0]) / 2, 540)); s.zoom = Tween(1.)
    pic = np.asarray(Image.fromarray(s.frame(0)).resize((320, 240), Image.BOX)).copy(); full = np.where((np.abs(pic.astype(int) - s.clear).sum(2) > 8).mean(1) > .8)[0]
    if len(full): pic[full[-1]:] = pic[full[-1] - 1]; pic[:full[0] + 1] = pic[full[0] + 1] if stage != 'schoolEvil' else pic[:full[0] + 1]     # the art is wider than this screen
    bg = np.dstack([pic, np.full((240, 320), 255, np.uint8)]); frame(bg)
    # animations: list of (frames, 60ths of a second for each)
    anims = []; src = SparrowSrc(f'{A}/week6/images/' + box['assetPath']); an = {a['name']: a for a in box['animations']}; bx, by = 640 + box['offsets'][0], 360 + box['offsets'][1]
    for n in ('enter', 'speaking', 'sentenceEnd', 'idle', 'exit'):
        a = an[n]; ix = a.get('frameIndices') or range(src.count(a['prefix'])); r = 60 / (a.get('frameRate') or 24); f = []
        for i in ix: f.append(frame(art(src, a['prefix'], i, bx, by, box['scale'])))
        anims.append((f, r))
    names = {'enter': 0, 'speaking': 1, 'sentenceEnd': 2, 'idle': 3}; who = {}; lines = []; last = None; mute = False
    tx, ty = round((bx + box['text']['offsets'][0]) / 4), round((by + box['text']['offsets'][1]) / 4) + DY
    for e in d['dialogue']:
        k = e['speaker'], e['speakerAnimation']
        if k not in who:
            sp = js('speakers/' + k[0]); ss = SparrowSrc(f'{A}/week6/images/' + sp['assetPath']); a = next(a for a in sp['animations'] if a['name'] == k[1]); o = a.get('offsets') or [0, 0]; fw, fh = ss.size(a['prefix'])
            x, y = (1280 - fw) / 2 + sp['offsets'][0] + o[0], (720 - fh) / 2 + sp['offsets'][1] + o[1]; f = [frame(art(ss, a['prefix'], i, x, y, sp['scale'])) for i in range(ss.count(a['prefix']))]
            who[k] = len(anims); anims.append((f, 60 / (a.get('frameRate') or 24)))
        t = ''
        for i, x in enumerate(e['text']):
            fl = (L_APPEND if i else 0) | (L_CLICK if e['box'] == 'roses' and lines else 0); n = t + x; rows = '\n'.join(wrap(n, 214)); 
            if e['speaker'] == 'senpai-bwuh' and not mute: fl |= L_MUTE; mute = True
            if e['speaker'] == 'senpai' and mute: fl |= L_MUSIC; mute = False
            lines.append((who[k], names[e['boxAnimation']], fl, len(t), rows)); t = n
    # colours: the stage has its own, all the rest shares some
    pal = [quant(np.asarray(bg[..., :3], np.float64), bg[..., 3] > 127, 255)]
    big = np.concatenate(art_[1:]); q = np.asarray(quant(np.asarray(big[..., :3], np.float64), big[..., 3] > 127, 255)); pal += [Image.fromarray(q[i * 240:i * 240 + 240]) for i in range(len(art_) - 1)]
    def lut(ims):
        a = np.concatenate([np.asarray(i) for i in ims]); v = lambda a: np.where(a[..., 3] > 127, a[..., 0].astype(int) // 8 | a[..., 1].astype(int) // 8 << 5 | a[..., 2].astype(int) // 8 << 10 | 0x8000, 0)
        u = np.unique(np.append(v(a), 0)); assert len(u) <= 256; return u, [np.searchsorted(u, v(np.asarray(i))).astype(np.uint8) for i in ims]
    c0, i0 = lut(pal[:1]); c1, i1 = lut(pal[1:]); idx = i0 + i1
    # columns of 128 texels, packed into the free pages
    sheet = np.zeros((512, VW * 2), np.uint8); free = [[x, y] for y in (0, 256) for x in range(0, VW * 2, 128)]; pieces = []; fr = []; todo = []
    for n, a in enumerate(idx):
        if not a.any(): fr.append((len(pieces), 0)); continue
        ys, xs = np.where(a > 0); x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1; f0 = len(pieces)
        for x in range(x0, x1, 128):
            c = a[y0:y1, x:min(x + 128, x1)]; yy = np.where(c.any(1))[0]
            if not len(yy): continue
            c = c[yy[0]:yy[-1] + 1]; todo.append((c, len(pieces))); pieces.append([n, x, y0 + yy[0], c.shape[1], c.shape[0], 0, 0])
        fr.append((f0, len(pieces) - f0))
    for c, i in sorted(todo, key=lambda t: -t[0].shape[0]):
        if c.shape[1] < 65:     # two narrow ones fit next to each other
            free_ = [f for f in free if len(f) > 2 and f[2] + c.shape[0] <= f[3]]
            if free_: f = free_[0]; x, y = f[0] + 64, f[2]; f[2] += c.shape[0]; sheet[y:y + c.shape[0], x:x + c.shape[1]] = c; pieces[i][5:] = x, y; continue
        f = next(f for f in free if f[1] is not None and f[1] // 256 == (f[1] + c.shape[0] - 1) // 256); x, y = f[0], f[1]; sheet[y:y + c.shape[0], x:x + c.shape[1]] = c; pieces[i][5:] = x, y
        if c.shape[1] < 65: free.append([x, None, y, y + c.shape[0]])
        f[1] += c.shape[0]
        if f[1] % 256 == 0: f[1] = None
    rows = max(1, int(np.where(sheet.any(1))[0].max()) + 1); cols = min(VW * 2, int(np.where(sheet.any(0))[0].max()) // 128 * 128 + 128)
    up = [(VX, 0, cols // 2, rows, sheet[:rows, :cols].tobytes()), (0, 480, 256, 1, struct.pack('<256H', *c0, *[0] * (256 - len(c0)))), (0, 481, 256, 1, struct.pack('<256H', *c1, *[0] * (256 - len(c1))))]
    # write it
    P = b''.join(struct.pack('<HH4B2h', ((VX + x // 2) // 64) | (y // 256) << 4 | 1 << 7, (480 + (n > 0)) << 6, x % 128, y % 256, w - (w == 256), h - (h == 256), sx, sy) for n, sx, sy, w, h, x, y in pieces)
    F = b''.join(struct.pack('<2H', *f) for f in fr); seq = b''; AN = b''
    for f, r in anims: AN += struct.pack('<HBB', len(seq), len(f), round(r)); seq += bytes(f)
    LN = b''; ST = b''
    for w, b, fl, st, t in lines: LN += struct.pack('<4BHH', w, b, fl, 0, st, len(ST)); ST += t.encode() + b'\0'
    col = lambda c: bytes.fromhex(c.lstrip('#')[-6:]); flags = (F_SCARY if d['music']['asset'] == 'LunchboxScary' else 0) | (F_ANGRY if 'roses' in conv else F_BLACK)
    head = 4 * 9 + 16; body = b''; off = []
    for b in (P, F, AN, seq, LN, ST):
        off.append(head + len(body)); body += b + b'\0' * (-len(b) % 4)
    ub = b''; data = b''; base = head + len(body) + 12 * len(up)
    for x, y, w, h, b in up: ub += struct.pack('<4HI', x, y, w, h, base + len(data)); data += b + b'\0' * (-len(b) % 4)
    off.append(head + len(body)); sh = box['text']['shadowColor']
    h = struct.pack('<2B2h', len(lines), flags, tx, ty) + b'\0\0' + col(box['text']['color']) + b'\0' + (col(sh) + b'\1' if len(sh) < 8 else b'\0' * 4) + struct.pack('<7I', *off) + struct.pack('<2I', len(up), 0); h += b'\0' * (head - len(h)); assert len(h) == head, len(h)
    os.makedirs(ISO + '/talk', exist_ok=True); open(f'{ISO}/talk/{name.lower()}.tlk', 'wb').write(h + body + ub + data)
    print(name, len(lines), 'lines', len(art_), 'pictures', len(pieces), 'pieces', rows, 'x', cols, len(h + body + ub + data), 'bytes; most rows', max(l[4].count('\n') + 1 for l in lines))
    if PV:
        out = Image.new('RGB', (320 * 4, 240 * 2)); C = np.array([179, 223, 216])
        for i, l in enumerate((lines * 8)[:8]):
            im = Image.fromarray((bg[..., :3] * .25 + C * .75).astype(np.uint8)) if i else Image.fromarray(bg[..., :3]); 
            for a in ([l[0], l[1]] if i else [])[:]: im.paste(pal[anims[a][0][-1]], (0, 0), pal[anims[a][0][-1]])
            if i:
                from PIL import ImageDraw
                ImageDraw.Draw(im).text((tx, ty), l[4], fill=tuple(col(box['text']['color'])))
            out.paste(im, (i % 4 * 320, i // 4 * 240))
        os.makedirs(PV, exist_ok=True); out.save(f'{PV}/talk-{name}.png')

if __name__ == '__main__':
    for n in TALKS: build(n)
    G = A + '/shared/sounds/'; W = A + '/week6/sounds/'
    with tempfile.TemporaryDirectory() as t:
        fs = []
        for i, (f, v) in enumerate(((W + 'pixelText.ogg', .6), (W + 'textboxClick.ogg', .6), (G + 'ANGRY_TEXT_BOX.ogg', 1))):
            fs.append(f'{t}/{i}.wav'); subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-af', f'volume={v}', fs[-1]], check=True)
        subprocess.run([HERE + '/../funkinsfxpak/funkinsfxpak', ISO + '/talk/talk.sfx', *fs], check=True); print('talk.sfx', os.path.getsize(ISO + '/talk/talk.sfx'))
