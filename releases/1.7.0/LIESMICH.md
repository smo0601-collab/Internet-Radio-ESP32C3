**RetroRadio 1.7.0**: Diagnose-Funktion und Maßnahmen gegen hackende Wiedergabe.

### Neu: Diagnose
- **Fehlerprotokoll**, das Abstürze und Neustarts übersteht. Nach einem Absturz wird es zusätzlich dauerhaft gespeichert (`/absturz.txt`).
- **Web-Oberfläche → Diagnose:** Laufzeit, Grund des letzten Starts (z. B. Absturz oder Spannungseinbruch), Speicher, WLAN-Signal und Trenngrund, Datenrate, Audio-Last, Aussetzer. Das Protokoll lässt sich anzeigen, als Textdatei herunterladen und löschen.
- **Am Radio:** Menü → Info, dann **^**/**v** für die Seite „Diagnose“.
- Aussetzer werden getrennt gezählt: **Puffer leer** (Netz zu langsam) und **Ausgabe blockiert** (Prozessor überlastet). So lässt sich die Ursache für Hacken eingrenzen.
- **Update-Wächter:** Kommen bei einem Firmware-Update 30 s lang keine Daten, startet das Radio neu. Fortschritt und freier Speicher stehen im Protokoll.

### Gegen hackende Wiedergabe
- Der Ausgabepuffer zum Verstärker ist doppelt so groß (≈ 130 ms statt 65 ms).
- Ausgaben auf die USB-Schnittstelle warten nicht mehr, wenn kein Serieller Monitor offen ist. Vorher konnte das die Wiedergabe kurz anhalten.
- Der Audio-Task hat eine höhere Priorität. Der Stream-Puffer ist auf 64 KB begrenzt (≈ 4 s), damit mehr Speicher für das WLAN bleibt.

### Einspielen
- **Von 1.6.2:** Web-Oberfläche → Firmware-Update → `RetroRadio_1.7.0_update.bin`
- **Von 1.6 oder 1.6.1:** einmalig per USB (Arduino IDE, Partition „Minimal SPIFFS … with OTA“), weil das Web-Update dort hängen bleiben kann.
- **Ohne Arduino IDE:** `RetroRadio_1.7.0_erstinstallation.bin` mit https://espressif.github.io/esptool-js/ an `0x0` schreiben. Das löscht die Einstellungen.

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
