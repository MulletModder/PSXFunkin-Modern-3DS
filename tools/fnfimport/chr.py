"""Packs characters into .chr files: animations plus one small packed texture per frame (read by src/boot/modchar.c)."""
import struct, math, subprocess, tempfile, os, sys, hashlib
import numpy as np
from PIL import Image
from common import palette, quant
from anims import ANIMS
LZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../funkinlzpak/funkinlzpak')

def tim4(im, vram):
    """RGBA image with at most 15 colours to a 4bpp TIM"""
    a = np.asarray(im); h, w = a.shape[:2]; c = a[..., :3].astype(int) // 8; v = c[..., 0] | c[..., 1] << 5 | c[..., 2] << 10 | 0x8000; v[a[..., 3] < 128] = 0
    u = [0] + [x for x in np.unique(v) if x]; assert len(u) <= 16, len(u)
    ix = np.searchsorted(np.array(u), v); p = (ix[:, 0::2] | ix[:, 1::2] << 4).astype(np.uint8)
    x, y, px, py = vram
    return struct.pack('<IIIHHHH16H', 0x10, 8, 44, px, py, 16, 1, *(u + [0] * (16 - len(u)))) + struct.pack('<IHHHH', 12 + p.size, x, y, w // 4, h) + p.tobytes()
def lz(b):
    d = '/tmp/fnfimport-lz/'; os.makedirs(d, exist_ok=True); n = d + hashlib.md5(b).hexdigest()
    if not os.path.exists(n + '.lz'):
        open(n, 'wb').write(b); subprocess.run([LZ, n + '.tmp%d' % os.getpid(), n], check=True); os.replace(n + '.tmp%d' % os.getpid(), n + '.lz'); os.remove(n)
    return open(n + '.lz', 'rb').read()

def shrink(im, t):
    """box-average by t source pixels a texel (any number); returns rgb, mask, crop offset in texels"""
    if t == 1: a = np.asarray(im, np.float64); m = a[..., 3] > 127; rgb = a[..., :3] * m[..., None]
    else:
        n = math.ceil(im.width / t), math.ceil(im.height / t); a = np.asarray(im, np.float64).copy(); a[..., :3] *= a[..., 3:] / 255
        c = Image.new('RGBA', (math.ceil(n[0] * t), math.ceil(n[1] * t))); c.paste(Image.fromarray(a.round().astype(np.uint8), 'RGBA'))
        q = np.asarray(c.resize(n, Image.BOX, (0, 0, n[0] * t, n[1] * t)), np.float64); m = q[..., 3] > 115; rgb = np.zeros(m.shape + (3,)); rgb[m] = (q[m][:, :3] / q[m][:, 3:] * 255).clip(0, 255)
    ys, xs = np.where(m)
    if not len(ys): return np.zeros((2, 2, 3)), np.ones((2, 2), bool) & False, 0, 0
    y0, y1, x0, x1 = ys.min(), ys.max() + 1, xs.min(), xs.max() + 1
    return rgb[y0:y1, x0:x1], m[y0:y1, x0:x1], x0, y0

def even(n, k): return sorted({round(i * (n - 1) / (k - 1)) for i in range(k)}) if n > 1 else [0]
def pick(name, n):
    """which of n game frames to keep, and how many 1/24 s each one lasts"""
    if name.startswith('sing') and name.endswith('miss'): return ([min(3, n - 1), n - 1] if n > 1 else [0]), 4
    if name.startswith('sing'): return sorted({0, min(2, n - 1), min(n - 1, 12)}), 2
    if name.startswith('dance'): k = even(n, 5) if n < 9 else [0, 2, 4, 7, n - 1]; return k, 3 if n >= 9 else 2
    if name == 'idle' and n > 5: k = even(min(n, 16), 7); return k, 2
    if n <= 4: return list(range(n)), 3
    k = even(n, 6 if n < 40 else 8); return k, max(1, round(n / len(k)))

def pack(path, char, feet, vram, focus, icon=0, flags=0, scale=1, names=None, S=4, X0=0, Y0=0, tex=None, preview=None):
    """names: animation names the character needs; None is everything that ANIMS knows. Returns the size"""
    want = {}
    for i, alts in enumerate(ANIMS):
        n = next((a for a in alts if a in char.an and (names is None or a in names)), None)
        if n: want[i] = n
    got = {}; used = {}
    for n in dict.fromkeys(want.values()):
        f = char.frames(n)
        if not f: continue
        ks, spd = pick(n, len(f)); spd = max(1, round(spd * 24 / char.fps(n))); used[n] = [(n, f[k]) for k in ks], spd
        for k in ks:
            if (n, f[k]) not in got: got[n, f[k]] = char.draw(n, f[k], feet, scale)
    # texture size: one texel for each PS1 pixel, or the art's own pixels for pixel art, or less if it wouldn't fit a page
    kk = char.scale * scale; base = tex or (S / kk if not char.pixel else 1)
    big = max(max(g[0].width, g[0].height) for g in got.values()) / 250; base = max(base, big)
    out = {}; same = {}
    for k, (im, x, y, z) in got.items():
        rgb, m, tx, ty = shrink(im, base); u = base * z / S
        out[k] = rgb, m, (x - X0) / S + tx * u, (y - Y0) / S + ty * u, u
    pal = palette(np.concatenate([o[0][o[1]] for o in out.values()]), 15)
    ref = (feet[0] - X0) / S, (feet[1] - Y0) / S; frames = b''; data = b''; idx = {}; raw = 0; uniq = {}; prev = []
    for k, (rgb, m, x, y, u) in out.items():
        h, w = m.shape; im = Image.new('RGBA', ((w + 15) // 16 * 16, h + (h & 1))); im.paste(quant(rgb, m, 15, pal), (0, 0)); t = tim4(im, vram); raw = max(raw, len(t)); prev.append(im)
        if t not in uniq:
            z = lz(t); uniq[t] = len(data); data += z + b'\0' * (-len(z) % 4)
        idx[k] = len(idx)
        frames += struct.pack('<HHhhHHI', w, h, round((x - ref[0]) * 4), round((y - ref[1]) * 4), round(w * u * 4), round(h * u * 4), uniq[t])
    scripts = b''; table = b''
    pos = {}
    for n, (ks, spd) in used.items():
        pos[n] = spd, len(scripts); scripts += bytes(idx[k] for k in ks) + bytes([0xFD, 1])
    for i in range(len(ANIMS)):
        s = pos.get(want.get(i)); table += struct.pack('<BBH', *(s[0], 0, s[1]) if s else (0, 0, 0xFFFF))
    scripts += b'\0' * (-len(scripts) % 4); H = 40
    fx, fy, zoom = focus
    if len(idx) > 250: raise ValueError('too many frames')
    dance = any(a in char.an for a in ('danceLeft', 'danceRight')) and 'idle' not in char.an
    hd = struct.pack('<4sHHhhHBBIIIII', b'MCH1', len(idx), len(ANIMS), round((fx - X0) / S - ref[0]), round((fy - Y0) / S - ref[1]), round(zoom * 1024), icon, flags | (1 if dance else 0), raw,
                     H, H + len(frames), H + len(frames) + len(table), H + len(frames) + len(table) + len(scripts)) + struct.pack('<hh', round(ref[0]), round(ref[1]))
    b = hd.ljust(H, b'\0') + frames + table + scripts + data; open(path, 'wb').write(b)
    if preview:
        cw, ch = max(i.width for i in prev), max(i.height for i in prev); c = 12; sh = Image.new('RGB', (cw * c, ch * math.ceil(len(prev) / c)), (98, 110, 140))
        for i, im in enumerate(prev): sh.paste(im, (i % c * cw, i // c * ch), im)
        sh.save(preview)
    return len(b), len(idx), raw
