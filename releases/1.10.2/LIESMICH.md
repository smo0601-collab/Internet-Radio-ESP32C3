**RetroRadio 1.10.2**: Senderwechsel ohne Störgeräusch, kein Absturz mehr beim Start.

### Behoben
- **Störgeräusch beim Senderwechsel, danach Stille** (kam mit 1.10.1). Beim Umschalten lief der Ausgang zum Verstärker weiter. Jetzt wird er wie in der Audio-Bibliothek vorgesehen angehalten. Beim nächsten Sender wird er mit Stille vorgefüllt, auf die Abtastrate gestellt und wieder gestartet. Er wird dabei weiterhin nicht gelöscht und neu angelegt, denn das war die Ursache des Absturzes in 1.9.3.
- **Absturz direkt nach dem Start** (Speicherabzug 1.10.1: `HTTPClient::connect → hostByName → DNS → udp_new → assert`): Die Uhrzeit-Abfrage (SNTP) und der erste Stream haben gleichzeitig Namen aufgelöst. Das verträgt der Netzwerk-Stack nicht. Die Zeitserver sind jetzt als IP-Adressen eingetragen (time.cloudflare.com, time.google.com), SNTP braucht damit keine Namensauflösung mehr. Wahrscheinlich war das auch die Ursache des Absturzes nach dem Update auf 1.9.1.

### Einspielen
Web-Oberfläche → System → Firmware-Update → `RetroRadio_1.10.2_update.bin`. Danach unter Diagnose „Löschen“ drücken, damit ein neuer Speicherabzug eindeutig ist.

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
