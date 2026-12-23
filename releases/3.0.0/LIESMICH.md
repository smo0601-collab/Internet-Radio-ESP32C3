**RetroRadio 3.0.0**: Wecker, Sendersuche, Update per Klick und viele Verbesserungen unter der Haube. Für C3 und S3.

### Neu
- **Wecker** (Menü → Wecker oder Web → Zeiten): Wochentage, eigener Sender und eigene Lautstärke. Die Musik wird in 45 s lauter. OK = 9 min schlummern, ≡ = aus. Spielt der Sender 25 s lang nicht, piept das Radio.
- **Sender suchen** (Web → Liste): Name eingeben, am Radio probehören, mit einem Klick in die Liste übernehmen. Angezeigt wird nur, was der jeweilige Chip abspielen kann.
- **Update per Klick** (Web → System): „Nach Update suchen“, dann „Jetzt installieren“. Den Download macht der Browser.
- **Sicherung** (Web → System): alle Einstellungen, Wecker und Sender in einer Datei, ohne Passwörter.
- **Uhr im Standby** (Web → Zeiten, ab Werk aus): dunkel, wandert jede Minute ein Stück, damit nichts einbrennt.
- **Anzeige „Automatisch“:** wechselt alle 2 Minuten zu einer anderen Anzeige.
- **Schlaf-Timer** blendet die Musik in den letzten 30 s aus.

### Zuverlässiger
- **Rückfall bei Updates:** Eine neue Firmware gilt erst nach 20 s Laufzeit als gut. Stürzt sie vorher ab, startet das Radio wieder die vorige. Zieh deshalb direkt nach einem Update 20 s lang nicht den Stecker.
- **Senderliste** übersteht einen Stromausfall beim Speichern. Eine einzelne unbrauchbare Zeile löscht nicht mehr die ganze Liste.
- **Behoben:** möglicher Absturz auf dem S3, weil zwei Programmteile gleichzeitig auf die CPU-Zeile der Diagnose zugriffen.
- **Hängende Sender (S3):** Kommen 10 s lang keine Daten, verbindet das Radio neu. Reagiert der Audio-Teil 90 s nicht, startet es neu.
- **Standby** bleibt nach einem Absturz oder Update erhalten, das Radio spielt nicht mehr mitten in der Nacht los.
- Beim Umsortieren der Liste läuft der aktuelle Sender weiter.

### Schneller und sicherer
- **S3:** AAC- und MP3-Decoder sind auf Tempo statt auf Größe übersetzt.
- Die Web-Oberfläche liegt komprimiert im Flash und lädt schneller.
- Fremde Webseiten können das Radio nicht mehr im Hintergrund fernsteuern (Schutz gegen CSRF).
- Vor dem Update prüft die Web-Oberfläche, ob die Datei zum Chip passt.

### Einspielen
System → Datei hochladen: **S3** `RetroRadio_3.0.0_S3_update.bin`, **C3** `RetroRadio_3.0.0_update.bin`. Ab dann geht es per Klick. Einstellungen und Sender bleiben erhalten.

Geprüft mit automatischen Tests am PC (Wecker, Zeiten, Senderliste, Web-Oberfläche). **Auf echter Hardware noch nicht getestet.**
