"""Convert a song of the current game (0.8) for the PSX port: charts to .cht, music and voices to one .mus recipe.
usage: song.py ASSETS_DIR ISO_DIR SONG[:VARIATION]... [--no-audio]
Writes iso/chart/SONG[-VARIATION]-DIFFICULTY.cht and iso/music/SONG[-VARIATION]/{Inst,Voices}.wav + recipe."""
import sys, os, json, struct, subprocess
from concurrent.futures import ThreadPoolExecutor
args = [a for a in sys.argv[1:] if a[:2] != '--']; A, ISO = args[:2]
OPP, SUS, SUSEND, ALT, HIT = 4, 8, 16, 32, 128
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from anims import KIND, ID
CENSOR = 'censor',

def load(p): return json.load(open(p, encoding='utf-8-sig'))
def sfx(v): return '-' + v if v and v != 'default' else ''

def charts(song, var):
    d = f'{A}/data/songs/{song}/'; meta = load(f'{d}{song}-metadata{sfx(var)}.json'); ch = load(f'{d}{song}-chart{sfx(var)}.json')
    # tempo map: list of (ms, position in 1/12 steps, bpm)
    tm = []
    for c in sorted(meta['timeChanges'], key=lambda c: c['t']):
        t = max(c['t'], 0) if not tm else c['t']
        tm.append((t, 0 if not tm else round(tm[-1][1] + (t - tm[-1][0]) * tm[-1][2] / 1250), c['bpm']))
    def pos(t):
        b = [x for x in tm if x[0] <= t] or tm[:1]; return max(0, round(b[-1][1] + (t - b[-1][0]) * b[-1][2] / 1250))
    # camera: who it looks at from when on
    focus = []; other = {}; evs = []
    try: ZOOM = load(f"{A}/data/stages/{meta['playData']['stage']}.json").get('cameraZoom') or 1
    except FileNotFoundError: ZOOM = 1
    for e in sorted(ch['events'], key=lambda e: e['t']):
        if e['e'] == 'FocusCamera':
            v = e['v']; c = int(v.get('char', 0) if isinstance(v, dict) else v)
            if c in (0, 1) and (not focus or focus[-1][1] != c): focus.append((pos(e['t']), c))
            if c in (0, 1): continue
        # things that happen on their own: 0-2 an animation for player, opponent, girlfriend; 3 zoom (64 is the stage's normal)
        if e['e'] == 'PlayAnimation' and e['v']['anim'] in ID:
            w = {'boyfriend': 0, 'bf': 0, 'player': 0, 'dad': 1, 'opponent': 1, 'girlfriend': 2, 'gf': 2}.get(e['v']['target'], 0)
            evs.append((pos(e['t']), w, 6 if w == 2 and e['v']['anim'] == 'cheer' else ID[e['v']['anim']])); continue
        if e['e'] == 'ZoomCamera':
            z = e['v'] if isinstance(e['v'], dict) else {'zoom': e['v']}; q = z.get('zoom') or 1
            if z.get('mode', 'direct') != 'stage': q /= ZOOM
            evs.append((pos(e['t']), 3, max(16, min(255, round(q * 64))))); continue
        other[e['e']] = other.get(e['e'], 0) + 1
    if not focus or focus[0][0] > 0: focus.insert(0, (0, 1 - focus[0][1] if focus else 0))
    os.makedirs(ISO + '/chart', exist_ok=True)
    open(f'{ISO}/chart/{song}{sfx(var)}.evt', 'wb').write(b''.join(struct.pack('<HBB', *e) for e in evs) + struct.pack('<HBB', 0xFFFF, 0, 0))
    out = []; diffs = meta['playData']['difficulties']
    for diff in diffs:
        notes = []; last = 0; seen = set(); unk = {}
        for n in ch['notes'][diff]:
            p = pos(n['t']); ty = n['d'] & 3 | (OPP if n['d'] >= 4 else 0); k = n.get('k') or None
            if (p, ty) in seen: continue
            seen.add((p, ty)); l = n.get('l') or 0
            if k == 'mom': ty |= ALT
            if k and k not in KIND and k not in ('mom', 'censor'): unk[k] = unk.get(k, 0) + 1
            kid = KIND.get(k, 0)
            # same rounding as the original converter: one piece per 1/16 note, one short
            ln = pos(n['t'] + l) - p if l > 0 else 0; cnt = int(ln / 12 + .5)
            notes.append((p, 0, ty | (SUSEND if cnt else 0), kid))
            for i in range(cnt): notes.append((p + 12 * (i + 1), 1, ty | SUS | (SUSEND if i == cnt - 1 else 0), kid))
            last = max(last, p + 12 * cnt)
        notes.sort(key=lambda n: n[:2])
        # sections: a new one only when the camera or the tempo changes, none longer than 128 steps
        cuts = sorted({p for p, _ in focus if p < last} | {p for _, p, _ in tm if p < last} | {0}); cuts.append((last // 192 + 1) * 192)
        full = []
        for a, b in zip(cuts, cuts[1:]):
            while b - a > 1536: full.append((a, a + 1536)); a += 1536
            if b > a: full.append((a, b))
        o = b''
        for a, b in full:
            f = [c for p, c in focus if p <= a][-1]; bpm = [x[2] for x in tm if x[1] <= a][-1]
            assert b < 0xFFFF; o += struct.pack('<HH', b, round(bpm * 24) | (0x8000 if f == 1 else 0))
        o += struct.pack('<HH', 0xFFFF, struct.unpack('<H', o[-2:])[0])
        sp = ch['scrollSpeed']; sp = sp.get(diff, sp.get('default', 1))
        o = struct.pack('<iH', round(sp * 1024), 6 + len(o)) + o + b''.join(struct.pack('<HBB', p, t, k) for p, _, t, k in notes) + struct.pack('<HBB', 0xFFFF, HIT, 0)
        os.makedirs(ISO + '/chart', exist_ok=True); fn = f'{song}{sfx(var)}-{diff}.cht'
        open(f'{ISO}/chart/{fn}', 'wb').write(o)
        out.append(f'  {fn}: {len(o)} bytes, {sum(1 for n in notes if not n[1])} notes, {len(full)} sections, speed {sp}' + (f', unknown kinds {unk}' if unk else ''))
    kinds = sorted({n.get('k') for x in ch['notes'].values() for n in x if n.get('k')})
    return [f'{song}{sfx(var)}: bpm {[(x[0], x[2]) for x in tm]}, last note {last / 12:.0f} steps, note kinds {kinds}, events not used {other}'] + out

def audio(song, var):
    d = f'{A}/data/songs/{song}/'; meta = load(f'{d}{song}-metadata{sfx(var)}.json'); c = meta['playData']['characters']; off = meta.get('offsets') or {}
    def find(stem, vs):
        for v in vs:
            if os.path.exists(f'{d}{stem}{sfx(v)}.ogg'): return f'{d}{stem}{sfx(v)}.ogg'
    inst = find('Inst', [c.get('instrumental') or var, var]) or find('Inst', [None]); voc = []
    io = off.get('instrumental', 0) or 0
    for who in ('player', 'opponent'):
        for name in c.get(who + 'Vocals') or [c[who]]:
            n = name
            while True:
                f = find('Voices-' + n, [var])
                if f or '-' not in n: break
                n = n.rsplit('-', 1)[0]
            n = name
            while not f:
                f = find('Voices-' + n, [None])
                if f or '-' not in n: break
                n = n.rsplit('-', 1)[0]
            if f and f not in [x[0] for x in voc]: voc.append((f, (off.get('vocals') or {}).get(name, 0) or 0))
    if not voc and (f := find('Voices', [var, None])): voc = [(f, 0)]
    out = f'{ISO}/music/{song}{sfx(var)}'; os.makedirs(out, exist_ok=True)
    def af(ms): return 'aresample=44100,' + (f'adelay={ms:g}:all=1' if ms > 0 else f'atrim=start={-ms / 1000},asetpts=PTS-STARTPTS' if ms < 0 else 'anull')
    ff = ['ffmpeg', '-v', 'error', '-y']
    subprocess.run(ff + ['-i', inst, '-af', af(io), '-ac', '2', '-c:a', 'pcm_s16le', out + '/Inst.wav'], check=True)
    rec = '"Inst.wav" 1.0 0.0\n"Inst.wav" 0.0 1.0\n'
    if voc:
        inp = sum((['-i', f] for f, _ in voc), []); g = ''.join(f'[{i}:a]{af(io + o)},aformat=channel_layouts=stereo[v{i}];' for i, (_, o) in enumerate(voc))
        g += ''.join(f'[v{i}]' for i in range(len(voc))) + f'amix=inputs={len(voc)}:duration=longest:normalize=0,alimiter=limit=0.98:level=0[o]'
        subprocess.run(ff + inp + ['-filter_complex', g, '-map', '[o]', '-c:a', 'pcm_s16le', out + '/Voices.wav'], check=True)
        rec = '3\n' + rec + '"Voices.wav" 0.5 0.5\n0\n'
    else: rec = '2\n' + rec + '0\n'
    open(f'{out}/{song}{sfx(var)}.txt', 'w').write(rec)
    return [f'  music {os.path.basename(inst)} offset {io}, voices {[(os.path.basename(f), o) for f, o in voc]}']

def one(a):
    song, _, var = a.partition(':'); return charts(song, var) + ([] if '--no-audio' in sys.argv else audio(song, var))
with ThreadPoolExecutor(4) as ex:
    for r in ex.map(one, args[2:]): print('\n'.join(r))
