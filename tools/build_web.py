#!/usr/bin/env python3
"""Erzeugt RetroRadio/webui.h aus web/ (komprimiert, spart ~25 KB Flash).
Nach jeder Änderung in web/ ausführen.  --check: nur prüfen, ob webui.h aktuell ist (CI)."""
import gzip, os, sys
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
rd = lambda n: open(os.path.join(R, 'web', n), encoding='utf-8').read()
css = rd('style.css')
parts = {'MAIN_GZ': rd('main.html').replace('/*CSS*/', css), 'SETUP_GZ': rd('setup.html'), 'SAVED_GZ': rd('saved.html'), 'STYLE_GZ': css}
out = ['// RetroRadio – Web-Oberfläche, gzip-komprimiert.',
       '// AUTOMATISCH ERZEUGT aus web/ mit tools/build_web.py - nicht von Hand ändern.', '#pragma once', '#include <Arduino.h>', '']
for name, txt in parts.items():
    b = bytearray(gzip.compress(txt.encode('utf-8'), 9, mtime=0)); b[9] = 255
    out.append(f'// {len(txt.encode())} -> {len(b)} Bytes')
    out.append(f'const uint8_t {name}[{len(b)}] PROGMEM = {{')
    out += ['  ' + ','.join(str(x) for x in b[i:i+32]) + ',' for i in range(0, len(b), 32)]
    out.append('};')
new = '\n'.join(out) + '\n'
p = os.path.join(R, 'RetroRadio', 'webui.h')
if '--check' in sys.argv:      # Inhalt vergleichen, nicht Bytes: zlib-Fassungen packen verschieden
    import re
    old = open(p, encoding='utf-8').read()
    for name, txt in parts.items():
        m = re.search(name + r'\[\d+\] PROGMEM = \{(.*?)\};', old, re.S)
        got = gzip.decompress(bytes(int(x) for x in m.group(1).replace('\n', '').split(',') if x.strip())).decode() if m else ''
        if got != txt: sys.exit(f'webui.h ist nicht aktuell ({name}): python3 tools/build_web.py ausführen')
    print('webui.h ist aktuell'); sys.exit()
open(p, 'w', encoding='utf-8').write(new)
for l in out:
    if '->' in l: print(l)
