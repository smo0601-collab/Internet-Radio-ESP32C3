**RetroRadio 2.0.2**: Korrekturen für den ESP32-S3 nach dem ersten Test auf echter Hardware.

### ESP32-S3
- **Lautstärke:** Die Kennlinie entspricht jetzt der des C3. Bisher lag Stufe 9 von 20 bei etwa −37 dB und war damit kaum hörbar. Jetzt sind es etwa −14 dB.
- **Hacken:** Der Decoder der Audio-Bibliothek läuft jetzt allein auf Kern 1. Bisher teilte er sich Kern 0 mit WLAN und TLS und kam bei HE-AAC-Sendern zusammen mit animierten Anzeigen (besonders Equalizer) nicht hinterher. WLAN, TLS und der Empfang laufen fest auf Kern 0.
- **VU-Meter:** 6 dB empfindlicher, das Oszilloskop ebenso.
- **Diagnose:** Neu sind die Zeilen „Ausgabe blockiert / längste Pause“ und „Echtzeit“ (unter 98 % kommt der Decoder nicht hinterher). Ist er zu langsam, steht im Protokoll eine Zeile mit der gerade gewählten Anzeige.

### ESP32-C3
Keine Änderung der Funktion.

Update über System → Update: `RetroRadio_2.0.2_S3_update.bin` bzw. `RetroRadio_2.0.2_update.bin`.
