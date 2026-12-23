#!/bin/sh
# Logik-Tests auf dem PC (braucht nur python3 und g++)
set -e
cd "$(dirname "$0")"
T=$(mktemp -d)
python3 - "$T/sketch_teile.inc" <<'PY'
import sys
s = open('../RetroRadio/RetroRadio.ino', encoding='utf-8').read()
def cut(a, b): i = s.index(a); return s[i:s.index(b, i)]
out  = cut('#define AL_FADE_MS', '// Standby übersteht')
out += cut('static bool inOffWindow', 'static void setDispSleep')
out += cut('static void enterStandby(bool on) {', '// ---------------- Wecker')
out += cut('// ---------------- Wecker ----------------\nstatic void saveAlarm', '// ---------------- An-/Auszeit')
out += cut('static bool urlOk(', 'static String stationsToText')
out += cut('static uint16_t parseHm', 'static void saveSched')
open(sys.argv[1], 'w').write(out)
PY
g++ -std=c++17 -w -DRR_S3=0 -fsanitize=address,undefined -I"$T" logic_test.cpp -o "$T/t"
"$T/t"
rm -rf "$T"
