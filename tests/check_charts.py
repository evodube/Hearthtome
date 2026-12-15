#!/usr/bin/env python3
# Hearthtome - learn spell tomes by a rite.
# Copyright (C) 2026 evodube. GPL-3.0 (LICENSE.txt).
#
# The C++ charts against the preview's own (tests/charts_ref.json, dumped from the preview): every rune of every chart
# (5 schools x 5 tomes x 4 difficulties) at the same time, lane, pitch, length and hold end.
#   ./rite_test --charts > charts.json && python3 tests/check_charts.py charts.json
import json, os, sys

ref = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'charts_ref.json')))
got = json.load(open(sys.argv[1]))
bad = 0
for key, r in ref.items():
    g = got.get(key)
    if not g or g['N'] != r['N'] or len(g['notes']) != len(r['notes']):
        print('MISMATCH', key, 'bars/runes', r['N'], len(r['notes']), 'vs', g and (g['N'], len(g['notes'])))
        bad += 1
        continue
    for i, (a, b) in enumerate(zip(r['notes'], g['notes'])):
        if a[1] != b[1] or any(abs(x - y) > 2e-4 for x, y in zip(a[:1] + a[2:], b[:1] + b[2:])):
            print('MISMATCH', key, 'rune', i, a, b)
            bad += 1
            break
print(f'{len(ref)} charts, {sum(len(r["notes"]) for r in ref.values())} runes: ' + ('all match the preview' if not bad else f'{bad} differ'))
sys.exit(1 if bad else 0)
