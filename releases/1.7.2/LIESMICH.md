**RetroRadio 1.7.2**: mehr freier Speicher während der Wiedergabe.

### Behoben
- **Speicher lief fast leer:** Laut Diagnose blieben beim Abspielen nur 13–26 KB frei, zeitweise nur 1 KB. Das WLAN bekommt dann keine Empfangspuffer mehr, der Stream kommt zu langsam an und die Wiedergabe setzt aus. Der Stream-Puffer lässt jetzt 120 KB statt 80 KB frei und wird damit meist rund 40 KB groß (≈ 2,5 s). Der Ausgabepuffer zum Verstärker hat 8 statt 10 Blöcke (≈ 105 ms).
- **Diagnose:**
  - Die falsche Warnung „Audio-Task reagiert seit 4294967 s nicht“ erscheint nicht mehr.
  - Senderwechsel zählen nicht mehr als „Ausgabe blockiert“.
  - Der Startgrund steht mit Code im Protokoll, zum Beispiel „Neustart über USB“.

### Einspielen
Web-Oberfläche → Firmware-Update → `RetroRadio_1.7.2_update.bin`

Danach bitte ein paar Minuten Musik laufen lassen und unter Diagnose nachsehen. Während der Wiedergabe sollten über 30 KB Speicher frei sein.

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
