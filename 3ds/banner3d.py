"""Makes the 3D HOME Menu banner: the speakers from the title screen as a model, with the logo above.

usage: banner3d.py gfDanceTitle.png logoBumpin.png BANNERTOOL_CGFX OUT.cgfx [PREVIEW.png]
  BANNERTOOL_CGFX is a decompressed flat banner from bannertool (256x128). The model, the picture and the box around
  the model are replaced, and everything else in it (material, bone, scene settings) stays as it is.
The model is stored already turned and sorted from back to front, so it needs no depth buffer or animation.
"""
import struct, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
GF, LOGO, TPL, OUT = sys.argv[1:5]
S = 256                                     # atlas size
atlas = Image.new('RGBA', (S, S))
def rect(img, quad, w, h):                  # quad TL TR BR BL -> upright picture
    (a, b, c, d) = quad
    M = []
    for (x, y), (u, v) in zip([(0, 0), (w*4, 0), (w*4, h*4), (0, h*4)], quad):
        M += [[x, y, 1, 0, 0, 0, -u*x, -u*y], [0, 0, 0, x, y, 1, -v*x, -v*y]]
    k = np.linalg.solve(np.array(M, float), np.array([q for p in quad for q in p], float))
    return img.transform((w*4, h*4), Image.PERSPECTIVE, list(k), Image.BICUBIC)
gf = Image.open(GF).convert('RGBA')
# main front: the legs cover the upper half, so the lower half is used twice
FW, FH = 124, 112
QM = [(184, 285), (554, 285), (561, 630), (171, 630)]
front = rect(gf, QM, FW, FH).convert('RGB')
w4, h4 = front.size; mid = h4 // 2
low = front.crop((0, mid, w4, h4))
front.paste(low.transpose(Image.FLIP_TOP_BOTTOM), (0, 0))
QS = [(587, 402), (713, 433), (699, 629), (571, 629)]
side = rect(gf, QS, 60, 100).convert('RGB')

def ell(cx, cy, rx, ry, n=2.0, N=28):       # superellipse, unit panel coordinates, y down
    t = np.linspace(0, 2*np.pi, N, endpoint=False); c, s = np.cos(t), np.sin(t)
    return np.stack([cx+rx*np.sign(c)*abs(c)**(2/n), cy+ry*np.sign(s)*abs(s)**(2/n)], 1)
def bbox_dark(img, x0, x1, y0, y1): pass
def shade(img, cones):                      # light from above: the top of a bowl is dark, the bottom light
    a = np.asarray(img).astype(float); H, W = a.shape[:2]; y, x = np.mgrid[0:H, 0:W]; x = x/W; y = y/H
    for (cx, cy, rx, ry, n, ix, iy, irx, iry) in cones:
        d = (abs((x-cx)/rx)**n + abs((y-cy)/ry)**n)**(1/n); m = d < 1
        f = 1 + 0.75*np.clip((y-cy)/ry, -1, 1)*np.clip(d, 0, 1)
        a[m] = a[m]*f[m][:, None] + (8*np.clip((y-cy)/ry, 0, 1)*d)[m][:, None]
        e = np.hypot((x-ix)/irx, (y-iy)/iry); m = e < 1
        g = np.clip(1.15 - np.hypot((x-ix)/irx+.3, (y-iy)/iry+.45), 0, 1)
        a[m] += (np.array([70, 68, 88])*g[..., None])[m]
    return Image.fromarray(a.clip(0, 255).astype('uint8'))
def uv(q, p):                               # sheet pixel -> panel coordinates
    M = []
    for (x, y), (u, v) in zip(q, [(0, 0), (1, 0), (1, 1), (0, 1)]):
        M += [[x, y, 1, 0, 0, 0, -u*x, -u*y], [0, 0, 0, x, y, 1, -v*x, -v*y]]
    k = np.linalg.solve(np.array(M, float), np.array([0, 0, 1, 0, 1, 1, 0, 1], float))
    x, y = p; w = k[6]*x+k[7]*y+1
    return (k[0]*x+k[1]*y+k[2])/w, (k[3]*x+k[4]*y+k[5])/w
def cone(q, box, cap, n):
    c = uv(q, ((box[0]+box[2])/2, (box[1]+box[3])/2)); x0 = uv(q, (box[0], (box[1]+box[3])/2))[0]; x1 = uv(q, (box[2], (box[1]+box[3])/2))[0]
    y0 = uv(q, ((box[0]+box[2])/2, box[1]))[1]; y1 = uv(q, ((box[0]+box[2])/2, box[3]))[1]
    i = uv(q, ((cap[0]+cap[2])/2, (cap[1]+cap[3])/2)); s = (x1-x0)/(box[2]-box[0]); t = (y1-y0)/(box[3]-box[1])
    return ((x0+x1)/2, (y0+y1)/2, (x1-x0)/2, (y1-y0)/2, n, i[0], i[1], (cap[2]-cap[0])/2*s, (cap[3]-cap[1])/2*t)
C2 = cone(QM, (223, 473, 518, 610), (321, 519, 439, 581), 3.4)
C1 = (C2[0], 1-C2[1]) + C2[2:6] + (1-C2[6],) + C2[7:]
D1 = cone(QS, (609, 427, 693, 522), (627, 467, 653, 498), 2.0)
D2 = cone(QS, (596, 529, 680, 626), (613, 570, 639, 601), 2.0)
MAIN, SIDE = [C1, C2], [D1, D2]
front = shade(front, MAIN); side = shade(side, SIDE)
def put(img, x, y, w, h): atlas.paste(img.convert('RGBA').resize((w, h), Image.LANCZOS), (x, y)); return (x+.5, y+.5, w-1, h-1)
L = Image.open(LOGO).convert('RGBA').crop((904, 0, 1843, 703)); L = L.crop(L.getbbox())
lw = 176; lh = round(L.height*lw/L.width)
R_front = put(front, 0, 0, FW, FH); R_side = put(side, 128, 0, 60, 100)
def plain(w, h, col):                       # the cabinet's own colour with the drawing's black outline
    im = Image.new('RGB', (w*4, h*4), col); ImageDraw.Draw(im).rectangle((0, 0, w*4-1, h*4-1), outline=(0, 0, 0), width=7); return im
base = np.array(gf.getpixel((200, 460))[:3], float)
R_wall = put(plain(30, 50, tuple((base*.62).astype(int))), 192, 0, 30, 50)
R_top = put(plain(30, 50, tuple((base*1.45).clip(0, 255).astype(int))), 224, 0, 30, 50)
R_logo = (0.5, 118.5, lw-1, lh-1); atlas.paste(L.resize((lw, lh), Image.LANCZOS), (0, 118))
assert 118+lh <= S, lh
# spread colours under the transparent edge, so that filtering brings in no black
a = np.asarray(atlas).astype(float); rgb = a[..., :3]*(a[..., 3:] > 0); w = (a[..., 3] > 0).astype(float)
for _ in range(4):
    b = sum(np.roll(rgb, s, (0, 1)) for s in ((0, 1), (0, -1), (1, 0), (-1, 0))); c = sum(np.roll(w, s, (0, 1)) for s in ((0, 1), (0, -1), (1, 0), (-1, 0)))
    m = (w == 0) & (c > 0); rgb[m] = b[m]/c[m][:, None]; w[m] = 1
atlas = Image.fromarray(np.dstack([rgb, a[..., 3]]).clip(0, 255).astype('uint8'), 'RGBA')

V, I = [], []
def vert(p, r, u, v): V.append((*p, (r[0]+r[2]*u)/S, 1-(r[1]+r[3]*v)/S)); return len(V)-1
def rot(yaw, pitch=0):
    y, p = np.radians([yaw, pitch]); return np.array([[1, 0, 0], [0, np.cos(p), -np.sin(p)], [0, np.sin(p), np.cos(p)]]) @ np.array([[np.cos(y), 0, np.sin(y)], [0, 1, 0], [-np.sin(y), 0, np.cos(y)]])
EYE = np.array([0, 0, 60.])
def tri(a, b, c):
    A, B, C = (np.array(V[k][:3]) for k in (a, b, c)); n = np.cross(B-A, C-A)
    if n @ (EYE-A) > 1e-6: I.extend((a, b, c))
def cabinet(W, H, D, pos, yaw, r, cones, depth, mirror=False):
    G = rot(-24, 13); T = G @ rot(yaw)
    def P(x, y, z): return T @ np.array([x, y, z]) + G @ np.array(pos)   # origin: middle of the front's bottom edge
    def quad(ps, rr):
        k = [vert(P(*p), rr, *t) for p, t in zip(ps, ((0, 1), (1, 1), (1, 0), (0, 0)))]; tri(k[0], k[1], k[2]); tri(k[0], k[2], k[3])
    quad([(W/2, 0, 0), (W/2, 0, -D), (W/2, H, -D), (W/2, H, 0)], R_wall); quad([(-W/2, 0, -D), (-W/2, 0, 0), (-W/2, H, 0), (-W/2, H, -D)], R_wall)
    quad([(-W/2, H, 0), (W/2, H, 0), (W/2, H, -D), (-W/2, H, -D)], R_top)
    def F(q, z): u, v = q; return vert(P(((1-u) if mirror else u)*W-W/2, (1-v)*H, z), r, u, v)
    t3 = (lambda a, b, c: tri(a, c, b)) if mirror else tri
    rims = []
    for (cx, cy, rx, ry, n, ix, iy, irx, iry) in cones:
        N = 28; out = ell(cx, cy, rx, ry, n, N); inn = ell(ix, iy, irx, iry, 2, N); dome = ell(ix, iy, irx*.55, iry*.55, 2, N)
        a = [F(q, 0) for q in out]; b = [F(q, -depth) for q in inn]; c = [F(q, -depth*.45) for q in dome]; m = F((ix, iy), -depth*.3)
        def ring(o, i):
            for k in range(N): l = (k+1) % N; t3(o[k], i[k], i[l]); t3(o[k], i[l], o[l])
        ring(a, b); ring(b, c)
        for k in range(N): t3(c[k], m, c[(k+1) % N])
        rims.append((cx, cy, out, a))
    # the front with holes: each cone in its own half
    split = [0, (cones[0][1]+cones[1][1])/2, 1]
    for j, (cx, cy, out, a) in enumerate(rims):
        y0, y1 = split[j], split[j+1]; N = len(out); edge = []
        for q in out:
            d = q-np.array([cx, cy]); s = min([((1 if d[0] > 0 else 0)-cx)/d[0]] if abs(d[0]) > 1e-9 else [9e9]); t = ((y1 if d[1] > 0 else y0)-cy)/d[1] if abs(d[1]) > 1e-9 else 9e9
            e = np.array([cx, cy])+d*min(s, t); edge.append(e)
        for corner in ((0, y0), (1, y0), (1, y1), (0, y1)):   # move the closest point to each corner
            k = min(range(N), key=lambda i: np.hypot(*(edge[i]-corner))); edge[k] = np.array(corner, float)
        e = [F(q, 0) for q in edge]
        for k in range(N): l = (k+1) % N; t3(e[k], a[k], a[l]); t3(e[k], a[l], e[l])
W, H, D = 7.0, 6.2, 4.6; Y = -7.6; w, h = 2.75, 4.35
cabinet(w, h, 3.0, (-W/2-w/2-.05, 0, -.7), -16, R_side, SIDE, .55, True)
cabinet(W, H, D, (0, 0, 0), 0, R_front, MAIN, 1.0)
cabinet(w, h, 3.0, (W/2+w/2+.05, 0, -.7), 16, R_side, SIDE, .55)
xs = [v[0] for v in V]; ys = [v[1] for v in V]; cx = (min(xs)+max(xs))/2; V[:] = [(v[0]-cx, v[1]-min(ys)+Y, *v[2:]) for v in V]
top = max(v[1] for v in V)
LW = 9.4; LH = LW*lh/lw; ly = top-.55
k = [vert((x*LW/2, ly+y*LH, 1.2), R_logo, (x+1)/2, 1-y) for x, y in ((-1, 0), (1, 0), (1, 1), (-1, 1))]; tri(k[0], k[1], k[2]); tri(k[0], k[2], k[3])
used = sorted(set(I)); mp = {o: n for n, o in enumerate(used)}; V = [V[u] for u in used]; I = [mp[i] for i in I]
lo = np.min([v[:3] for v in V], 0); hi = np.max([v[:3] for v in V], 0); print(len(V), 'vertices', len(I)//3, 'triangles, box', lo.round(2), hi.round(2))

c = bytearray(open(TPL, 'rb').read()); assert len(c) == 71040 and c[0x14f8:0x14fc] == b'IMAG'
def u32(o): return struct.unpack_from('<I', c, o)[0]
def w32(o, v): struct.pack_into('<I', c, o, v)
assert (u32(0xe08), u32(0xe10), u32(0xe48), u32(0xe58), u32(0x1024), u32(0x1028), u32(0x1030), u32(0x1040), u32(0x105c)) == (0x1401, 6, 80, 20, 128, 256, 0x8033, 4, 16)
ib = struct.pack(f'<{len(I)}H', *I); vb = b''.join(struct.pack('<5f', *v) for v in V)
px = np.asarray(atlas)[..., ::-1]; T = bytearray()       # RGBA8, stored A B G R, in 8x8 tiles, picture upright as bannertool does
for ty in range(0, S, 8):
    for tx in range(0, S, 8):
        for i in range(64):
            x = (i & 1) | (i >> 1 & 2) | (i >> 2 & 4); y = (i >> 1 & 1) | (i >> 2 & 2) | (i >> 3 & 4); T += bytes(px[ty+y, tx+x])
d = bytearray(c[:0x1500]); o_i = len(d); d += ib
while len(d) % 16: d.append(0)
o_v = len(d); d += vb
while len(d) % 128: d.append(0)
o_t = len(d); d += T
c = d
w32(0xe08, 0x1403); w32(0xe10, len(ib)); w32(0xe14, o_i-0xe14); w32(0xe48, len(vb)); w32(0xe4c, o_v-0xe4c)
for q in (0x1024, 0x1028, 0x1048, 0x104c): w32(q, S)
w32(0x1030, 0x1401); w32(0x1040, 0); w32(0x1050, len(T)); w32(0x1054, o_t-0x1054); w32(0x105c, 32)
struct.pack_into('<3f', c, 0xd98, *((lo+hi)/2)); struct.pack_into('<3f', c, 0xdc8, *(hi-lo))
w32(0xc, len(c)); w32(0x14fc, len(c)-0x14f8)
assert len(c) <= 0x80000
open(OUT, 'wb').write(c); print(len(c), 'bytes')
