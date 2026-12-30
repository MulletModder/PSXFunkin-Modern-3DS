"""Reads any character of the current game (0.8) and puts its frames where the game would draw them.
Works for Adobe Animate, Sparrow and Packer characters."""
import os, json, re
import xml.etree.ElementTree as ET
from functools import lru_cache
from PIL import Image
from atlas import Atlas

def lib(A, path, week=None):
    """asset path to file, without extension"""
    p = path.split(':', 1)
    for d in ([p[0]] if len(p) > 1 else [week, 'shared', 'weekend1'] if week else ['shared']):
        f = f'{A}/{d}/images/{p[-1]}'
        if d and (os.path.exists(f + '.png') or os.path.exists(f + '/Animation.json')): return f
    raise FileNotFoundError(path)

class AnimateSrc:
    def __init__(self, base):
        self.a = Atlas(base + '/Animation.json', base + '/spritemap1.json', base + '/spritemap1.png')
        cache = base.replace('/', '_') + '.bounds'; cache = os.path.join('/tmp', 'fnfimport' + cache)
        if os.path.exists(cache): self.b = tuple(json.load(open(cache)))
        else:
            B = None
            for i in range(self.a._len(self.a.root)):
                try: im, x, y = self.a.frame(i)
                except ValueError: continue
                b = (x + 1, y + 1, x + im.width - 1, y + im.height - 1)
                B = b if B is None else (min(B[0], b[0]), min(B[1], b[1]), max(B[2], b[2]), max(B[3], b[3]))
            self.b = B; json.dump(B, open(cache, 'w'))
    def size(self, prefix): return self.b[2] - self.b[0], self.b[3] - self.b[1]
    def count(self, prefix):
        if prefix in self.a.labels: return self.a.labels[prefix][1]
        return self.a._len(self.a.root) if not prefix or not self.a.labels else 0
    def frame(self, prefix, i):
        im, x, y = self.a.frame((self.a.labels[prefix][0] if prefix in self.a.labels else 0) + i); return im, x - self.b[0], y - self.b[1]

class SparrowSrc:
    def __init__(self, base):
        self.im = Image.open(base + '.png').convert('RGBA'); self.f = {}
        if os.path.exists(base + '.xml'):
            t = open(base + '.xml', encoding='utf-8-sig').read()
            for e in ET.fromstring(t):
                g = lambda k, d=0: int(float(e.get(k, d)))
                w, h = g('width'), g('height')
                self.f[e.get('name')] = (g('x'), g('y'), w, h, g('frameX'), g('frameY'), g('frameWidth', w), g('frameHeight', h), e.get('rotated') == 'true')
        else:
            for l in open(base + '.txt'):
                if '=' in l: n, r = l.split('='); x, y, w, h = map(int, r.split()); self.f[n.strip()] = (x, y, w, h, 0, 0, w, h, False)
    @lru_cache(None)
    def names(self, prefix):
        n = [k for k in self.f if k.startswith(prefix)]
        ex = [k for k in n if re.fullmatch(r'[ _]?(instance )?\d*[ ]?\d*', k[len(prefix):])]
        return sorted(ex or n, key=lambda k: (int((re.findall(r'\d+$', k) or ['0'])[0]), k))
    def size(self, prefix): r = self.f[self.names(prefix)[0]]; return r[6], r[7]
    def count(self, prefix): return len(self.names(prefix))
    def frame(self, prefix, i):
        x, y, w, h, fx, fy, fw, fh, rot = self.f[self.names(prefix)[i]]
        im = self.im.crop((x, y, x + (h if rot else w), y + (w if rot else h)))
        if rot: im = im.transpose(Image.ROTATE_90)
        return im, -fx, -fy

@lru_cache(None)
def source(f): return AnimateSrc(f) if os.path.exists(f + '/Animation.json') else SparrowSrc(f)

class Char:
    def __init__(self, A, cid, player=False):
        self.id = cid; self.d = d = json.load(open(f'{A}/data/characters/{cid}.json', encoding='utf-8-sig')); self.A = A
        self.an = {a['name']: a for a in d['animations']}
        self.scale = d.get('scale') or 1; self.g = d.get('offsets') or [0, 0]; self.cam = d.get('cameraOffsets') or [0, 0]
        self.flip = (not d.get('flipX', False)) if player else d.get('flipX', False)
        self.idle = next(n for n in ('idle', 'danceRight', 'danceLeft') if n in self.an); s, p = self.src(self.idle)
        self.w, self.h = (v * self.scale for v in s.size(p)); self.pixel = d.get('isPixel', False)
        self.icon = (d.get('healthIcon') or {}).get('id', cid)
    def src(self, name): a = self.an[name]; return source(lib(self.A, a.get('assetPath') or self.d['assetPath'])), a.get('prefix', '')
    def fps(self, name): return self.an[name].get('frameRate') or 24
    def frames(self, name):
        s, p = self.src(name); n = s.count(p); ix = self.an[name].get('frameIndices'); return [i for i in ix if i < n] if ix else list(range(n))
    def lift(self, im):
        """the dark versions are nearly black, too dark for the console's 32 shades"""
        if not self.id.endswith('-dark'): return im
        return Image.merge('RGBA', [c.point(lambda v: int(min(255, 255 * (v / 255) ** .72))) for c in im.split()[:3]] + [im.getchannel('A')])
    def draw(self, name, i, feet, scale=1):
        """returns (image, x, y) in stage pixels for frame number i of the animation's source, for someone standing at feet"""
        s, p = self.src(name); im, x, y = s.frame(p, i); im = self.lift(im); k = self.scale * scale; o = self.an[name].get('offsets') or [0, 0]
        w = s.size(p)[0] if not isinstance(s, AnimateSrc) else s.size(p)[0]
        if self.flip: im = im.transpose(Image.FLIP_LEFT_RIGHT); x = w - x - im.width
        X = feet[0] - self.w * scale / 2 + self.g[0] * (1 + k); Y = feet[1] - self.h * scale + self.g[1] * (1 + k)
        return im, X + x * k - o[0] * k, Y + y * k - o[1] * k, k
    def focus(self, feet, cam, scale=1):
        return feet[0] + self.g[0] + self.cam[0] + cam[0], feet[1] - self.h * scale / 2 + self.g[1] + self.cam[1] + cam[1]
