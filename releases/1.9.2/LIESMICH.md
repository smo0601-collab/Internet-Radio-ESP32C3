**RetroRadio 1.9.2**: Die Diagnose zeigt, wo ein Absturz passiert ist.

### Neu
- **Speicherabzug nach Abstürzen:** Bei einem Absturz legt der ESP32 selbst einen Speicherabzug im Flash ab. Die Diagnose liest ihn jetzt aus und zeigt:
  - den Programmteil (Task), in dem es passiert ist,
  - die Adresse und die Art des Fehlers,
  - mögliche Rücksprungadressen.

  Die Angaben stehen auch im Absturz-Protokoll. „Löschen“ entfernt den Abzug.
- Jedes Release enthält jetzt die `RetroRadio_<Version>_debug.elf`. Damit lassen sich die Adressen Funktionen im Quellcode zuordnen. Die Datei ist auch für 1.9.1 nachgereicht.

### Einspielen
Web-Oberfläche → System → Firmware-Update → `RetroRadio_1.9.2_update.bin`

Ein Speicherabzug, der schon vor dem Update im Flash lag, bleibt erhalten und erscheint danach unter Diagnose.

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
