#!/usr/bin/env python3
"""Draws the cutscenes that the game plays on the stage itself, and saves them as videos for src/movie/movie.c

usage: scenes.py ASSETS VIDEOS ISO [--mkv DIR] [--preview DIR] [NAME...]
Times, places and sounds come from the game's own scripts (assets/scripts/songs and stages).
"""
import sys, os, json, math, subprocess, tempfile, functools
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
ARGV = sys.argv[1:]; OPT = {}
for o in ('--mkv', '--preview'):
    if o in ARGV: i = ARGV.index(o); OPT[o] = ARGV[i + 1]; del ARGV[i:i + 2]
A, VID, ISO, *NAMES = ARGV
sys.argv = ['weeks.py', A, '', ISO, '']
import weeks
from chars import Char, SparrowSrc, AnimateSrc, lib
from movies import encode
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from concurrent.futures import ProcessPoolExecutor
FPS = 24; OW, OH = 640, 360

# easing, as in Flixel
quadIO = lambda t: t * t * 2 if t < .5 else 1 - (t - 1) ** 2 * 2
quartIO = lambda t: t ** 4 * 8 if t < .5 else 1 - (t - 1) ** 4 * 8
expoOut = lambda t: 1 - 2 ** (-10 * t)
backOut = lambda t: 1 - (t - 1) ** 2 * (-2.70158 * (t - 1) - 1.70158)

class Tween:
    """a value that eases from one point to the next"""
    def __init__(self, v): self.v = v; self.k = []
    def to(self, t0, v, d=0, ease=lambda t: t): self.k.append((t0, v, d, ease)); return self
    def __call__(self, t):
        v = self.v
        for i, (t0, w, d, e) in enumerate(self.k):
            if t < t0: break
            end = min([t] + [k[0] for k in self.k[i + 1:i + 2]])
            f = 1 if d <= 0 or end >= t0 + d else e((end - t0) / d)
            v = tuple(a + (b - a) * f for a, b in zip(v, w)) if isinstance(v, tuple) else v + (w - v) * f
        return v

@functools.lru_cache(64)
def half(key):
    im = REG[key]; a = np.asarray(im, np.float32); a = np.dstack([a[..., :3] * a[..., 3:] / 255, a[..., 3:]])
    p = Image.fromarray(a.round().astype(np.uint8), 'RGBA'); return p, p.resize((max(1, (p.width + 1) // 2), max(1, (p.height + 1) // 2)), Image.BOX)
REG = {}

class Scene:
    def __init__(self, stage, chars, length):
        REG.clear(); OFF.clear(); half.cache_clear()
        st = json.load(open(f'{A}/data/stages/{stage}.json', encoding='utf-8-sig')); st['name'] = stage; self.len = length; self.st = st
        self.P = {p.get('name'): p for p in st['props']}; self.C = st['characters']; self.lay = []; self.sfx = []; self.black = Tween(0.)
        self.clear = tuple(bytes.fromhex(weeks.CLEAR.get(stage, '#000000')[1:])); self.dark = lambda t: 1; self.shake = lambda t: (0, 0)
        for where, g, c, r, items in reversed(weeks.STAGES[stage]):
            for n in items:
                if n in ('santa',): continue
                im, pos, f = weeks.prop_image(st, self.P, n.lstrip('+')); k = ('prop', n); REG[k] = im
                z = self.P.get(n, {}).get('zIndex') or (690 if n == 'spraycanPile' else 0)
                self.lay.append((z if where != 'mid' else 150, lambda t, k=k, p=pos: (k, p[0], p[1], 1), tuple(f), True))
        self.c = {k: Char(A, i, k == 'bf') for k, i in zip(('bf', 'dad', 'gf'), chars)}
        self.foc = {k: self.c[k].focus(self.C[k]['position'], self.C[k].get('cameraOffsets') or [0, 0], self.C[k].get('scale') or 1) for k in self.c}
        # where the character's own corner is
        self.pos = {k: (self.C[k]['position'][0] - c.w / 2 + c.g[0], self.C[k]['position'][1] - c.h + c.g[1]) for k, c in self.c.items()}
        self.cam = Tween(self.foc['dad']); self.zoom = Tween(st.get('cameraZoom') or 1); self.act = {}
    def char(self, k, plan, beats=None, dance=None, show=lambda t: True):
        """plan: [(time, animation)]; between them the character dances on the beat, once what it does has ended"""
        c = self.c[k]; ev = [(t, 0, a) for t, a in plan] + ([(b, 1, None) for b in beats] if beats else []); log = []; n = 0; end = -1
        for t, w, a in sorted(ev, key=lambda e: e[:2]):
            if w:
                if t < end or (log and log[-1][1] in ('lightCan',)): continue
                a = dance[n % len(dance)]; n += 1
            log.append((t, a)); end = t + len(c.frames(a)) / c.fps(a)
        def f(t):
            if not show(t): return None
            t0, a = [e for e in log if e[0] <= t + 1e-6][-1]; fr = c.frames(a); i = int((t - t0) * c.fps(a) + 1e-3)
            if i >= len(fr) and a + '-loop' in c.an: i -= len(fr); a += '-loop'; fr = c.frames(a); i %= len(fr)
            i = fr[min(max(i, 0), len(fr) - 1)]; q = (c.id, a, i); im, x, y, s = drawn(c, a, i, tuple(self.C[k]['position'])); REG[q] = im; return q, x, y, s
        self.lay.append((self.C[k]['zIndex'], f, (1, 1), False)); self.act[k] = log
    def sprite(self, z, src, prefix, x, y, t0, t1=1e9, flip=False, wait=False, loop=False):
        """a sprite that plays one animation from t0 on; with wait its first frame shows before that"""
        n = src.count(prefix)
        def f(t):
            if t < t0 and not wait or t >= t1: return None
            i = min(max(int((t - t0) * 24 + 1e-3), 0), n - 1); q = (id(src), prefix, i, flip)
            if q not in REG:
                try: im, a, b = src.frame(prefix, i)
                except ValueError: return None
                if flip: a = src.size(prefix)[0] - a - im.width; im = im.transpose(Image.FLIP_LEFT_RIGHT)
                REG[q] = im; OFF[q] = a, b
            return q, x + OFF[q][0], y + OFF[q][1], 1
        self.lay.append((z, f, (1, 1), False))
    def abot(self, z, x, y):
        """the speaker Nene sits on, at rest"""
        from atlas import Atlas
        D = A + '/shared/images/characters/abot/'; at = lambda n: Atlas(*(D + n + '/' + f for f in ('Animation.json', 'spritemap1.json', 'spritemap1.png')))
        b = AnimateSrc(D + 'abotSystem'); e = AnimateSrc(D + 'systemEyes'); im, ox, oy = b.frame('', b.count('') - 1); cv = Image.new('RGBA', (900, 500))
        bg = Image.open(D + 'stereoBG.png').convert('RGBA'); cv.alpha_composite(bg, (150, 30)); ImageDraw.Draw(cv).rectangle((40, 250, 100, 310), fill='white'); cv.alpha_composite(im, (int(ox), int(oy)))
        q, ex, ey = e.frame('', 0); cv.alpha_composite(q, (int(50 + ex), int(238 + ey))); REG['abot'] = cv
        self.lay.append((z, lambda t: ('abot', x, y, 1), (1, 1), False))
    def sound(self, t, f, v=1.0): self.sfx.append((t, f, v))
    def frame(self, t):
        cx, cy = self.cam(t); z = self.zoom(t); sx, sy = self.shake(t); o = np.empty((OH, OW, 3), np.float32); o[:] = self.clear; s = OW / 1280; dk = self.dark(t)
        o *= dk
        for zz, f, sc, prop in sorted(self.lay, key=lambda l: l[0]):
            r = f(t)
            if r is None: continue
            key, x, y, k = r; full, hf = half(key); m = k * z * s; p, d = (hf, 2) if m < .75 else (full, 1)
            X = ((x - (cx - 640) * sc[0] - 640) * z + 640 + sx) * s; Y = ((y - (cy - 360) * sc[1] - 360) * z + sy) * s + OH / 2; w, h = full.width * m, full.height * m
            x0, y0, x1, y1 = max(0, math.floor(X)), max(0, math.floor(Y)), min(OW, math.ceil(X + w)), min(OH, math.ceil(Y + h))
            if x1 <= x0 or y1 <= y0: continue
            u = 1 / (m * d); q = np.asarray(p.transform((x1 - x0, y1 - y0), Image.AFFINE, (u, 0, (x0 - X) * u, 0, u, (y0 - Y) * u), Image.BILINEAR), np.float32)
            g = o[y0:y1, x0:x1]; g *= 1 - q[..., 3:] / 255; g += q[..., :3] * (dk if prop and zz < 300 else 1)
        return (o * (1 - self.black(t))).round().clip(0, 255).astype(np.uint8)
    def movie(self, dst, tail=None):
        """tail: (video, from second), goes on after the drawn part, with the video's own sound all the way through"""
        cmd = ['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{OW}x{OH}', '-r', str(FPS), '-i', '-']; fl = []; n = 1
        if tail:
            cmd += ['-i', tail[0]]; fl = [f'[1:v]trim=start={tail[1]},setpts=PTS-STARTPTS,fps={FPS},scale={OW}:{OH},setsar=1,format=yuv444p[b]', '[0:v]setsar=1,format=yuv444p[a]', '[a][b]concat=n=2:v=1[v]']; mix = ['[1:a]']; n = 2
        else: fl = ['[0:v]format=yuv444p[v]']; mix = []
        for i, (t, f, v) in enumerate(self.sfx):
            cmd += ['-i', f]; fl.append(f'[{i + n}:a]aresample=48000,aformat=channel_layouts=stereo,volume={v},adelay={round(t * 1000)}:all=1[s{i}]'); mix.append(f'[s{i}]')
        fl.append(''.join(mix) + f'amix=inputs={len(mix)}:normalize=0:duration=longest,alimiter=limit=.97:level=0' + ('' if tail else f',apad,atrim=0:{self.len}') + '[a0]')
        p = subprocess.Popen(cmd + ['-filter_complex', ';'.join(fl), '-map', '[v]', '-map', '[a0]', '-c:v', 'libx264', '-crf', '8', '-preset', 'veryfast', '-c:a', 'pcm_s16le', dst], stdin=subprocess.PIPE)
        for i in range(round(self.len * FPS)): p.stdin.write(self.frame(i / FPS).tobytes())
        p.stdin.close(); assert p.wait() == 0

OFF = {}
@functools.lru_cache(400)
def drawn(c, a, i, feet): return c.draw(a, i, feet)

def beats(bpm, t0, t1): return [t0 + i * 60 / bpm for i in range(int((t1 - t0) * bpm / 60) + 1)]
def snd(w, n): return f'{A}/{w}/sounds/{n}.ogg'
def nene(s): x, y = s.pos['gf']; return s.C['gf']['zIndex'] - 1, x - 100, y + 316

def can():
    s = Scene('phillyStreets', ('pico-playable', 'darnell', 'nene'), 10); d, b = s.foc['dad'], s.foc['bf']; W = 'weekend1'; B = beats(168, .7, 10)
    s.cam = Tween((b[0] + 250, b[1])).to(2, (d[0] + 100, d[1]), 2.5, quadIO).to(6, (d[0] + 180, d[1]), .4, backOut).to(7.1, (d[0] + 100, d[1]), 1, quadIO)
    s.zoom = Tween(1.3).to(2, .66, 2.5, quadIO); s.black = Tween(1.).to(1, 0., 2)
    s.char('bf', [(0, 'intro1'), (6, 'cock'), (7.1, 'intro2')])
    s.char('dad', [(0, 'idle'), (5, 'lightCan'), (6.4, 'kickCan'), (6.9, 'kneeCan'), (7.9, 'laughCutscene')], B, ['idle'])
    s.char('gf', [(0, 'danceRight'), (8.2, 'laughCutscene')], B, ['danceLeft', 'danceRight']); s.abot(*nene(s))
    c = SparrowSrc(f'{A}/{W}/images/wked1_cutscene_1_can'); px, py = 920, 1045
    s.sprite(689, c, 'can kicked up0', px + 30, py - 320, 6.4, 6.9); s.sprite(689, c, 'can kick quick0', px + 30, py - 320, 6.9, 7.1)
    n = AnimateSrc(f'{A}/{W}/images/spraycanAtlas'); T = 7.1; s.sprite(300, n, 'Can Shot', px - 10, py - 550, T, T + n.count('Can Shot') / 24)
    e = SparrowSrc(f'{A}/{W}/images/SpraypaintExplosion'); s.sprite(301, e, 'Explosion 1 movie0', px + 140, py - 800, T + 3 / 24, T + 3 / 24 + e.count('Explosion 1 movie0') / 24)
    s.dark = lambda t: 1 if t < T + 1 / 24 else 1 / 15 if t < T + 2 / 24 else min(1, .133 + .867 * (t - T - 2 / 24) / 1.4)
    s.sound(.7, f'{A}/{W}/music/darnellCanCutscene/darnellCanCutscene.ogg')
    for t, f, v in ((5, 'Darnell_Lighter', 1), (6, 'Gun_Prep', 1), (6.4, 'Kick_Can_UP', 1), (6.9, 'Kick_Can_FORWARD', 1), (7.1, 'shot1', 1), (7.9, 'cutscene/darnell_laugh', .6), (8.2, 'cutscene/nene_laugh', .6)): s.sound(t, snd(W, f), v)
    return s, None

def hot():
    s = Scene('phillyStreets', ('pico-playable', 'darnell', 'nene'), 6); d = s.foc['dad']
    s.cam = Tween(d).to(1, (1539, 833.5), 2, quadIO); s.zoom = Tween(.77).to(1, .69, 2, quadIO)
    s.char('bf', [(0, 'idle'), (2, 'intro1')]); s.char('dad', [(0, 'idle'), (2.5, 'pissed')]); s.char('gf', [(0, 'danceRight')]); s.abot(*nene(s))
    return s, (f'{VID}/2hotCutscene.mp4', 6)

def picos(player):
    s = Scene('phillyTrainErect', ('pico-playable', 'pico', 'nene'), 13); bf, dad = s.pos['bf'], s.pos['dad']; f = s.foc; zb, zd = s.C['bf']['zIndex'], s.C['dad']['zIndex']
    s.char('gf', [(0, 'danceRight')], beats(150, 0, 13), ['danceLeft', 'danceRight']); s.abot(*nene(s))
    n = AnimateSrc(f'{A}/week3/images/philly/erect/pico_doppleganger')
    s.sprite(zb + 1, n, ('shoot' if player else 'cigarette') + 'Player', bf[0] - 402, bf[1] - 144, 0); s.sprite(zb + (0 if player else 2), n, ('cigarette' if player else 'shoot') + 'Opponent', dad[0] - 333, dad[1] - 144.5, 0)
    s.sprite(zd - 1, SparrowSrc(f'{A}/week3/images/philly/erect/cigarette'), 'cigarette spit', bf[0] - (10 if player else 350), bf[1] + 260, 11.5, flip=player)
    sh, ci = (f['bf'], f['dad']) if player else (f['dad'], f['bf']); mid = tuple((a + b) / 2 for a, b in zip(sh, ci)); at = [mid]
    for i in range(1, 13 * 60 + 1):      # the camera follows as in a song
        t = i / 60; g = mid if t < 4 else ci if t < 6.3 else sh if t < 8.75 else ci; at.append(tuple(a + (b - a) * .04 for a, b in zip(at[-1], g)))
    s.cam = lambda t: at[min(round(t * 60), len(at) - 1)]
    s.sound(0, f'{A}/week3/music/cutscene/cutscene.ogg')
    for t, x in ((.3, 'picoGasp'), (3.7, 'picoCigarette'), (6.29, 'picoShoot'), (10.33, 'picoSpin')): s.sound(t, snd('week3', 'cutscene/' + x))
    return s, None

def santa():
    s = Scene('mallXmasErect', ('bf-christmas', 'parents-christmas', 'gf-christmas'), 16.2); X, Y = -1300, 100
    s.cam = Tween(s.foc['dad']).to(0, (X + 1200, Y + 300), 2.8, expoOut).to(2.8, (X + 1050, Y + 300), 9, quartIO).to(12.83, (X + 1060, Y + 380), 5, expoOut)
    s.zoom = Tween(.8).to(0, .73, 2, quadIO).to(2.8, .79, 9, quadIO); s.black = Tween(0.).to(15, 1., 1)
    s.char('bf', [(-9, 'idle')]); s.char('gf', [(-9, 'danceRight')])
    s.sprite(209, AnimateSrc(f'{A}/week5/images/christmas/santa_speaks_assets'), '', X, Y, 0); s.sprite(208, AnimateSrc(f'{A}/week5/images/christmas/parents_shoot_assets'), '', -602, -3.5, 0)
    r = np.random.default_rng(1).uniform(-1, 1, (999, 2)); s.shake = lambda t: tuple(r[int(t * 24)] * (.005 * 1280, .005 * 720)) if 12.83 <= t < 13.03 else (0, 0)
    s.sound(0, snd('week5', 'santa_emotion')); s.sound(11.375, snd('week5', 'santa_shot_n_falls')); return s, None

def tank():
    s = Scene('tankmanBattlefieldErect', ('pico-holding-nene', 'tankman-bloody', 'otis-speaker'), 13.4); d = s.foc['dad']
    s.cam = Tween(d).to(0, (d[0] + 320, d[1] - 70), 2.8, expoOut).to(270 / 24, (d[0] + 320, d[1] - 370), 2, quadIO); s.zoom = Tween(.7).to(0, .65, 2, expoOut); s.black = Tween(0.).to(270 / 24, 1., 2)
    s.char('bf', [(-9, 'idle'), (176 / 24, 'laughEnd')]); s.char('dad', [(0, 'stressPicoEnding')]); s.char('gf', [(-9, 'idle')])
    s.abot(99, s.C['gf']['position'][0] - 391, s.C['gf']['position'][1] - 318)
    s.sound(0, snd('week7', 'erect/endCutscene')); return s, None

def horror():
    s = Scene('mallEvil', ('bf-christmas', 'monster-christmas', 'gf-christmas'), 4.75); s.black = Tween(1.).to(.1, 0.); s.cam = Tween((400, -2050)); s.zoom = Tween(2.5)
    s.sound(.1, snd('week5', 'Lights_Turn_On')); return s, None

def crazy():
    s = Scene('schoolEvil', ('bf-pixel', 'spirit', 'gf-pixel'), 9.4); T = 2.1; red = (255, 27, 49)
    c = SparrowSrc(f'{A}/week6/images/weeb/senpaiCrazy'); P = 'Senpai Pre Explosion instance 1'; n = c.count(P); w, h = 252 * 6, 168 * 6; k = OW / 1280
    def frame(t):
        if t >= T + 4.6: v = min(7, int((t - T - 4.6) / .1)) / 8 if t < T + 5.4 else 1; return np.full((OH, OW, 3), int(255 * (1 - v)), np.uint8)
        o = Image.new('RGBA', (OW, OH), red + (255,)); im, x, y = c.frame(P, min(n - 1, max(0, int((t - T) * 24 + 1e-3)))); a = 1 if t >= T else .15 * int(t / .3 + 1e-3)
        im = im.resize((round(im.width * 6 * k), round(im.height * 6 * k)), Image.NEAREST); im.putalpha(im.getchannel('A').point(lambda q: int(q * a)))
        l = Image.new('RGBA', o.size); l.paste(im, (round(((1280 - w) / 2 + w / 5 + x * 6) * k), round(((720 - h) / 2 + y * 6) * k))); o.alpha_composite(l)
        v = max(0, min(8, int((t - T - 3.2) / .175) - 1)) / 8; return np.minimum(255, np.asarray(o.convert('RGB')).astype(int) + int(v * 255)).astype(np.uint8)
    s.frame = frame; s.sound(T, snd('week6', 'Senpai_Dies')); return s, None

SCENES = {'CRAZY': crazy, 'HORROR': horror, 'CAN': can, '2HOT': hot, 'PICO1': lambda: picos(True), 'PICO2': lambda: picos(False), 'SANTA': santa, 'TANKEND': tank}

def make(n):
    s, tail = SCENES[n]()
    if '--preview' in OPT:
        t = [s.len * (i + .5) / 20 for i in range(20)]; sh = Image.new('RGB', (4 * 480, 5 * 270))
        for i, q in enumerate(t): im = Image.fromarray(s.frame(int(q * FPS) / FPS)).resize((480, 270)); ImageDraw.Draw(im).text((4, 4), '%.2f' % q, fill='yellow'); sh.paste(im, (i % 4 * 480, i // 4 * 270))
        os.makedirs(OPT['--preview'], exist_ok=True); sh.save(f"{OPT['--preview']}/{n}.png"); return n, 'preview'
    with tempfile.TemporaryDirectory() as t:
        f = f"{OPT.get('--mkv', t)}/{n}.mkv"; s.movie(f, tail); d = f'{ISO}/cutscene/{n.lower()}.str'; encode(f, d); return n, os.path.getsize(d) // 2336

if __name__ == '__main__':
    with ProcessPoolExecutor(4) as ex:
        for r in ex.map(make, NAMES or SCENES): print(*r, flush=True)
