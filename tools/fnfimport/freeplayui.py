"""Character select and Freeplay screens of the current game, for src/freeplay.
usage: freeplayui.py ASSETS_DIR LOOSE_DIR ISO_DIR PREVIEW_DIR
LOOSE_DIR has the pictures and atlases of those screens as 'NAME.png', 'Animation (N).json', 'spritemap1 (N+1).json', 'spritemap1 (N+2).png'."""
import sys, os, json
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
from atlas import Atlas
from chars import Char
from chr import pack
from common import quant
from weeks_tim import tim8
A, L, ISO, PV = sys.argv[1:5]; L += '/'; O = ISO + '/freeplay/'; os.makedirs(O, exist_ok=True)
S = 4; OY = 120
def img(n): return Image.open(L + n + '.png').convert('RGBA')
def spr(n, pre, k=0):
    t = [t for t in ET.parse(L + n + '.xml').getroot() if t.get('name').startswith(pre)][k]; g = lambda q: int(t.get(q) or 0)
    return img(n).crop((g('x'), g('y'), g('x') + g('width'), g('y') + g('height'))), -g('frameX'), -g('frameY')
class At:
    def __init__(self, n, s=''):
        self.a = Atlas(f'{L}Animation ({n}){s}.json', f'{L}spritemap1 ({n + 1}){s}.json', f'{L}spritemap1 ({n + 2}){s}.png')
        d = json.load(open(f'{L}Animation ({n}){s}.json', encoding='utf-8-sig')); m = d['AN']['STI']['SI']; m = m.get('MX') or m['M3D']; self.o = (m[12], m[13]) if len(m) == 16 else (m[4], m[5])
    def frame(self, i): im, x, y = self.a.frame(i); return im, x + self.o[0], y + self.o[1]
class AtChar:
    """an atlas that chr.pack can read like a character"""
    scale = 1; pixel = False
    def __init__(self, at, names, dx=0, dy=0): self.at, self.d = at, (dx, dy); self.an = {k: at.a.labels[v] for k, v in names.items()}
    def frames(self, n): i, d = self.an[n]; return list(range(i, i + d))
    def fps(self, n): return 24
    def draw(self, n, i, feet, scale=1): im, x, y = self.at.frame(i); return im, x + self.d[0], y + self.d[1], 1
class Moved:
    """a normal character standing still, for the ones without an atlas for this screen"""
    def __init__(self, c, names, feet, k): self.c, self.feet, self.k = c, feet, k; self.scale = c.scale; self.pixel = False; self.names = names; self.an = {k: c.an[v] for k, v in names.items()}
    def frames(self, n): return self.c.frames(self.names[n])
    def fps(self, n): return self.c.fps(self.names[n])
    def draw(self, n, i, feet, scale=1): return self.c.draw(self.names[n], i, self.feet, self.k)
class Page:
    def __init__(self, w, h, bg=(0, 0, 0, 0)): self.im = Image.new('RGBA', (w, h), bg)
    def put(self, im, x, y, mode=None):
        f = Image.new('RGBA', self.im.size); f.paste(im, (round(x), round(y)))
        if mode is None: self.im.alpha_composite(f); return
        a = np.asarray(f, float); q = np.asarray(self.im, float).copy(); k = a[..., 3:] / 255
        if mode == 'add': q[..., :3] = np.minimum(255, q[..., :3] + a[..., :3] * k); q[..., 3:] = np.maximum(q[..., 3:], a[..., 3:] * (a[..., :3].max(2, keepdims=True) > 90))
        else: q[..., :3] *= (a[..., :3] / 255) * k + 1 - k
        self.im = Image.fromarray(q.astype(np.uint8), 'RGBA')
def fit(im, w, h):
    c = np.asarray(im, float).copy(); c[..., :3] *= c[..., 3:] / 255; q = np.asarray(Image.fromarray(c.round().astype(np.uint8), 'RGBA').resize((w, h), Image.BOX), float); m = q[..., 3] > 115
    o = np.zeros((h, w, 4), np.uint8); o[m, :3] = (q[m][:, :3] / q[m][:, 3:] * 255).clip(0, 255); o[m, 3] = 255; return Image.fromarray(o, 'RGBA')
def save(im, name, x, y, py):
    a = np.asarray(im); q = quant(a[..., :3].astype(float), a[..., 3] > 127, 255); q.save(f'{PV}/fp-{name}.png'); open(f'{O}{name}.tim', 'wb').write(tim8(q, x, y, py)); return q
def split(im, name, x, y, py):
    a = np.asarray(im); q = quant(a[..., :3].astype(float), a[..., 3] > 127, 255); q.save(f'{PV}/fp-{name}.png')
    open(f'{O}{name}0.tim', 'wb').write(tim8(q.crop((0, 0, 256, 240)), x, y, py, q)); open(f'{O}{name}1.tim', 'wb').write(tim8(q.crop((256, 0, 320, 240)), x + 128, y, py, q))

# ---- character select
W = Page(1280, 960, (0, 0, 0, 255)); at = lambda n, s, dx=0, dy=0: (lambda f: W.put(f[0], f[1] + dx, f[2] + dy + OY))(At(n, s).frame(0))
P = lambda n, x, y, m=None: W.put(img(n), x, y + OY, m)
P('charSelectBG', -153, -140); at(10, ' 2'); at(7, ' 2', -2, 1); P('curtains', -212, -99); P('charLight', 800, 250); P('charLight', 180, 240); at(4, '', -10, 0); P('foregroundBlur', -125, 170, 'mul')
for n, pre, x, y in (('dipshitBlur', 'CHOOSE vert', 419, -65), ('dipshitBacking', 'CHOOSE hori', 423, -17)): i, a, b = spr(n, pre); W.put(i, x + a, y + b + OY, 'add')
split(W.im.resize((320, 240), Image.BOX), 'sback', 320, 0, 484)
pg = Page(256, 256); c = img('chooseDipshit'); pg.put(fit(c, 100, 158), 0, 0)      # at 426,-13
def icon(n, k): i = spr(n + 'pixel', 'idle')[0]; return fit(i, round(i.width * k), round(i.height * k))
for i, n in enumerate(('bf', 'pico')): pg.put(icon(n, .65), 100 + i * 32, 0); pg.put(icon(n, .5), 100 + i * 32, 20)
pg.put(fit(spr('locks', 'LOCK FULL 1')[0], 16, 18), 168, 0); pg.put(fit(img('charSelector'), 31, 28), 100, 40); pg.put(fit(spr('charSelectorConfirm', '', 0)[0], 31, 28), 132, 40); pg.put(fit(spr('charSelectorDenied', '', 0)[0], 31, 28), 164, 40)
pg.put(fit(img('picoNametag'), 71, 36), 100, 70); pg.put(fit(img('lockedNametag'), 55, 32), 172, 70); pg.put(fit(img('boyfriendNametag'), 126, 41), 100, 108)
save(pg.im, 'sui', 512, 0, 485)
Z = (0, 0); F = dict(focus=(0, 0, 1), S=S, X0=0, Y0=-OY)
def chars(name, c, vram): print(name, pack(O + name + '.chr', c, Z, vram, names=None, preview=f'{PV}/fp-{name}.png', **F))
PL, GF, DJ = (640, 0, 0, 482), (704, 0, 16, 482), (768, 0, 32, 482)
chars('pico', AtChar(At(27), {'idle': 'idle', 'confirm': 'select', 'deselect': 'deselect', 'slidein': 'slidein', 'slideout': 'slideout'}), PL)
chars('locked', AtChar(At(19, ' 2'), {'idle': 'idle', 'slidein': 'slidein', 'slideout': 'slideout', 'confirm': 'cannot select Label'}), PL)
chars('bf', AtChar(At(90), {'idle': 'idle', 'confirm': 'select', 'deselect': 'deselect', 'slidein': 'slidein', 'slideout': 'slideout'}), PL)
chars('nene', AtChar(At(24), {'idle': 'idle', 'confirm': 'confirm', 'deselect': 'deselect'}), GF)
chars('gf', AtChar(At(13, ' 2'), {'idle': 'idle', 'confirm': 'confirm', 'deselect': 'deselect'}), GF)

# ---- freeplay
F['Y0'] = -150
chars('djbf', AtChar(At(39), {'idle': 'Idle', 'confirm': 'Confirm', 'slidein': 'Intro', 'slideout': 'To Character Select'}), DJ)
chars('djpico', AtChar(At(42), {'idle': 'Idle', 'confirm': 'Confirm', 'slidein': 'Intro', 'slideout': 'To Character Select'}), DJ)
SL = (106, 146)  # right edge of the card at the top and at the bottom
for who, card, strip, x, py in (('bf', (255, 216, 99), (254, 218, 0), 320, 486), ('pico', (152, 162, 243), (112, 124, 214), 512, 487)):
    b = img('freeplayBGweek1-' + who).resize((382, 240), Image.LANCZOS).crop((60, 0, 60 + 320 - SL[0], 240)); p = Page(320, 240); p.put(b, SL[0], 0); a = np.asarray(p.im).copy()
    yy, xx = np.mgrid[:240, :320]; e = SL[0] + (SL[1] - SL[0]) * yy / 240; a[xx < e] = 0; a[(xx >= e) & (xx < e + 1.5)] = (0, 0, 0, 255)
    a[..., :3] = (a[..., :3] * .8).astype(np.uint8); a[:30] = (0, 0, 0, 255); split(Image.fromarray(a, 'RGBA'), 'back' + who, x, 256, py)
pg = Page(256, 256)
for i, n in enumerate(('freeplayCapsule', 'freeplayCapsule_pico')):
    for j, q in enumerate(('mp3 capsule w backing0', 'mp3 capsule w backing NOT SELECTED')): pg.put(fit(spr(n, q)[0], 124, 28), j * 128, i * 28)
for i, n in enumerate(('easy', 'normal', 'hard', 'erect')): m = img('freeplay' + n); pg.put(fit(m, 76, 25), i % 3 * 80, 56 + i // 3 * 26)
pg.put(fit(spr('freeplaynightmare', 'idle')[0], 76, 25), 80, 82)
for i, n in enumerate(('freeplaySelector', 'freeplaySelector_pico')):
    a = fit(spr(n, 'arrow')[0], 12, 22); pg.put(a, 160 + i * 28, 83); pg.put(a.transpose(Image.FLIP_LEFT_RIGHT), 174 + i * 28, 83)
ICONS = ['gf', 'dad', 'spooky', 'monster', 'pico', 'mom', 'parents-christmas', 'senpai', 'spirit', 'tankman', 'darnell']
for i, n in enumerate(ICONS): im = icon(n, 1); k = min(20 / im.width, 16 / im.height); im = fit(spr(n + 'pixel', 'idle')[0], max(1, round(im.width * k)), max(1, round(im.height * k))); pg.put(im, i % 12 * 21 + (20 - im.width) // 2, 110 + (16 - im.height) // 2)
for i, n in enumerate(('volume1', 'volume2', 'volume3')): pg.put(fit(img(n), 60, 60), i * 62, 130)
save(pg.im, 'ui', 704, 256, 488)
