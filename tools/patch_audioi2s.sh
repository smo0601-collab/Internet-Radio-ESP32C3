#!/bin/sh
# Schaltet in ESP32-audioI2S die Decoder für Opus und Vorbis ab.
# Grund: Mit allen Decodern ist die Firmware ~2,1 MB groß und passt bei 4 MB Flash nicht mehr
# zweimal (für Updates über WLAN) in den Speicher. Internetradio nutzt praktisch nur MP3 und AAC;
# FLAC und WAV bleiben ebenfalls. Der Linker entfernt den Code der abgeschalteten Decoder.
# Aufruf: tools/patch_audioi2s.sh <Pfad zur Bibliothek ESP32-audioI2S>
set -e
F="$1/src/Audio.cpp"
[ -f "$F" ] || { echo "nicht gefunden: $F"; exit 1; }
sed -i -e 's|^\( *\)if (type == "OPUS") return|\1// RetroRadio: Opus abgeschaltet (Flash-Platz)  if (type == "OPUS") return|' \
       -e 's|^\( *\)if (type == "VORBIS") return|\1// RetroRadio: Vorbis abgeschaltet (Flash-Platz)  if (type == "VORBIS") return|' "$F"
grep -n 'RetroRadio:' "$F"
