#!/usr/bin/env python3
"""app/texts_XX.txt (UTF-8) -> texts.inc im GEOS-Zeichensatz.
Aufruf: gen_texts.py de|en ziel.inc"""
import sys
from pathlib import Path
GEOS = {'Ä': 0x80, 'Ö': 0x85, 'Ü': 0x86, 'ä': 0x8a, 'ö': 0x9a, 'ü': 0x9f,
        'ß': 0xa7, '©': 0xa9, '«': 0xc7, '»': 0xc8}
root = Path(__file__).resolve().parent.parent
out = ['; erzeugt von tools/gen_texts.py - nicht von Hand aendern']
for line in (root / 'app' / f'texts_{sys.argv[1]}.txt').read_text('utf-8').split('\n'):
    if not line.strip() or line.startswith('#'):
        continue
    name, text = line.split('= ', 1)
    text = text.replace('\\x01', '\x01')
    data = [GEOS[c] if c in GEOS else ord(c) for c in text]
    if max(data, default=0) > 255 or any(b > 126 and b not in GEOS.values() for b in data):
        sys.exit('Zeichen fehlt im GEOS-Zeichensatz: ' + line)
    out.append(f's_{name.strip()}: db ' + ','.join(map(str, data + [0])))
Path(sys.argv[2]).write_text('\n'.join(out) + '\n', 'ascii')
