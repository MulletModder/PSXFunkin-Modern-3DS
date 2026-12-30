#!/usr/bin/env python3
"""Converts the game's cutscene videos to .STR files for src/movie/movie.c

usage: movies.py VIDEOS ISO [NAME...]
  VIDEOS is assets/videos/videos of the game, ISO is the iso folder.
Needs ffmpeg and psxavenc (https://github.com/WonderfulToolchain/psxavenc), set PSXAVENC if it isn't in PATH.
"""
import os, subprocess, sys, tempfile
FILES = {'DARNELL': 'darnellCutscene.mp4', '2HOT': '2hotCutscene.mp4', 'BLAZIN': 'blazinCutscene.mp4', 'UGH': 'ughCutscene.mkv',
         'GUNS': 'gunsCutscene.mkv', 'STRESS': 'stressCutscene.mkv', 'STRESSP': 'stressPicoCutscene.mkv'}
W, H, FPS = 320, 176, 24

def encode(src, dst, extra=()):
    """src is anything ffmpeg reads, 16:9. The picture loses 2 lines at the top and bottom, as the MDEC needs multiples of 16."""
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with tempfile.TemporaryDirectory() as t:
        f = t + '/a.mkv'
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', src, *extra, '-map', '0:v:0', '-map', '0:a:0', '-sn', '-vf', f'scale={W}:180:flags=area,crop={W}:{H},fps={FPS}',
                        '-c:v', 'ffv1', '-ar', '37800', '-ac', '2', '-c:a', 'pcm_s16le', f], check=True)
        subprocess.run([os.environ.get('PSXAVENC', 'psxavenc'), '-q', '-t', 'str', '-v', 'v3', '-f', '37800', '-b', '4', '-c', '2', '-s', f'{W}x{H}', '-I', '-r', str(FPS), '-x', '2', f, dst], check=True)

if __name__ == '__main__':
    V, ISO, *names = sys.argv[1:]
    for n in names or FILES:
        encode(f'{V}/{FILES[n]}', f'{ISO}/cutscene/{n.lower()}.str'); print(n, os.path.getsize(f'{ISO}/cutscene/{n.lower()}.str') // 2336, 'sectors')
