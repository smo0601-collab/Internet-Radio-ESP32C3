#!/bin/sh
# Passt ESP32-audioI2S für RetroRadio (ESP32-S3 SuperMini, 4 MB Flash, 2 MB Quad-PSRAM) an.
#  1. Decoder für Opus und Vorbis abschalten: mit allen Decodern ist die Firmware ~2,1 MB groß und
#     passt bei 4 MB Flash nicht zweimal (für Updates über WLAN) in den Speicher.
#  2. AAC: SBR im "Low Power"-Modus (reelle statt komplexe QMF-Bänke, ohne Parametric Stereo).
#     Etwa halber Rechenaufwand für HE-AAC; das Radio gibt ohnehin Mono aus.
#  3. Arbeitsspeicher der Decoder bevorzugt im internen RAM statt im PSRAM. Das Quad-PSRAM ist für
#     die ständigen Zugriffe der Decoder zu langsam (HE-AAC brauchte über 90 % eines Kerns).
#     Es bleiben immer mindestens 80 KB internes RAM frei (WLAN, TLS), sonst wie bisher PSRAM.
# Aufruf: tools/patch_audioi2s.sh <Pfad zur Bibliothek ESP32-audioI2S>
set -e
L="$1/src"
F="$L/Audio.cpp"
[ -f "$F" ] || { echo "nicht gefunden: $F"; exit 1; }
sed -i -e 's|^\( *\)if (type == "OPUS") return|\1// RetroRadio: Opus abgeschaltet (Flash-Platz)  if (type == "OPUS") return|' \
       -e 's|^\( *\)if (type == "VORBIS") return|\1// RetroRadio: Vorbis abgeschaltet (Flash-Platz)  if (type == "VORBIS") return|' "$F"
python3 - "$L" <<'PY'
import sys, re, os
L = sys.argv[1]
def patch(path, fn):
    s = open(path).read()
    if 'rr_fast_alloc' in s or 'RetroRadio: SBR_LOW_POWER' in s:
        print('schon angepasst:', path); return
    t = fn(s)
    if t == s: raise SystemExit('Muster nicht gefunden in ' + path)
    open(path, 'w').write(t); print('angepasst:', path)

HELPER = r'''
#ifndef RR_FAST_ALLOC_DEFINED
#define RR_FAST_ALLOC_DEFINED
// RetroRadio: Decoder-Arbeitsspeicher bevorzugt intern (schneller als Quad-PSRAM),
// solange danach noch mindestens 80 KB internes RAM frei bleiben.
static inline void* rr_fast_alloc(size_t n, bool zero) {
    if (n >= 64 && n <= 49152 && heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > n + 81920) {
        void* p = zero ? heap_caps_calloc(1, n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) : heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        if (p) return p;
    }
    return zero ? heap_caps_calloc(1, n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}
#endif
'''

# 2. SBR low power
def f_settings(s):
    return s.replace('// #define SBR_LOW_POWER', '#define SBR_LOW_POWER // RetroRadio: SBR_LOW_POWER (halber Aufwand, ohne PS)', 1)
patch(os.path.join(L, 'aac_decoder/libfaad/aac_settings.h'), f_settings)

# 3a. faad: alle PSRAM-Anforderungen über rr_fast_alloc
def f_faad(s):
    # verlorene Anforderung im Original (Speicherleck, Ergebnis wird nie benutzt) entfernen
    s = re.sub(r'\n[ \t]*heap_caps_malloc\(sizeof\(codeword_t\) \* 512, MALLOC_CAP_SPIRAM \| MALLOC_CAP_8BIT\);', '\n', s, count=1)
    s = s.replace('heap_caps_calloc(len, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)', 'rr_fast_alloc((len) * (size), true)')
    s = re.sub(r'heap_caps_malloc\(([^;]*?), MALLOC_CAP_SPIRAM \| MALLOC_CAP_8BIT\)', r'rr_fast_alloc(\1, false)', s)
    s = s.replace('#include "neaacdec.h"\n', '#include "neaacdec.h"\n#include "esp_heap_caps.h"\n' + HELPER, 1)
    return s
patch(os.path.join(L, 'aac_decoder/libfaad/neaacdec.cpp'), f_faad)

# 3b. ps_ptr: Einzelobjekte (Decoder-Zustände, z. B. MP3) bevorzugt intern
def f_psptr(s):
    a = '''            raw_mem = heap_caps_malloc(sizeof(T), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); // allocated im PSRAM'''
    b = '''            raw_mem = rr_fast_alloc(sizeof(T), false); // RetroRadio: bevorzugt internes RAM'''
    if a not in s: return s
    s = s.replace(a, b, 1)
    s = s.replace('#include "esp_heap_caps.h"\n', '#include "esp_heap_caps.h"\n' + HELPER, 1)
    return s
patch(os.path.join(L, 'psram_unique_ptr.hpp'), f_psptr)
PY
grep -n 'RetroRadio:' "$F" "$L/aac_decoder/libfaad/aac_settings.h" | head
grep -c 'rr_fast_alloc' "$L/aac_decoder/libfaad/neaacdec.cpp" "$L/psram_unique_ptr.hpp"
