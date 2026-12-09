**RetroRadio 1.8.0**: Web-Oberfläche mit Reitern und An-/Auszeit.

### Neu
- **Reiter in der Web-Oberfläche:** Sender · Liste · Zeiten · System · Diagnose. Senderanzeige, Start/Stopp und Lautstärke bleiben immer oben.
- **An- und Auszeit** (Reiter „Zeiten“) statt des Helligkeitsreglers. Jeden Tag zur Auszeit wahlweise
  - **nur das Display aus:** Ein Tastendruck schaltet es für 30 s ein, oder
  - **das Radio in Standby:** Zur Anzeit geht es wieder an und spielt.

  Die Uhrzeit holt das Radio per NTP aus dem Internet, Sommer- und Winterzeit stellt es selbst um. Zwischendurch kannst du jederzeit von Hand ein- und ausschalten.
- **Update-Text korrigiert:** Er verweist jetzt auf die `…_update.bin` aus den GitHub-Releases und zeigt die installierte Version.
- Die Diagnose zeigt Uhrzeit und Zeitplan.

Die Helligkeit lässt sich weiterhin am Radio einstellen (Menü → Helligkeit).

### Einspielen
Web-Oberfläche → Firmware-Update → `RetroRadio_1.8.0_update.bin`

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
