**RetroRadio 1.7.1**: Das Web-Update nennt jetzt den Grund, wenn es nicht klappt.

### Verbessert
- Fehler beim Update über die Web-Oberfläche erscheinen im Klartext, zum Beispiel:
  - **Kein Update-Bereich:** Beim Hochladen per USB war ein falsches Partition Scheme eingestellt, etwa „Huge APP“. Lösung: einmal per USB mit „Minimal SPIFFS (… with OTA)“ hochladen.
  - **Datei zu groß:** Es wurde die `_erstinstallation.bin` statt der `_update.bin` gewählt.
  - **Keine ESP32-Firmware** oder **Firmware für einen anderen Chip**.
- Der Browser prüft die Datei schon vor dem Hochladen.
- Diagnose → Zeile „Partitionen“ zeigt, ob Updates über WLAN überhaupt möglich sind. Fehlt der Update-Bereich, steht beim Start eine Warnung im Protokoll.
- Enthält alles aus 1.7.0 (Diagnose, Maßnahmen gegen Hacken).

### Einspielen
Funktioniert das Web-Update auf deinem Radio noch nicht, spiel 1.7.1 einmal **per USB aus der Arduino IDE** ein, mit Partition Scheme **„Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)“**. Danach geht es über Web-Oberfläche → Firmware-Update → `RetroRadio_1.7.1_update.bin`.

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
