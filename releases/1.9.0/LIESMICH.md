**RetroRadio 1.9.0**: 6 Anzeigen für das Display.

![Die 6 Anzeigen](https://raw.githubusercontent.com/smo0601-collab/Internet-Radio-ESP32C3/main/docs/Anzeigen.png)

### Neu
- **Anzeigen für den Radio-Bildschirm**, auswählbar im neuen Reiter **Anzeige** der Web-Oberfläche oder am Radio unter **Menü → Anzeige**:
  1. **Klassisch:** wie bisher, mit Senderskala
  2. **Große Uhr:** Uhrzeit per NTP, dazu Sender und Titel
  3. **VU-Meter:** analoges Zeigerinstrument, folgt dem echten Pegel der Musik
  4. **Equalizer:** 16 Pegelbalken mit Spitzenwert-Anzeige
  5. **Zeichenregen:** fallende Zeichen, der Sender steht in der Mitte
  6. **Snake:** Eine Schlange fährt von selbst, frisst Punkte und wächst.
- Der Audio-Ausgang misst dafür den Spitzenpegel, und zwar vor der Lautstärkeregelung.
- Beim Senderwechsel erscheint kurz die klassische Ansicht mit der Skala.

### Einspielen
Web-Oberfläche → System → Firmware-Update → `RetroRadio_1.9.0_update.bin`

Die Bilder der Anzeigen sind mit dem echten Zeichencode und der U8g2-Bibliothek auf dem PC erzeugt. Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet. Bitte unter Diagnose prüfen, ob „Ausgabe blockiert“ bei den animierten Anzeigen 0 bleibt.
