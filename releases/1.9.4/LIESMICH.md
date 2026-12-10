**RetroRadio 1.9.4**: Die unteren beiden Tasten sind richtig zugeordnet.

### Behoben
- In 1.9.3 waren OK und ≡ vertauscht: Die unterste Taste ≡ wechselte den Sender und zeigte dabei kurz die Senderskala, OK öffnete das Menü. Jetzt gilt von oben nach unten: **▲ lauter, ▼ leiser, OK Sender weiter, ≡ Menü** (lang gedrückt: Standby).
- Zuordnung: oben GPIO 20, dann 10, 0, unten 1.

### Einspielen
Web-Oberfläche → System → Firmware-Update → `RetroRadio_1.9.4_update.bin`. Das Menü erreichst du bis zum Update mit der OK-Taste (3. von oben).

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions).
