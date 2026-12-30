"""Builds every week that src/modern plays: backdrops, characters, charts, music recipes and the song list.
usage: weeks.py ASSETS_DIR LOOSE_DIR ISO_DIR SRC_DIR [week...] [--no-audio] [--preview DIR]"""
import sys, os, json, struct, math, subprocess
from concurrent.futures import ProcessPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import numpy as np
from PIL import Image
from common import palette, quant
from chars import Char, lib, source, SparrowSrc, AnimateSrc
from chr import pack, shrink
from weeks_tim import tim8
Image.MAX_IMAGE_PIXELS = None
args = [a for a in sys.argv[1:] if a[:2] != '--']; A, L, ISO, SRC = args[:4]; ONLY = args[4:]
if '--preview' in sys.argv: PV = args.pop() ; ONLY = args[4:]
else: PV = None
S = 4; ENH = ('easy', 'normal', 'hard'); EN = ('erect', 'nightmare')

# week: file name, stage, player, girlfriend, opponent, songs (id, variation), difficulties, title of the songs if there's no other version
WEEKS = {
 'W1E': ('mainStageErect', 'bf', 'gf', 'dad', ['bopeebo', 'fresh', 'dadbattle'], 'erect'),
 'W1P': ('mainStageErect', 'pico-playable', 'nene', 'dad', ['bopeebo', 'fresh', 'dadbattle'], 'pico'),
 'W2E': ('spookyMansionErect', 'bf-dark', 'gf-dark', 'spooky-dark', ['spookeez', 'south'], 'erect'),
 'W2P': ('spookyMansionErect', 'pico-dark', 'nene-dark', 'spooky-dark', ['spookeez', 'south'], 'pico'),
 'W3E': ('phillyTrainErect', 'bf', 'gf', 'pico', ['pico', 'philly-nice', 'blammed'], 'erect'),
 'W3P': ('phillyTrainErect', 'pico-playable', 'nene', 'pico', ['pico', 'philly-nice', 'blammed'], 'pico'),
 'W4E': ('limoRideErect', 'bf-car', 'gf-car', 'mom-car', ['satin-panties', 'high'], 'erect'),
 'W5':  ('mallXmas', 'bf-christmas', 'gf-christmas', 'parents-christmas', ['cocoa', 'eggnog'], ''),
 'W5E': ('mallXmasErect', 'bf-christmas', 'gf-christmas', 'parents-christmas', ['cocoa', 'eggnog'], 'erect'),
 'W5P': ('mallXmasErect', 'pico-christmas', 'nene-christmas', 'parents-christmas', ['cocoa', 'eggnog'], 'pico'),
 'W5H': ('mallEvil', 'bf-christmas', 'gf-christmas', 'monster-christmas', ['winter-horrorland'], ''),
 'W6E': ('schoolErect', 'bf-pixel', 'gf-pixel', 'senpai', ['senpai'], 'erect'),
 'W6ER': ('schoolErect', 'bf-pixel', 'gf-pixel', 'senpai-angry', ['roses'], 'erect'),
 'W6ET': ('schoolEvilErect', 'bf-pixel', 'gf-pixel', 'spirit', ['thorns'], 'erect'),
 'W6P': ('schoolErect', 'pico-pixel', 'nene-pixel', 'senpai', ['senpai'], 'pico'),
 'W6PR': ('schoolErect', 'pico-pixel', 'nene-pixel', 'senpai-angry', ['roses'], 'pico'),
 'W7':  ('tankmanBattlefield', 'bf', 'gf-tankmen', 'tankman', ['ugh', 'guns'], ''),
 'W7S': ('tankmanBattlefield', 'bf-holding-gf', 'pico-speaker', 'tankman', ['stress'], ''),
 'W7E': ('tankmanBattlefieldErect', 'bf', 'gf-tankmen', 'tankman', ['ugh'], 'erect'),
 'W7P': ('tankmanBattlefieldErect', 'pico-playable', 'nene-tankmen', 'tankman', ['ugh', 'guns'], 'pico'),
 'W7PS': ('tankmanBattlefieldErect', 'pico-holding-nene', 'otis-speaker', 'tankman-bloody', ['stress'], 'pico'),
 'WK':  ('phillyStreets', 'pico-playable', 'nene', 'darnell', ['darnell', 'lit-up', '2hot'], ''),
 'WKE': ('phillyStreetsErect', 'pico-playable', 'nene', 'darnell', ['darnell'], 'erect'),
 'WKB': ('phillyStreetsErect', 'bf', 'gf', 'darnell', ['darnell', 'lit-up'], 'bf'),
 'WKZ': ('phillyBlazin', 'pico-blazin', 'nene', 'darnell-blazin', ['blazin'], ''),
}
STORY = [('W5', 'W5H'), ('W7', 'W7S'), ('WK', 'WKZ')]        # story mode goes on in another file
TITLE = {'philly-nice': 'PHILLY NICE', 'satin-panties': 'SATIN PANTIES', 'winter-horrorland': 'WINTER HORRORLAND', 'lit-up': 'LIT UP', 'blazin': "BLAZIN"}
COLOR = {'1': 0x9271FD, '2': 0x223344, '3': 0x941653, '4': 0xFC96D7, '5': 0xA0D1FF, '6': 0xFF78BF, '7': 0xF6B604, 'K': 0x735EB0}

# backdrops, front to back: where, scroll speed, 256x256 pages (across, down), things in it from back to front ('+' adds light)
STAGES = {
 'mainStageErect': [('front', 1.2, 1, 1, ['lights']), ('back', 1.0, 2, 2, ['bg', 'server', '+lightgreen', '+lightred', '+orangeLight']), ('back', .8, 1, 1, ['crowd'])],
 'spookyMansionErect': [('front', 1.0, 1, 1, ['stairsDark']), ('back', 1.0, 2, 1, ['bgDark']), ('back', .8, 1, 1, ['bgTrees'])],
 'phillyTrainErect': [('back', 1.0, 2, 1, ['behindTrain', 'street']), ('back', .3, 2, 1, ['sky', 'city', 'lights'])],
 'limoRideErect': [('mid', 1.0, 2, 1, ['limo']), ('back', .4, 2, 1, ['bgLimo']), ('back', .1, 1, 1, ['limoSunset'])],
 'mallXmas': [('back', 1.0, 1, 1, ['snowUnder', 'fgSnow']), ('back', .9, 2, 1, ['bottomBoppers']), ('back', .35, 1, 1, ['bgEscalator', 'christmasTree']), ('back', .25, 1, 1, ['bgWalls', 'upperBoppers'])],
 'mallXmasErect': [('back', 1.0, 1, 1, ['snowUnder', 'fgSnow']), ('back', .9, 2, 1, ['fog', 'bottomBoppers']), ('back', .35, 1, 1, ['bgEscalator', 'christmasTree']), ('back', .25, 1, 1, ['bgWalls', 'upperBoppers'])],
 'mallEvil': [('back', 1.0, 1, 1, ['evilSnow']), ('back', .2, 2, 1, ['bg', 'evilTree'])],
 'schoolErect': [('back', 1.0, 2, 1, ['street', 'treesFG', 'treesBG']), ('back', .75, 1, 1, ['school']), ('back', .4, 1, 1, ['sky', 'backTrees'])],
 'school': [('back', 1.0, 2, 1, ['street', 'treesFG', 'treesBG']), ('back', .75, 1, 1, ['school']), ('back', .4, 1, 1, ['sky', 'backTrees'])],   # only for talk.py
 'schoolEvil': [('back', 1.0, 2, 1, ['street']), ('back', .75, 1, 1, ['school']), ('back', .5, 1, 1, ['backTrees'])],
 'schoolEvilErect': [('back', 1.0, 2, 1, ['evilstreet']), ('back', .75, 1, 1, ['school', 'backspike']), ('back', .5, 1, 1, ['backspikes'])],
 'tankmanBattlefield': [('mid', 1.0, 1, 1, ['tankBricks']), ('back', 1.0, 2, 1, ['tankGround']), ('back', .4, 1, 1, ['ruins', 'smokeLeft', 'smokeRight', 'watchtower']), ('back', .2, 2, 1, ['tankSky', 'mountains', 'buildings'])],
 'tankmanBattlefieldErect': [('mid', 1.0, 1, 1, ['tankBricks']), ('back', 1.0, 2, 2, ['bg', 'sniper', 'guy'])],
 'phillyStreets': [('back', 1.0, 2, 1, ['phillyForeground', 'spraycanPile']), ('back', .8, 2, 1, ['phillyConstruction', 'phillyHighwayLights', 'phillyHighway', 'phillySmog', 'phillyTraffic']), ('back', .2, 1, 1, ['sky', 'phillySkyline', 'phillyForegroundCity2'])],
 'phillyStreetsErect': [('back', 1.0, 2, 1, ['phillyForeground']), ('back', .8, 2, 1, ['phillyConstruction2', 'phillyHighwayLights', 'phillyHighway2', 'phillyTraffic']), ('back', .2, 1, 1, ['sky', 'phillySkyline', 'phillyForegroundCity2'])],
 'phillyBlazin': [('back', 0, 2, 1, ['skyAdditive', 'phillyForegroundCity'])],
}
CLEAR = {'phillyStreets': '#8E9191', 'phillyStreetsErect': '#8E9191', 'schoolErect': '#5F7F9F', 'tankmanBattlefieldErect': '#000000'}
# one kind of dancer in the background: prop, where, scroll, all its copies
EXTRAS = {'limoRideErect': ('limoDancer', 'back', .4), 'mallXmas': ('santa', 'mid', 1), 'mallXmasErect': ('santa', 'mid', 1), 'tankmanBattlefield': ('tankmanAudience4', 'front', 1.5)}
PAGES = [(576, 0, 482), (704, 0, 483), (832, 0, 484), (576, 256, 485), (704, 256, 487), (832, 256, 488)]

class PropChar:
    """a dancing prop, made to look like a character for chr.pack"""
    def __init__(self, st, p, copies):
        self.p = p; self.scale = 1; self.pixel = False; self.s = source(lib(A, p['assetPath'], st.get('directory'))); a = p['animations'][0]; self.pre = a.get('prefix', '')
        n = self.s.count(self.pre); self.an = {'idle': a}; self.n = n; self.k = (p.get('scale') or [1])[0] if isinstance(p.get('scale'), list) else (p.get('scale') or 1); self.ix = a.get('frameIndices') or list(range(n))
    def frames(self, name): return [i for i in self.ix if i < self.n]
    def fps(self, name): return 24
    def draw(self, name, i, feet, scale=1): im, x, y = self.s.frame(self.pre, i); return im, x * self.k, y * self.k, self.k

def prop_image(st, P, name):
    """returns (image, position, scroll) of a background prop in stage pixels"""
    if name == 'sky' and 'phillySkyline' in P:
        im = Image.open(lib(A, P['phillySkyline']['assetPath'].replace('phillySkyline', 'phillySkybox'), 'weekend1') + '.png').convert('RGBA')
        k = .65 * 1.25; return im.resize((int(im.width * k), int(im.height * k))), (-700, -400), (.1, .1)
    if name == 'spraycanPile' and name not in P: return Image.open(A + '/weekend1/images/SpraycanPile.png').convert('RGBA'), (920, 1045), (1, 1)
    p = P[name]; sc = p.get('scale') or [1, 1]; sc = sc if isinstance(sc, list) else [sc, sc]; pos = list(p['position']); f = p.get('scroll') or [1, 1]
    if p['assetPath'][0] == '#':
        c = p['assetPath'][1:]; return Image.new('RGBA', (int(sc[0]), int(sc[1])), tuple(int(c[i:i + 2], 16) for i in (0, 2, 4)) + (255,)), pos, f
    b = lib(A, p['assetPath'], st.get('directory'))
    if p.get('animations'):
        s = source(b); a = p['animations'][0]; pre = a.get('prefix', ''); n = s.count(pre); 
        for k in [min(n - 1, n * 2 // 3), 0, *range(1, n)]:
            try: im, x, y = s.frame(pre, k); break
            except ValueError: pass   # nothing drawn in this frame
        else: return Image.new('RGBA', (1, 1)), pos, f
        pos[0] += x * sc[0]; pos[1] += y * sc[1]
    else: im = Image.open(b + '.png').convert('RGBA')
    if (sc[0], sc[1]) != (1, 1): im = im.resize((max(1, int(im.width * sc[0])), max(1, int(im.height * sc[1]))), Image.NEAREST if sc[0] >= 6 and sc[0] < 100 else Image.BILINEAR)
    if p.get('alpha') not in (None, 1) and p.get('alpha'): im.putalpha(im.getchannel('A').point(lambda v: int(v * p['alpha'])))
    return im, pos, f

def build(week):
    sn, pl, gf, op, songs, var = WEEKS[week]; out = f'{ISO}/modern/{week}'; os.makedirs(out, exist_ok=True); log = []
    st = json.load(open(f'{A}/data/stages/{sn}.json', encoding='utf-8-sig')); st['name'] = sn[0].upper() + sn[1:]; P = {p.get('name'): p for p in st['props']}; C = st['characters']; z = st.get('cameraZoom') or 1
    c = {k: Char(A, i, k == 'bf') for k, i in (('bf', pl), ('dad', op), ('gf', gf))}
    if sn == 'phillyBlazin':   # both fighters were drawn around one point, where their fists meet the other one
        o = {k: c[k].draw('idle', 0, C[k]['position'], C[k]['scale']) for k in ('bf', 'dad')}; r = {k: c[k].src('idle')[0].a.frame(0) for k in o}
        d = [o['dad'][i] - r['dad'][i] * o['dad'][3] - o['bf'][i] + r['bf'][i] * o['bf'][3] for i in (1, 2)]; print('Pico moved by', d); C['bf']['position'] = [C['bf']['position'][i] + d[i] for i in (0, 1)]
    X0, Y0 = C['gf']['position']; foc = {k: c[k].focus(C[k]['position'], C[k].get('cameraOffsets') or [0, 0], C[k].get('scale') or 1) for k in ('bf', 'dad')}
    if sn == 'phillyBlazin': foc['bf'] = foc['dad'] = (640 + 713 + 110, 1125 - 330)
    if sn == 'phillyBlazin': X0, Y0 = foc['bf']
    cam = [(foc['bf'][i] + foc['dad'][i]) / 2 for i in (0, 1)]; R = [abs(foc['bf'][i] - foc['dad'][i]) / 2 + 25 for i in (0, 1)]
    HX, HY = 640 / z / .88 + 10, 480 / z / .88 + 10   # the console's screen is taller than the game's
    page = 0; lay = b''; files = []; total = Image.new('RGBA', (int(HX * 2), int(HY * 2)), (0, 0, 0, 255)); fronts = []
    clear = CLEAR.get(sn) or next((p['assetPath'] for p in st['props'] if p['assetPath'][0] == '#'), '#000000')
    for where, g, cols, rows, items in STAGES[sn]:
        bx, by = int(HX + R[0] * g), int(HY + R[1] * g); W, H = bx * 2, by * 2; cv = np.zeros((H, W, 4), np.float32)
        for n in items:
            add = n[0] == '+'; im, pos, f = prop_image(st, P, n.lstrip('+'))
            x = round(pos[0] - 640 - (cam[0] - 640) * f[0] + bx); y = round(pos[1] - 360 - (cam[1] - 360) * f[1] + by)
            sx, sy = max(0, -x), max(0, -y); w, h = min(im.width - sx, W - max(x, 0)), min(im.height - sy, H - max(y, 0))
            if w <= 0 or h <= 0: log.append(f'{n} never seen'); continue
            q = np.asarray(im.crop((sx, sy, sx + w, sy + h)), np.float32) / 255; d = cv[max(y, 0):max(y, 0) + h, max(x, 0):max(x, 0) + w]; al = q[..., 3:]
            if add: d[..., :3] = np.minimum(1, d[..., :3] + q[..., :3] * al * (d[..., 3:] > .5))
            else:
                o = al + d[..., 3:] * (1 - al); d[..., :3] = np.where(o > 0, (q[..., :3] * al + d[..., :3] * d[..., 3:] * (1 - al)) / np.maximum(o, 1e-6), 0); d[..., 3:] = o
        full = np.where((cv[..., 3] > .5).mean(1) > .8)[0]   # the art ends where the game's screen does: go on with its last row
        if len(full) and where == 'back':
            if items == STAGES[sn][-1][-1] and full[0] > 0: cv[:full[0] + 3] = np.where(cv[:full[0] + 3, :, 3:] > .9, cv[:full[0] + 3], cv[full[0] + 3])
            if items == next(l for l in STAGES[sn] if l[0] == 'back')[-1] and full[-1] < H - 1: e = full[-1] - 3; cv[e:] = np.where(cv[e:, :, 3:] > .9, cv[e:], cv[e])
        if where == 'back' and len(full):
            cols_ = np.where((cv[full, :, 3] > .5).mean(0) > .6)[0]
            if len(cols_) and cols_[0] > 0: c0 = cols_[0] + 3; cv[:, :c0] = np.where(cv[:, :c0, 3:] > .9, cv[:, :c0], cv[:, c0:c0 + 1])
            if len(cols_) and cols_[-1] < W - 1: c0 = cols_[-1] - 3; cv[:, c0:] = np.where(cv[:, c0:, 3:] > .9, cv[:, c0:], cv[:, c0:c0 + 1])
        if week in ('W2E', 'W2P'): cv[..., :3] = cv[..., :3] ** .75   # too dark for the console's 32 shades
        ys, xs = np.where(cv[..., 3] > .5)
        if not len(ys): log.append(f'layer {items} empty'); continue
        box = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1; t = cv[box[1]:box[3], box[0]:box[2]]; pre = (np.dstack([t[..., :3] * t[..., 3:], t[..., 3:]]) * 255).round().astype(np.uint8)
        nn = sn.startswith('school'); q = np.asarray(Image.fromarray(pre, 'RGBA').resize((cols * 256, rows * 256), Image.NEAREST if nn else Image.BOX), np.float64); m = q[..., 3] > 127
        rgb = np.zeros(m.shape + (3,)); rgb[m] = (q[m][:, :3] / q[m][:, 3:] * 255).clip(0, 255)
        for r in range(rows):
            for cc in range(cols):
                s = slice(r * 256, r * 256 + 256), slice(cc * 256, cc * 256 + 256); im = quant(rgb[s], m[s], 255); x, y, py = PAGES[page]; page += 1
                files.append(f'l{len(files)}.tim'); open(f'{out}/{files[-1]}', 'wb').write(tim8(im, x, y, py))
        wx = box[0] - bx + (cam[0] - X0) * g; wy = box[1] - by + (cam[1] - Y0) * g
        lay += struct.pack('<iiiiHBBB3x', *(round(v * 1024 / S) for v in (wx, wy, (box[2] - box[0]) / cols, (box[3] - box[1]) / rows)), round(g * 1024), cols, rows, ('back', 'mid', 'front').index(where))
        log.append('%s %.1fx%.1f px per texel' % ('+'.join(items)[:40], (box[2] - box[0]) / cols / 256, (box[3] - box[1]) / rows / 256))
        if PV: back = Image.fromarray(np.dstack([rgb, m * 255]).astype(np.uint8), 'RGBA').resize((box[2] - box[0], box[3] - box[1])); f = Image.new('RGBA', total.size); f.paste(back, (int(box[0] - bx + HX), int(box[1] - by + HY))); (fronts if where == 'front' else fronts).insert(0, (where, f))
    nl = len(lay) // 24
    # dancers
    ex = []; exh = (0, 1024)
    if sn in EXTRAS:
        pre, where, sc = EXTRAS[sn]; cp = [p for k, p in P.items() if k and k.startswith(pre)]; ch = PropChar(st, cp[0], cp); f = cp[0].get('scroll') or [1, 1]
        for p in cp: # where it'd be with the camera in the middle, then undone for our own scrolling
            ex.append([round((p['position'][i] - (640, 360)[i] - (cam[i] - (640, 360)[i]) * f[i] + (cam[i] - (X0, Y0)[i]) * f[0]) / S) for i in (0, 1)])
        exh = ('back', 'mid', 'front').index(where), round(f[0] * 1024)
        r = pack(f'{out}/extra.chr', ch, (0, 0), (960, 0, 48, 480), (0, 0, 1), preview=PV and f'{PV}/{week}-extra.png'); log.append(f'extra {r}')
    abot = gf in ('nene', 'nene-dark', 'nene-christmas', 'nene-tankmen', 'nene-pixel', 'otis-speaker')
    ap = C['gf']['position'][0] - c['gf'].w / 2 + c['gf'].g[0] - 100, C['gf']['position'][1] - c['gf'].h + c['gf'].g[1] + 316
    if gf == 'nene-pixel': ap = C['gf']['position'][0] - 375, C['gf']['position'][1] - 295
    if gf == 'otis-speaker': ap = C['gf']['position'][0] - 391, C['gf']['position'][1] - 318
    clr = [int(clear[i:i + 2], 16) for i in (1, 3, 5)]
    b = struct.pack('<8BHHhh', *clr, nl, len(ex), (0x38 if gf.endswith('dark') else 0x80) if abot else 0, sn == 'phillyBlazin', exh[0], exh[1], ('pico' in pl) + 2 * ('pixel' in pl), round((ap[0] - X0) / S), round((ap[1] - Y0) / S)) + b''.join(struct.pack('<hh', *e) for e in (ex + [[0, 0]] * 6)[:6]) + lay
    open(f'{out}/stage.bin', 'wb').write(b)
    # characters
    ks = None
    for k, vram, icon in (('bf', (448, 0, 0, 480), 0), ('dad', (448, 256, 0, 481), 1), ('gf', (512, 0, 16, 480), 2)):
        names = None
        need = {'bf': ['idle', 'danceLeft', 'danceRight'], 'dad': ['idle', 'danceLeft', 'danceRight'], 'gf': ['danceLeft', 'danceRight', 'combo50', 'cheer', 'drop70', 'sad', 'idle', 'shoot1']}[k]
        need += [n for n in c[k].an if n.startswith('sing') and '-hold' not in n and 'censor' not in n and 'bloody' not in n and k != 'gf']
        for s in songs:
            j = json.load(open(f'{A}/data/songs/{s}/{s}-chart{"-" + var if var else ""}.json', encoding='utf-8-sig'))
            need += [e['v']['anim'] for e in j['events'] if e['e'] == 'PlayAnimation']; kk = {n.get('k') for x in j['notes'].values() for n in x}
            need += [a for a in ('ugh', 'hehPrettyGood') if a in kk]
            if 'weekend-1-firegun' in kk: need += ['cock', 'shoot', 'shootMISS', 'lightCan', 'kickCan', 'kneeCan']
        if sn == 'phillyBlazin' and k != 'gf': names = [n for n in c[k].an if 'Death' not in n and 'death' not in n and '-hold' not in n]
        r = pack(f'{out}/{k}.chr', c[k], C[k]['position'], vram, (*foc.get(k, cam), z), icon, scale=C[k].get('scale') or 1, names=names or need, X0=X0, Y0=Y0, preview=PV and f'{PV}/{week}-{k}.png'); log.append(f'{c[k].id} {r}')
    # health bar
    from uiart import hud
    im = hud((c['bf'].icon, c['dad'].icon), 255); x, y = 320, 256; open(f'{out}/hud1.tim', 'wb').write(tim8(im, x, y, 510))
    # charts and events
    recs = b''; body = b''; base = 28 * len(songs)
    def addb(b):
        nonlocal body
        o = base + len(body); body += b + b'\0' * (-len(b) % 4); return o
    for s in songs:
        fn = s + ('-' + var if var else ''); subprocess.run([sys.executable, HERE + '/song.py', A, ISO, s + (':' + var if var else '')] + (['--no-audio'] if '--no-audio' in sys.argv else []), check=True, stdout=subprocess.DEVNULL)
        o = [addb(open(f, 'rb').read()) if os.path.exists(f := f'{ISO}/chart/{fn}-{d}.cht') else 0 for d in ENH + EN]
        o.append(addb(open(f'{ISO}/chart/{fn}.evt', 'rb').read())); v = f'{ISO}/chart/{fn}.viz'
        if abot and '--no-audio' not in sys.argv:
            bpm = json.load(open(f'{A}/data/songs/{s}/{s}-metadata{"-" + var if var else ""}.json', encoding='utf-8-sig'))['timeChanges'][0]['bpm']
            subprocess.run([sys.executable, HERE + '/viz.py', f'{ISO}/music/{fn}/Inst.wav', str(bpm), v], check=True, stdout=subprocess.DEVNULL)
        o.append(addb(open(v, 'rb').read()) if abot and os.path.exists(v) else 0); recs += struct.pack('<7I', *o)
    open(f'{out}/charts.bin', 'wb').write(recs + body)
    if PV:
        for w, f in fronts:
            if w == 'back': total.alpha_composite(f)
        for k in ('gf', 'dad', 'bf'):
            if k == 'dad':
                for w, f in fronts:
                    if w == 'mid': total.alpha_composite(f)
            im, x, y, kk = c[k].draw(c[k].idle, c[k].frames(c[k].idle)[0], C[k]['position'], C[k].get('scale') or 1); im = im.resize((round(im.width * kk), round(im.height * kk)), 0); f = Image.new('RGBA', total.size); f.paste(im, (int(x - cam[0] + HX), int(y - cam[1] + HY))); total.alpha_composite(f)
        for w, f in fronts:
            if w == 'front': total.alpha_composite(f)
        total.convert('RGB').resize((480, 360)).save(f'{PV}/{week}.png')
    sz = {f: os.path.getsize(f'{out}/{f}') for f in ('charts.bin', 'bf.chr', 'dad.chr', 'gf.chr')}
    ram = sum(sz.values()) + (os.path.getsize(f'{out}/extra.chr') if ex else 0)
    return week, len(files), bool(ex), abot, f'== {week} {sn}: {ram // 1024} KB in memory; ' + '; '.join(log)

def safe(week):
    try: return build(week)
    except Exception:
        import traceback; return week, 0, 0, 0, f'!! {week} FAILED ' + traceback.format_exc()[-700:]

def manifest(res):
    """file lists for make and mkpsxiso, and the song table for the game"""
    res = {r[0]: r for r in res}; mk = []; exe = []; mus = []; xml = []; defs = []; ids = []; rows = {}; n = 0; idx = {}
    for w in WEEKS:
        for i, s in enumerate(WEEKS[w][4]): idx[w, s] = len(ids); ids.append((w, i, s, WEEKS[w][5]))
    def en(w, s): return 'StageId_M_%s_%s' % (w, s.replace('-', '_'))
    for w, nf, ex, ab, _ in res.values():
        d = f'iso/modern/{w}/'; fl = [d + 'stage.bin', 'iso/stage/hud0.tim' if not w.startswith('W6') else 'iso/week6/hud0.tim', d + 'hud1.tim'] + [f'{d}l{i}.tim' for i in range(nf)] + (['iso/nene/abotp.tim' if w.startswith('W6') else 'iso/nene/abot.tim'] if ab else []) + [d + 'charts.bin', d + 'bf.chr', d + 'dad.chr', d + 'gf.chr'] + ([d + 'extra.chr'] if ex else [])
        exe.append(f'iso/modern/{w}.exe'); mk.append(f'iso/modern/{w}.exe: Overlay.modern ' + ' '.join(fl)); xml.append(f'\t\t\t\t<file name = "{w}.exe" type = "data" source = "iso/modern/{w}.exe"/>')
    for k, (w, i, s, v) in enumerate(ids):
        fn = s + ('-' + v if v else ''); mus.append(f'iso/music/{fn}/{fn}.mus'); xml.append(f'\t\t\t\t<file name = "S{k:02d}.mus" type = "data" source = "iso/music/{fn}/{fn}.mus"/>')
        ss = WEEKS[w][4]; nx = en(w, ss[i + 1]) if i + 1 < len(ss) else next((en(b, WEEKS[b][4][0]) for a, b in STORY if a == w), 0)
        defs.append(f'\t[{en(w, s)}] = {{"\\\\MODERN\\\\{w}.EXE;1", Modern_SetPtr, "\\\\MODERN\\\\S{k:02d}.MUS;1", {i}, {nx}}},')
        r = rows.setdefault(s, {}); r[{'': 'n', 'erect': 'e', 'pico': 'p', 'bf': 'b'}[v]] = en(w, s); r['w'] = w[1] if w[1] != 'K' else 'K'
    open(f'{ISO}/modern/modern.mk', 'w').write('#Generated by tools/fnfimport/weeks.py\nMODERN_EXE = ' + ' '.join(exe) + '\nMODERN_MUS = ' + ' '.join(mus) + '\n\n' + '\n'.join(mk) + '\n')
    h = '//Generated by tools/fnfimport/weeks.py\n'
    open(f'{SRC}/boot/modernid.h', 'w').write(h + ''.join(f'\t{en(w, s)},\n' for w, i, s, v in ids)); open(f'{SRC}/boot/moderndef.h', 'w').write(h + '\n'.join(defs) + '\n')
    x = open('funkin.xml', newline='').read(); a = '\t\t\t<!-- Modern songs -->'; b = '<!-- End of modern songs -->'
    if a in x: x = x[:x.index(a)] + x[x.index(b) + len(b):].lstrip('\r\n')
    e = '\t\t</directory_tree>'; x = x.replace(e, a + '\n\t\t\t<dir name = "modern">\n' + '\n'.join(xml) + '\n\t\t\t</dir>\n\t\t\t' + b + '\n' + e); open('funkin.xml', 'w', newline='').write(x)
    # freeplay: every song with the stage of each version; the original weeks keep their own
    OLD = {'tutorial': '1_4', 'bopeebo': '1_1', 'fresh': '1_2', 'dadbattle': '1_3', 'spookeez': '2_1', 'south': '2_2', 'monster': '2_3', 'pico': '3_1', 'philly-nice': '3_2', 'blammed': '3_3', 'satin-panties': '4_1', 'high': '4_2', 'milf': '4_3', 'senpai': '6_1', 'roses': '6_2', 'thorns': '6_3'}
    o = h + '//Boyfriend: normal, Erect; Pico: normal, Erect\n'
    for s in ['tutorial', 'bopeebo', 'fresh', 'dadbattle', 'spookeez', 'south', 'monster', 'pico', 'philly-nice', 'blammed', 'satin-panties', 'high', 'milf', 'cocoa', 'eggnog', 'winter-horrorland', 'senpai', 'roses', 'thorns', 'ugh', 'guns', 'stress', 'darnell', 'lit-up', '2hot', 'blazin']:
        r = rows.get(s, {}); wk = r.get('w') or OLD[s][0]; N = f'StageId_{OLD[s]}' if s in OLD else r.get('n', 0)
        v = (r.get('b', 0), 0, r.get('n', 0), r.get('e', 0)) if wk == 'K' else (N, r.get('e', 0), r.get('p', 0), 0)
        ic = {'tutorial': 0, 'monster': 3, 'winter-horrorland': 3, 'thorns': 8}.get(s) or {'1': 1, '2': 2, '3': 4, '4': 5, '5': 6, '6': 7, '7': 9, 'K': 10}[wk]
        if s == 'tutorial': ic = 0
        o += '\t{"%s", %d, {{%s, %s}, {%s, %s}}},\n' % (TITLE.get(s, s.upper()), ic, *(('MODERN_NONE' if not x else x) for x in v))
    open(f'{SRC}/menu/songlist.h', 'w').write(o)
if __name__ == '__main__':
    with ProcessPoolExecutor(4) as ex: res = list(ex.map(safe, ONLY or WEEKS))
    for r in res: print(r[4])
    if any(r[1] == 0 for r in res): sys.exit(1)
    if not ONLY: manifest(res)
