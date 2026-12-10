**RetroRadio 1.10.0**: Klangregler für Bass, Mitten und Höhen.

### Neu
- **3-Band-Klangregler**, je −10 bis +10 dB:
  - **Am Radio:** Menü → **Klang**. ▲/▼ ändern den Wert, OK wechselt die Zeile (lang gedrückt: alles auf 0), ≡ speichert.
  - **Web-Oberfläche:** unter der Lautstärke „Klang: Bass · Mitten · Höhen“ aufklappen. Dort gibt es drei Schieberegler und „Klang zurücksetzen“.
- Die Filter liegen bei 200 Hz (Bass), 1 kHz (Mitten) und 4 kHz (Höhen). Sie rechnen in Festkomma, weil der ESP32-C3 keine Gleitkomma-Einheit hat. Auf dem PC gemessen treffen sie die Sollwerte auf 0,1 dB genau.
- Bei Anhebungen wird das Signal vorher etwas abgesenkt, damit nichts übersteuert. Stehen alle drei Regler auf 0, wird gar nicht gefiltert.
- Die Einstellung bleibt gespeichert.

### Einspielen
Web-Oberfläche → System → Firmware-Update → `RetroRadio_1.10.0_update.bin`

Bitte danach unter Diagnose prüfen, ob die Audio-Last mit eingeschaltetem Klangregler unter 85 % bleibt. Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
