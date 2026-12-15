#!/usr/bin/env python3
# Hearthtome - learn spell tomes by a rite.
# Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#
# Writes src/sim/Songs.inc from assets/songs/songs.json: the 100 songs (5 schools x 5 tomes x 4 songs a tome) as the
# preview plays them. The Adept tome's first song is the school's written theme; the others were composed by the
# preview (seeded, so always the same tune) and are kept here as they came out. Which of a tome's four a spell plays is
# fixed by its name (VariantOf). `--check` fails if Songs.inc is out of date.
import json, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'assets', 'songs', 'songs.json')
OUT = os.path.join(ROOT, 'src', 'sim', 'Songs.inc')
SCHOOLS = ['Destruction', 'Alteration', 'Conjuration', 'Illusion', 'Restoration']


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def make():
    d = json.load(open(SRC, encoding='utf-8'))
    out = ['// Made by tools/make_songs.py from assets/songs/songs.json: do not edit by hand.',
           '// Each song: name, lead instrument, mode (7 semitones), root Hz, the lead\'s octave, the backing\'s level,',
           '// the chord under each bar, and the melody (one string per bar, tokens "degree,eighths,level"; r = rest).', '']
    for si, k in enumerate(SCHOOLS):
        for ti, s in enumerate(d[k]):
            out.append(f'// {k}, tome {ti // 4}, song {ti % 4}: {s["name"]}')
            out.append('{ ' + cstr(s['name']) + ', ' + cstr(s['inst']) + ', { ' + ', '.join(str(x) for x in s['mode']) + ' }, ' +
                       repr(float(s['root'])) + ', ' + repr(float(s['oct'])) + ', ' + repr(float(s['back'])) + ',')
            out.append('  { ' + ', '.join(str(x) for x in s['prog']) + ' },')
            out.append('  { ' + ', '.join(cstr(m) for m in s['mel']) + ' } },')
    return '\n'.join(out) + '\n'


if __name__ == '__main__':
    text = make()
    if '--check' in sys.argv:
        have = open(OUT, encoding='utf-8').read() if os.path.exists(OUT) else ''
        if have != text:
            print('src/sim/Songs.inc is out of date: run tools/make_songs.py')
            sys.exit(1)
        print('Songs.inc up to date')
    else:
        open(OUT, 'w', encoding='utf-8', newline='\n').write(text)
        print('wrote', OUT)
