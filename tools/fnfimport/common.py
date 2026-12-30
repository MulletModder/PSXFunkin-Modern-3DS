import os
import numpy as np
from PIL import Image
S = 4                    # game pixels in one PS1 unit
X0, Y0 = 1453, 1100      # game position that becomes PS1 (0, 0) in Weekend 1

def palette(px, k):
    """k-means in a luma-weighted space, with counts evened out so small details keep a colour"""
    q = (px / 8).round().clip(0, 31).astype(int); u, n = np.unique(q, axis=0, return_counts=True)
    w = np.array([1.2, 1.6, .9]); P = u * 8. * w; n = n ** .6
    if len(P) <= k: return u * 8., w
    c = [P[n.argmax()]]; d = ((P - c[0]) ** 2).sum(1)
    for _ in range(k - 1):
        c.append(P[(d * n).argmax()]); d = np.minimum(d, ((P - c[-1]) ** 2).sum(1))
    c = np.array(c)
    for _ in range(15):
        l = ((P[:, None] - c[None]) ** 2).sum(2).argmin(1)
        for i in range(k):
            s = l == i
            if s.any(): c[i] = (P[s] * n[s, None]).sum(0) / n[s].sum()
    return c / w, w

def quant(rgb, m, k, pal=None):
    """Returns an RGBA image that uses at most k colours. The PS1 treats pure black as see-through, so black becomes nearly black."""
    im = np.zeros(m.shape + (4,), np.uint8)
    if not m.any(): return Image.fromarray(im)
    pal, w = pal or palette(rgb[m], k)
    q, inv = np.unique(rgb[m].round().astype(int), axis=0, return_inverse=True)
    l = np.concatenate([(((b[:, None] - pal[None]) * w) ** 2).sum(2).argmin(1) for b in np.array_split(q, len(q) // 4000 + 1)])
    c = np.clip(pal / 8 + .5, 0, 31).astype(int) * 8
    im[m, :3] = c[l][inv.ravel()]; im[m, 3] = 255
    return Image.fromarray(im)

def save(im, path, vram):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path + '.png')
    with open(path + '.png.txt', 'w') as f: f.write('%d %d %d %d %d\n' % vram)
