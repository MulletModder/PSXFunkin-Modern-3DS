"""Draws frames of an Adobe Animate texture atlas (Animation.json, spritemap1.json, spritemap1.png)."""
import json
import numpy as np
from PIL import Image
Image.MAX_IMAGE_PIXELS = None

def _js(p):
    with open(p, encoding='utf-8-sig') as f:
        return json.load(f)

def _mx(e):
    m = e.get('MX')
    if m is None:
        q = e['M3D']
        if isinstance(q, dict): q = [q['m%d%d' % (r, c)] for r in range(4) for c in range(4)]
        m = [q[0], q[1], q[4], q[5], q[12], q[13]]
    return np.array([[m[0], m[2], m[4]], [m[1], m[3], m[5]], [0, 0, 1.0]])

# Older exports spell every key out
LONG = {'ANIMATION': 'AN', 'SYMBOL_DICTIONARY': 'SD', 'Symbols': 'S', 'SYMBOL_name': 'SN', 'TIMELINE': 'TL', 'LAYERS': 'L',
        'Layer_name': 'LN', 'Layer_type': 'LT', 'Frames': 'FR', 'index': 'I', 'duration': 'DU', 'elements': 'E', 'name': 'N',
        'SYMBOL_Instance': 'SI', 'ATLAS_SPRITE_instance': 'ASI', 'symbolType': 'ST', 'firstFrame': 'FF', 'loop': 'LP',
        'Matrix3D': 'M3D', 'Matrix': 'MX', 'color': 'C', 'mode': 'M', 'alphaMultiplier': 'AM'}
VALS = {'graphic': 'G', 'movieclip': 'MC', 'loop': 'LP', 'playonce': 'PO', 'singleframe': 'SF', 'Alpha': 'CA', 'Advanced': 'AD', 'Clipper': 'Clp'}

def _short(o, key=None):
    if isinstance(o, dict): return {LONG.get(k, k): _short(v, LONG.get(k, k)) for k, v in o.items()}
    if isinstance(o, list): return [_short(v) for v in o]
    return VALS.get(o, o) if key in ('ST', 'LP', 'M', 'LT') and isinstance(o, str) else o

class Atlas:
    def __init__(self, anim, smap, png):
        a = _js(anim)
        if 'ANIMATION' in a: a = _short(a)
        self.sheet = Image.open(png).convert('RGBA')
        sm = _js(smap)
        self.res = 1 / float(sm['meta'].get('resolution', 1))
        self.spr = {s['SPRITE']['name']: s['SPRITE'] for s in sm['ATLAS']['SPRITES']}
        self.sym = {s['SN']: s['TL']['L'] for s in a.get('SD', {}).get('S', [])}
        self.root = a['AN']['TL']['L']
        self.skipped = set()
        self.labels = {}
        for l in self.root:
            for f in l['FR']:
                if f.get('N'): self.labels[f['N']] = (f['I'], f['DU'])
        self.cache = {}

    @staticmethod
    def _len(layers):
        return max([f['I'] + f['DU'] for l in layers for f in l['FR']] or [1])

    def _walk(self, layers, n, mat, alpha, out):
        for l in reversed(layers):              # the first layer is the front one
            if l.get('LT') == 'Clp': self.skipped.add('mask'); continue
            for f in l['FR']:
                if not f['I'] <= n < f['I'] + f['DU']: continue
                for e in f['E']:
                    if 'ASI' in e:
                        out.append((e['ASI']['N'], mat @ _mx(e['ASI']), alpha))
                    elif 'SI' in e:
                        s = e['SI']; sub = self.sym[s['SN']]; L = self._len(sub)
                        k = s.get('FF', 0); mode = s.get('LP', 'LP'); d = n - f['I']
                        if s.get('ST') == 'MC': k = d % L
                        elif mode == 'LP': k = (k + d) % L
                        elif mode == 'PO': k = min(k + d, L - 1)
                        c = s.get('C') or {}; al = alpha
                        if c.get('M') == 'CA': al *= c.get('AM', 1)
                        elif c.get('M') == 'AD': al *= c.get('AM', 1); self.skipped.add('colour')
                        elif c: self.skipped.add('colour')
                        if al > .01: self._walk(sub, k, mat @ _mx(s), al, out)
                    else: self.skipped.add(','.join(e))

    def _img(self, n):
        if n not in self.cache:
            s = self.spr[n]
            im = self.sheet.crop((s['x'], s['y'], s['x'] + s['w'], s['y'] + s['h']))
            if s.get('rotated'): im = im.transpose(Image.ROTATE_90)
            self.cache[n] = im
        return self.cache[n]

    def frame(self, n, hide=()):
        """Returns (image, x, y): x, y is where the image's top left sits in the atlas's own space."""
        parts = []
        self._walk(self.root, n, np.eye(3), 1.0, parts)
        box = []
        P = []
        for name, m, al in parts:
            im = self._img(name)
            m = m @ np.diag([self.res, self.res, 1])
            c = m @ np.array([[0, im.width, im.width, 0], [0, 0, im.height, im.height], [1, 1, 1, 1.0]])
            b = (np.floor(c[0].min()), np.floor(c[1].min()), np.ceil(c[0].max()), np.ceil(c[1].max()))
            box.append(b); P.append((im, m, al, b))
        x0 = int(min(b[0] for b in box)) - 1; y0 = int(min(b[1] for b in box)) - 1
        x1 = int(max(b[2] for b in box)) + 1; y1 = int(max(b[3] for b in box)) + 1
        o = Image.new('RGBA', (x1 - x0, y1 - y0))
        for im, m, al, b in P:
            w, h = int(b[2] - b[0]) + 2, int(b[3] - b[1]) + 2
            if abs(np.linalg.det(m)) < 1e-6: continue
            t = np.array([[1, 0, -b[0] + 1], [0, 1, -b[1] + 1], [0, 0, 1.0]]) @ m
            i = np.linalg.inv(t)
            q = im.transform((w, h), Image.AFFINE, i[:2].ravel(), Image.BICUBIC)
            if al < 1: q.putalpha(q.getchannel('A').point(lambda v: int(v * al)))
            o.alpha_composite(q, (int(b[0]) - 1 - x0, int(b[1]) - 1 - y0))
        return o, x0, y0

    def anim(self, label):
        i, d = self.labels[label]
        return range(i, i + d)
