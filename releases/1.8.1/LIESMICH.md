**RetroRadio 1.8.1**: Die Reiter der Web-Oberfläche funktionieren wieder.

### Behoben
- **Reiter ließen sich nicht wählen, das Firmware-Update war nicht erreichbar.** Der Browser hatte nach dem Update auf 1.8.0 noch das alte Stylesheet aus seinem Zwischenspeicher verwendet, darin fehlten die Regeln für die Reiter. Das Stylesheet wird jetzt mit der Versionsnummer geladen, nach jedem Update also neu. Die Regeln für die Reiter stehen zusätzlich direkt in der Seite.

### Einspielen
- **Wenn die Reiter bei dir nicht gehen:** Seite einmal ohne Zwischenspeicher laden. Am PC geht das mit Strg+F5 oder Strg+Umschalt+R, am Handy über Browser-Einstellungen → Browserdaten/Cache löschen oder ein privates Fenster. Dann System → Firmware-Update → `RetroRadio_1.8.1_update.bin`.
- **Oder ohne Web-Oberfläche:** per WLAN aus der Arduino IDE (Port „retroradio“) oder per USB.

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
