"""Results screen: the pictures, the animations of each rank, the texts and the sounds (read by src/results/results.c).
usage: results.py ASSETS_DIR LOOSE_DIR ISO_DIR SRC_DIR [--preview DIR] [rank file...]"""
import sys, os, json, struct, math, subprocess, glob
from concurrent.futures import ProcessPoolExecutor
import xml.etree.ElementTree as ET
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from PIL import Image, ImageDraw
from common import palette, quant
from atlas import Atlas
from chr import lz
W, H = 320, 240
# The game's screen is 1280x720. The characters keep their shape and stand on the bottom, the box with the numbers is made taller.
CHAR = (.25, .25, 0, 60); TOP = (.25, .25, 0, 0); BOX = (.262, .325, 0, 240 - 720 * .325)

def shrink(im, x, y, how):
    """draws a picture with its corner at (x, y) of the game's screen: returns an RGBA array of the PS1's screen's size"""
    sx, sy, ox, oy = how; a = np.asarray(im, np.float64).copy(); a[..., :3] *= a[..., 3:] / 255
    X, Y = x * sx + ox, y * sy + oy; fx, fy = math.floor(X), math.floor(Y); px, py = (X - fx) / sx, (Y - fy) / sy
    w, h = math.ceil((px + im.width) * sx), math.ceil((py + im.height) * sy); ix, iy = math.ceil(px), math.ceil(py)
    c = Image.new('RGBA', (ix + math.ceil(w / sx) + 2, iy + math.ceil(h / sy) + 2)); c.paste(Image.fromarray(a.round().astype(np.uint8), 'RGBA'), (ix, iy))
    q = c.resize((w, h), Image.BOX, (ix - px, iy - py, ix - px + w / sx, iy - py + h / sy)); o = Image.new('RGBA', (W, H)); o.paste(q, (fx, fy)); return np.asarray(o)
def solid(a, cut=120):
    a = a.astype(np.float64); m = a[..., 3] > cut; rgb = np.zeros(m.shape + (3,)); rgb[m] = (a[m][:, :3] / a[m][:, 3:] * 255).clip(0, 255); return rgb, m

def spar(path, prefix=''):
    """frames of a Sparrow atlas: (picture, x, y) in the frame"""
    im = Image.open(path + '.png').convert('RGBA'); o = []
    for t in ET.parse(path + '.xml').getroot():
        if t.tag != 'SubTexture' or not t.get('name').startswith(prefix): continue
        g = lambda k: int(t.get(k) or 0); o.append((im.crop((g('x'), g('y'), g('x') + g('width'), g('y') + g('height'))), -g('frameX'), -g('frameY')))
    return o

# ---- the animations of the ranks: file: [(atlas, corner, scale, first frame, last + 1, frame to go back to, start in 1/24 s)], back to front
RANKS = {
 # his PERFECT ends with the twirl: the part in the bed that comes after it in the game is left out
 'BFP': [('bf/resultsPERFECT/bed', (403, -305), 1, 150, 181, 171, 0)],
 'BFE': [('bf/resultsEXCELLENT', (560.85, -410.35), 1, 0, 260, 29, 0)],
 'BFG': [('bf/resultsGREAT/gf', (563.36, -123.19), .93, 0, 44, 9, 6), ('bf/resultsGREAT/bf', (655.3, -247.95), .93, 0, 39, 15, 0)],
 'BFO': [('bf/resultsGOOD/resultGirlfriendGOOD', (629, 323), 1, 0, 0, 9, 22), ('bf/resultsGOOD/bf', (645.4, -214.8), 1, 0, 74, 14, 0)],
 'BFL': [('bf/resultsSHIT', (570.5, -390.5), 1, 0, 319, 149, 0)],
 'PCP': [('pico/resultsPERFECT', (-169.5, -219), .88, 0, 400, 91, 0)],
# Pico's GREAT and GOOD stand a little more to the right than in the game, or the box would hide more of him
 'PCG': [('pico/resultsGREAT', (290, -265), 1.25, 0, 177, 46, 0)],
 'PCO': [('pico/resultsGOOD', (-90, -120), 1.25, 0, 216, 41, 0)],
 'PCL': [('pico/resultsSHIT', (-50, 60), 1, 0, 174, 0, 0)],
}
def atlas(p):
    d = f'{A}/shared/images/resultScreen/results-{p}/'
    if os.path.exists(d + 'spritemap1.json'): return Atlas(d + 'Animation.json', d + 'spritemap1.json', d + 'spritemap1.png')
    return Atlas(f'{L}/Animation (142).json', f'{L}/spritemap1 (143).json', f'{L}/spritemap1 (144).png')
_c = {}
def draw(j):
    p, off, scale, f, box = j
    if p not in _c: _c[p] = atlas(p)
    try: im, x, y = _c[p].frame(f)
    except ValueError: return None
    if box is None: return x, y, x + im.width, y + im.height
    # scaled around the middle of the box that holds every frame
    mx, my = (box[2] - box[0]) / 2, (box[3] - box[1]) / 2; X = off[0] + mx + (x - box[0] - mx) * scale; Y = off[1] + my + (y - box[1] - my) * scale
    return shrink(im, X, Y, (CHAR[0] * scale, CHAR[1] * scale, X * CHAR[0] * (1 - scale) + CHAR[2], Y * CHAR[1] * (1 - scale) + CHAR[3]))

class Layer:
    def __init__(s, frames, loop, start, z, vram, clut, pal=None, cut=120):
        """frames: one screen (or None) for each 1/24 s"""
        s.loop, s.start, s.z, s.vram, s.clut = loop, start, z, vram, clut; s.fr = []; s.seq = []; ids = {}
        q = [solid(f, cut) if f is not None else (np.zeros((H, W, 3)), np.zeros((H, W), bool)) for f in frames]
        if pal is None: pal = palette(np.concatenate([r[m] for r, m in q[::max(1, len(q) // 24)]] + [q[-1][0][q[-1][1]]]), 15)
        s.pal = [0] + [int(v[0]) | int(v[1]) << 5 | int(v[2]) << 10 | 0x8000 for v in np.clip(pal[0] / 8 + .5, 0, 31).astype(int)]; s.pal += [0] * (16 - len(s.pal)); done = {}
        for (r, m), f in zip(q, frames):
            k = id(f)
            if k not in done:
                ys, xs = np.where(m)
                if not len(ys): done[k] = s.add(ids, 0, 0, np.zeros((2, 4), int))
                else:
                    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1; im = np.asarray(quant(r[y0:y1, x0:x1], m[y0:y1, x0:x1], 15, pal)); v = im[..., :3].astype(int) // 8; v = v[..., 0] | v[..., 1] << 5 | v[..., 2] << 10 | 0x8000
                    ix = np.zeros(v.shape, int); 
                    for i, c in enumerate(s.pal[1:], 1): ix[(v == c) & (im[..., 3] > 0) & (ix == 0)] = i
                    ix = np.pad(ix, ((0, 0), (0, -ix.shape[1] % 4))); done[k] = s.add(ids, x0, y0, ix)
            s.seq.append(done[k])
        assert len(s.fr) < 256, len(s.fr)
    def add(s, ids, x, y, ix):
        k = x, y, ix.shape, ix.tobytes()
        if k not in ids: ids[k] = len(s.fr); s.fr.append((x, y, ix))
        return ids[k]
    def image(s, t):
        o = np.zeros((H, W, 4), np.uint8); x, y, ix = s.fr[s.seq[t]]; p = np.array([[(c & 31) * 8, (c >> 5 & 31) * 8, (c >> 10 & 31) * 8, 255 if c else 0] for c in s.pal], np.uint8)[ix]
        im = Image.fromarray(o); im.paste(Image.fromarray(p), (int(x), int(y))); return im
def res(layers, path):
    """.res file: a table of layers, their frames and the frame of each 1/24 s"""
    head = 8 + 64 * len(layers); body = b''; tab = b''; pos = {}
    for l in layers:
        fr = b''; o1 = head + len(body); body2 = b''; o2 = o1 + 12 * len(l.fr); sq = bytes(l.seq); o3 = o2 + len(sq); o3 += -o3 % 4
        for x, y, ix in l.fr:
            z = lz((ix[:, 0::2] | ix[:, 1::2] << 4).astype(np.uint8).tobytes()); fr += struct.pack('<hhHHI', x, y, ix.shape[1], ix.shape[0], o3 + len(body2)); body2 += z + b'\0' * (-len(z) % 4)
        body += (fr + sq).ljust(o3 - o1, b'\0') + body2
        tab += struct.pack('<HhhhHHHHHHII', len(l.seq), l.loop, l.start, l.z, *l.vram, *l.clut, o1, o2) + struct.pack('<16H', *l.pal) + b'\0' * 4
    b = b'RES1' + struct.pack('<I', len(layers)) + tab + body; open(path, 'wb').write(b); return len(b)

VR = [((320, 0), (448, 0)), ((320, 256), (448, 256))]
def rank(name, ex):
    ls = []
    for i, (p, off, scale, a, b, loop, start) in enumerate(RANKS[name]):
        n_slow = name == 'BFP'; d = f'{A}/shared/images/resultScreen/results-{p}'
        if os.path.exists(d + '.xml'): fr = [shrink(im, off[0] + x, off[1] + y, CHAR) for im, x, y in spar(d)]; a, b = 0, len(fr); st = 1
        else:
            N = atlas(p); N = N._len(N.root); bb = [v for v in ex.map(draw, [(p, off, scale, f, None) for f in range(N)], chunksize=8) if v]; bb = min(v[0] for v in bb), min(v[1] for v in bb), max(v[2] for v in bb), max(v[3] for v in bb)
            st = 2; ks = sorted(set(range(a, loop, st)) | set(range(loop, b, st))); q = dict(zip(ks, ex.map(draw, [(p, off, scale, f, bb) for f in ks], chunksize=4))); fr = []; cur = None
            for f in range(a, b): cur = q.get(f, cur); fr += [cur] * (2 if n_slow and f >= loop else 1)
        ls.append(Layer(fr, loop - a, start, i, VR[i][0] + VR[i][1], (320 + 16 * i, 508)))
    return ls

# ---- the box, the titles and the still pictures
def ui():
    R = f'{A}/shared/images/resultScreen/'; ls = []
    def anim(name, prefix, x, y, how, start, vram, clut, keep, step=1):
        fr = [shrink(im, x + a, y + b, how) for im, a, b in spar(R + name, prefix)][:keep]
        for i in range(len(fr)): fr[i] = fr[i - i % step]
        return Layer(fr, -1, start, 0, vram, (320 + 16 * clut, 509))
    ls.append(anim('soundSystem', 'sound system', -15, -180, BOX, 8, (576, 0, 640, 0), 0, 24))
    ls.append(anim('results', 'results instance 1', -200, -10, TOP, 6, (704, 0, 704, 48), 1, 99))
    ls.append(anim('ratingsPopin', 'Categories', -135, 135, BOX, 21, (768, 0, 768, 256), 2, 99))
    ls.append(anim('scorePopin', 'tally score', -180, 515, BOX, 36, (704, 96, 704, 144), 3, 20))
    return ls
class Pages:
    """still pictures, packed into 256x256 pages of 16 colours; each group has its own colours"""
    def __init__(s): s.px = [np.zeros((256, 256), int) for _ in range(4)]; s.cur = [0, 0, 0]; s.row = 0; s.spr = []; s.pal = []; s.base = {}
    def group(s, name, ims):
        s.base[name] = len(s.spr); q = [solid(np.asarray(i)) for i in ims]; pal = palette(np.concatenate([r[m] for r, m in q]), 15); c = np.clip(pal[0] / 8 + .5, 0, 31).astype(int)
        s.pal.append([0] + [int(v[0]) | int(v[1]) << 5 | int(v[2]) << 10 | 0x8000 for v in c] + [0] * (15 - len(c)))
        for r, m in q:
            for x0 in range(0, m.shape[1], 240):
                rr, mm = r[:, x0:x0 + 240], m[:, x0:x0 + 240]; h, w = mm.shape; ix = np.zeros((h, w), int)
                if mm.any(): ix[mm] = 1 + (((rr[mm][:, None] - pal[0][None]) * pal[1]) ** 2).sum(2).argmin(1) if len(pal[0]) else 0
                p, x, y = s.cur
                if x + w > 256: x, y, s.row = 0, y + s.row, 0
                if y + h > 256: p, x, y, s.row = p + 1, 0, 0, 0
                s.px[p][y:y + h, x:x + w] = ix; s.row = max(s.row, h); s.cur = [p, x + w, y]; s.spr.append((p, len(s.pal) - 1, x, y, w, h))
def still(im, sx, sy, x=0, y=0, w=0, h=0):
    """a picture in a frame of w x h, at (x, y)"""
    c = Image.new('RGBA', (w or im.width, h or im.height)); c.paste(im, (x, y)); a = shrink(c, 0, 0, (sx, sy, 0, 0)) if c.width * sx <= W else None
    return Image.fromarray(a[:math.ceil(c.height * sy), :math.ceil(c.width * sx)])
FONT = 'AaBbCcDdEeFfGgHhiIJjKkLlMmNnOoPpQqRrSsTtUuVvWwXxYyZz:1234567890().-'
def pages():
    R = f'{A}/shared/images/resultScreen/'; P = Pages(); op = lambda n: Image.open(R + n + '.png').convert('RGBA'); names = ['ZERO', 'ONE', 'TWO', 'THREE', 'FOUR', 'FIVE', 'SIX', 'SEVEN', 'EIGHT', 'NINE']
    d = [spar(R + 'score-digital-numbers', n + ' DIGITAL') for n in names]; off = spar(R + 'score-digital-numbers', 'DISABLED'); f = lambda t: still(t[0], BOX[0], BOX[1], t[1], t[2], 95, 125)
    P.group('SCORE', [f(v[-1]) for v in d] + [f(v[0]) for v in d] + [f(off[0])])
    P.group('TALLY', [still(spar(R + 'tallieNumber', f'{i} small')[0][0], BOX[0], BOX[1], 0, 0, 36, 43) for i in range(10)])
    C = R + 'clearPercent/clearPercent'
    P.group('CLEAR', [Image.fromarray(np.asarray(still(op('clearPercent/clearPercentText'), .25, .25)))] + [still(t[0], .25, .25, t[1], t[2], 88, 92) for s in ('Left', 'Right') for i in range(10) for t in spar(C + 'Number' + s, f'number {i} 0')[:1]])
    P.group('SMALL', [still(op('clearPercent/clearPercentTextSmall'), .32, .32)] + [still(t[0], .32, .32, t[1], t[2], 40, 46) for i in range(10) for t in spar(C + 'NumberSmall', f'number {i} 0')[:1]])
    P.group('DIFF', [still(op('diff_' + n), .28, .28) for n in ('easy', 'normal', 'hard', 'erect', 'nightmare')])
    fo = op('tardlingSpritesheet'); P.group('FONT', [still(fo.crop((i % 10 * 49, i // 10 * 61, i % 10 * 49 + 49, i // 10 * 61 + 61)), .32, .32) for i in range(len(FONT))])
    names = ['LOSS', 'GOOD', 'GREAT', 'EXCELLENT', 'PERFECT']; hor = [still(op('rankText/rankScroll' + n), .25, .25) for n in names]; ver = [still(op('rankText/rankText' + n), .25, .25) for n in names]
    P.group('VERT', ver); first = len(P.spr); P.group('ROW', hor); P.row_w = [h.width for h in hor]
    return P

def titles():
    """the title of each song and of each week, and whose picture it gets"""
    sys.argv = ['weeks.py', A, L, ISO, SRC]; import weeks
    md = lambda s, v='': json.load(open(f'{A}/data/songs/{s}/{s}-metadata{"-" + v if v else ""}.json', encoding='utf-8-sig')); T = {}; P = set(); S = {}
    lv = {}
    for f in glob.glob(A + '/data/levels/*.json'):
        j = json.load(open(f)); lv.update({s: j['name'] for s in j['songs']})
    def add(k, s, v): m = md(s, v); T[k] = f"{m['songName']} by {m['artist']}"; S[k] = lv[s]
    for w, a in {1: ['bopeebo', 'fresh', 'dadbattle', 'tutorial'], 2: ['spookeez', 'south', 'monster'], 3: ['pico', 'philly-nice', 'blammed'], 4: ['satin-panties', 'high', 'milf'], 6: ['senpai', 'roses', 'thorns']}.items():
        for i, s in enumerate(a): add(f'StageId_{w}_{i + 1}', s, '')
    for w, a in weeks.WEEKS.items():
        for s in a[4]:
            k = f'StageId_M_{w}_{s.replace("-", "_")}'; add(k, s, a[5])
            if a[1].startswith('pico'): P.add(k)
    ok = lambda t: ''.join(c for c in t if c in FONT + ' ')
    return [(k, ok(T[k]), ok(S[k]), k in P) for k in T]

def common():
    ls = ui(); P = pages(); n = P.cur[0] + 1
    for i in range(n):
        l = Layer.__new__(Layer); l.loop = -1; l.start = 0; l.z = 0; l.vram = (832 + 64 * (i // 2), 256 * (i % 2), 0, 0); l.clut = (320, 510); l.pal = P.pal[0]; l.fr = [(0, 0, P.px[i])]; l.seq = [0]; ls.append(l)
    print('common.res', res(ls, ISO + '/results/common.res'), [len(l.fr) for l in ls], 'pages', n)
    h = '//Generated by tools/fnfimport/results.py\n' + '#define RES_FONT "%s"\n' % FONT + ''.join('#define SPR_%s %d\n' % (k, v) for k, v in P.base.items())
    h += 'static const u16 res_pal[%d][16] = {\n' % len(P.pal) + ''.join('\t{' + ', '.join('0x%04X' % c for c in p) + '},\n' for p in P.pal) + '};\n'
    h += 'static const struct { u8 page, pal, u, v, w, h; } res_spr[] = {\n' + ''.join('\t{%d, %d, %d, %d, %d, %d},\n' % t for t in P.spr) + '};\n'
    h += '//Rows of the name of the rank: they can have two pieces\nstatic const u16 res_row[5] = {%s};\n' % ', '.join(map(str, P.row_w))
    h += 'static const struct { u8 stage; boolean pico; const char *song, *week; } res_title[] = {\n' + ''.join('\t{%s, %s, "%s", "%s"},\n' % (k, 'true' if p else 'false', t, s) for k, t, s, p in titles()) + '};\n'
    os.makedirs(SRC + '/results', exist_ok=True); open(SRC + '/results/resultsart.h', 'w').write(h)
    if PV:
        o = Image.new('RGB', (W * 4, H * 2 + 512), (120, 160, 120))
        for i, t in enumerate((3, 7, 12, 20, 27, 34, 45, 90)):
            for l in ls[:4]:
                if t >= l.start: im = l.image(min(t - l.start, len(l.seq) - 1)); o.paste(im, (i % 4 * W, i // 4 * H), im)
        pal = np.array([[[(c & 31) * 8, (c >> 5 & 31) * 8, (c >> 10 & 31) * 8] for c in p] for p in P.pal], np.uint8)
        for p, c, x, y, w, h in P.spr: o.paste(Image.fromarray(pal[c][P.px[p][y:y + h, x:x + w]]), (p * 260 + x, H * 2 + y))
        o.save(PV + '/ui.png')

CHUNK = 13 * 2048 // 16 * 28    # samples; the music can only go back to the start of one
def music():
    """The loop gets up to 1% faster or slower to fit whole chunks. The file has the intro, the loop, and then enough of the loop again to end with a chunk."""
    for n in ('EXCELLENT', 'NORMAL', 'PERFECT', 'SHIT'):
        for p in ('', '-pico'):
            f = f'{L}/results{n}{p}'; pcm = lambda f: np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-i', f, '-ac', '2', '-ar', '44100', '-f', 's16le', '-'], check=True, capture_output=True).stdout, '<i2').reshape(-1, 2).astype(np.float64)
            loop = pcm(f + '.ogg'); intro = pcm(f + '-intro.ogg') if os.path.exists(f + '-intro.ogg') else np.zeros((0, 2)); k = round(len(loop) / CHUNK); r = len(loop) / (k * CHUNK); al = np.concatenate([intro, loop, loop])
            N = -(-int(len(intro) / r) // CHUNK) * CHUNK + k * CHUNK; at = np.arange(N) * r; i = at.astype(int); t = (at - i)[:, None]; q = lambda j: al[np.clip(j, 0, len(al) - 1)]; a, b, c, d = q(i - 1), q(i), q(i + 1), q(i + 2)
            o = b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)))   # cubic
            o = o.clip(-32768, 32767).round().astype('<i2'); D = f'{ISO}/music/results{n}{p}'; os.makedirs(D, exist_ok=True)
            subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 's16le', '-ac', '2', '-ar', '44100', '-i', '-', f'{D}/results.wav'], input=o.tobytes(), check=True)
            open(f'{D}/results{n}{p}.txt', 'w').write('2\n"results.wav" 1.0 0.0\n"results.wav" 0.0 1.0\nloop %d\n' % (N // CHUNK - k)); print(n + p, 'speed %.4f' % r, 'chunks', N // CHUNK, 'loop from', N // CHUNK - k, 'jump', np.abs(o[N - 1].astype(int) - o[N - 1 - k * CHUNK]) if N > k * CHUNK else '')
def sounds():
    find = lambda *n: next(f for k in n for f in (f'{L}/{k}.ogg', f'{A}/shared/sounds/{k}.ogg', f'{A}/preload/sounds/{k}.ogg') if os.path.exists(f))
    fs = [find('scrollMenu'), find('confirmMenu')]; print([os.path.basename(f) for f in fs])
    subprocess.run([HERE + '/../funkinsfxpak/funkinsfxpak', ISO + '/results/results.sfx', *fs], check=True); print('results.sfx', os.path.getsize(ISO + '/results/results.sfx'))

if __name__ == '__main__':
    args = [a for a in sys.argv[1:] if a[:2] != '--']; PV = args.pop(4) if '--preview' in sys.argv else None; A, L, ISO, SRC = args[:4]; ONLY = args[4:]
    os.makedirs(ISO + '/results', exist_ok=True)
    if not ONLY or 'COMMON' in ONLY: common()
    if not ONLY or 'SOUNDS' in ONLY: sounds()
    if not ONLY or 'MUSIC' in ONLY: music()
    with ProcessPoolExecutor(4) as ex:
        for n in RANKS:
            if ONLY and n not in ONLY: continue
            ls = rank(n, ex); size = res(ls, f'{ISO}/results/{n.lower()}.res'); print(n, size, [(len(l.fr), len(l.seq), max(i.shape[1] for _, _, i in l.fr), max(i.shape[0] for _, _, i in l.fr)) for l in ls], flush=True)
            if PV:
                o = Image.new('RGB', (W * 5, H * 2), (254, 204, 92))
                T = max(l.start + len(l.seq) for l in ls)
                for k in range(10):
                    t = k * (T - 1) // 9
                    for l in ls:
                        if t >= l.start:
                            u = t - l.start
                            if u >= len(l.seq): u = l.loop + (u - l.loop) % (len(l.seq) - l.loop)
                            im = l.image(u); o.paste(im, (k % 5 * W, k // 5 * H), im)
                o.save(f'{PV}/{n}.png')
