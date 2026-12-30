"""A-Bot, the speaker Nene sits on: body (resting, bumping), pupils and the bars on its screen on one 256x256 page.
usage: abot.py ASSETS_DIR ISO_DIR PREVIEW.png"""
import sys, os
import xml.etree.ElementTree as ET
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
from atlas import Atlas
from common import S, quant, save
A, ISO, PREV = sys.argv[1:4]
D = A + '/shared/images/characters/abot/'
def atlas(n): b = D + n + '/'; return Atlas(b + 'Animation.json', b + 'spritemap1.json', b + 'spritemap1.png')
sysm, eyes = atlas('abotSystem'), atlas('systemEyes')
page = Image.new('RGBA', (256 * S, 256 * S))
bg = Image.open(D + 'stereoBG.png').convert('RGBA')
Y = 91
for i, f in enumerate((15, 1)):
    im, x, y = sysm.frame(f); x0, y0 = sysm.frame(0)[1:]
    c = Image.new('RGBA', (820, Y * S))
    c.alpha_composite(bg, (150, 30))
    c.paste((236, 240, 255, 255), (28, 255, 170, 302))
    b = Image.new('RGBA', c.size); b.paste(im, (round(x - x0), round(y - y0))); c.alpha_composite(b)
    page.paste(c, (0, i * Y * S))
# bars: every bar at full height, in the place the game gives it
PX, PY = (0, 59, 56, 66, 54, 52, 51), (0, -8, -3.5, -.4, .5, 4.7, 7)
im = Image.open(D + 'aBotViz.png').convert('RGBA'); T = {t.get('name'): t for t in ET.parse(D + 'aBotViz.xml').getroot()}
bars = Image.new('RGBA', (450, 230)); xx = 0; yy = 12
B = []
for i in range(7):
    t = T[f'viz{i + 1}0000']; x, y, w, h = (int(t.get(k)) for k in ('x', 'y', 'width', 'height'))
    xx += PX[i]; yy += PY[i]
    bars.alpha_composite(im.crop((x, y, x + w, y + h)), (xx, round(yy))); B.append((xx, w))
page.paste(bars, (0, 2 * Y * S + 8))
e, ex, ey = eyes.frame(0); page.paste(e, (120 * S, (2 * Y + 2) * S)); print('eyes', e.size, 'system', sysm.frame(0)[0].size, sysm.labels, eyes.labels)
q = np.asarray(page, np.float64).reshape(256, S, 256, S, 4).copy(); a = q[..., 3:] / 255; q[..., :3] *= a
q = q.mean((1, 3)); al = q[..., 3] / 255; m = al >= .45; rgb = np.zeros((256, 256, 3)); rgb[m] = q[m][:, :3] / al[m][:, None]
o = quant(rgb, m, 15); save(o, ISO + '/nene/abot', (960, 256, 32, 480, 4))
p = Image.new('RGBA', o.size, (98, 110, 140, 255)); p.alpha_composite(o); p.resize((768, 768), 0).convert('RGB').save(PREV); print(B)

# the pixel version, on the same layout: one of its pixels is 1.5 of ours
D = A + '/shared/images/characters/abotPixel/'
def sub(n, name):
    t = next(t for t in ET.parse(D + n + '.xml').getroot() if t.get('name') == name); x, y, w, h = (int(t.get(k)) for k in ('x', 'y', 'width', 'height')); return Image.open(D + n + '.png').convert('RGBA').crop((x, y, x + w, y + h))
page = Image.new('RGBA', (256, 256)); back = Image.open(D + 'aBotPixelBack.png').convert('RGBA')
for i, f in enumerate((8, 1)):
    b = sub('aBotPixel', f'idle{f:04d}'); c = Image.new('RGBA', (136, 60)); c.alpha_composite(back, (27, 5)); c.alpha_composite(b, (0, 0))
    page.paste(c.resize((204, 90), 0), (0, i * Y))
X = (0, 15, 29, 46, 59, 72, 85, 103)
for i in range(7): b = sub('aBotVizPixel', f'viz{i + 1}0000'); page.alpha_composite(b.resize((X[i + 1] - X[i] - 2, 54), 0), (X[i] + 1, 184))
v = np.asarray(page, np.float64); m = v[..., 3] > 127; o = quant(v[..., :3] * m[..., None], m, 15); save(o, ISO + '/nene/abotp', (960, 256, 32, 480, 4))
p = Image.new('RGBA', o.size, (98, 110, 140, 255)); p.alpha_composite(o); p.resize((768, 768), 0).convert('RGB').save(PREV.replace('.png', 'p.png'))
