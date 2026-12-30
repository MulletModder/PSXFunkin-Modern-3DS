"""Weekend 1's health bar and icons, plus the Erect, Nightmare and Weekend 1 labels for the menu.
usage: uiart.py ASSETS_DIR LOOSE_DIR ISO_DIR PREVIEW.png"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from PIL import Image
from common import quant, palette, save
A, L, ISO, PREV = (sys.argv + [''] * 5)[1:5]
def fit(im, w, h):
    """scale down without dark edges"""
    c = np.asarray(im.convert('RGBA'), np.float64).copy(); c[..., :3] *= c[..., 3:] / 255
    q = np.asarray(Image.fromarray(c.round().astype(np.uint8), 'RGBA').resize((w, h), Image.BOX), np.float64)
    m = q[..., 3] > 110; o = np.zeros((h, w, 3)); o[m] = (q[m][:, :3] / q[m][:, 3:] * 255).clip(0, 255); return o, m
def put(rgb, m, a, x, y): h, w = a[1].shape; rgb[y:y + h, x:x + w] = a[0]; m[y:y + h, x:x + w] = a[1]
# health bar: rows 0-7 opponent's side, 8-15 player's side, then icons (normal, losing) in slots of 48
def hud(icons, k):
    rgb, m = np.zeros((64, 256, 3)), np.zeros((64, 256), bool)
    m[:16] = True; rgb[1:7, 1:255] = (255, 0, 0); rgb[9:15, 1:255] = (102, 255, 51)
    for slot, n in enumerate(icons):
        ic = Image.open(f'{A}/images/icons/icon-{n}.png').convert('RGBA')
        sz = min(ic.height, 150); two = [ic.crop((sz * d, 0, sz * d + sz, sz)) for d in range(2)]
        if not two[1].getbbox(): two[1] = two[0]
        b = [i.getbbox() for i in two]; r = max(max(x[2] - x[0], x[3] - x[1]) for x in b) / 2 + 1
        for d in range(2):
            cx, cy = (b[d][0] + b[d][2]) / 2, (b[d][1] + b[d][3]) / 2
            put(rgb, m, fit(two[d].crop((round(cx - r), round(cy - r), round(cx + r), round(cy + r))), 24, 24), slot % 5 * 48 + d * 24, 16 + slot // 5 * 24)
    return quant(rgb, m, k)
if __name__ == '__main__':
    hudw = hud(('bf', 'gf', 'darnell', 'pico'), 255); save(hudw, ISO + '/weekend1/hud1', (320, 256, 0, 510, 8))
    # the original weeks (same order as health_i in src/character); weeks 1 to 4 share it
    hudo = hud(('bf', 'dad', 'spooky', 'pico', 'mom', 'parents', 'monster'), 15); save(hudo, ISO + '/week1/hud1', (320, 256, 0, 510, 4))
    # menu labels
    old = np.asarray(Image.open(ISO + '/menu/story.png').convert('RGBA'))[:128]; rgb, m = np.zeros((180, 256, 3)), np.zeros((180, 256), bool)
    rgb[:128] = old[..., :3]; m[:128] = old[..., 3] > 127
    new = np.zeros_like(rgb); nm = np.zeros_like(m)
    put(new, nm, fit(Image.open(L + '/diff_erect.png'), 64, 18), 0, 128)
    put(new, nm, fit(Image.open(L + '/diff_nightmare.png'), 92, 18), 64, 128)
    wk = Image.open(L + '/weekend1.png').convert('RGBA'); wk = wk.crop(wk.getbbox()); w = min(256, round(wk.width * 32 / wk.height)); put(new, nm, fit(wk, w, 32), 0, 147)
    im = Image.fromarray(np.dstack([rgb, m * 255]).astype(np.uint8), 'RGBA')
    base = np.unique(rgb[m] // 8 * 8, axis=0); pal, _ = palette(new[nm], 15 - len(base))
    lab = quant(new, nm, 0, (np.concatenate([base, pal]), np.array([1.2, 1.6, .9]))); im.paste(lab, (0, 0), lab)
    save(im, ISO + '/menu/story', (384, 0, 32, 481, 4))
    print('label', w, len(im.getcolors()))
    p = Image.new('RGBA', (512, 250), (98, 110, 140, 255)); p.alpha_composite(hudw, (256, 0)); p.alpha_composite(hudo, (256, 80)); p.alpha_composite(im); p.resize((1024, 500), 0).convert('RGB').save(PREV)
