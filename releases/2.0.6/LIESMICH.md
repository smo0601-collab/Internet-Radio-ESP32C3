**RetroRadio 2.0.6**: neue Anzeige „Klangfigur“ statt „Tropfen“.

### Neu
- **Anzeige „Klangfigur“:** Sie sieht aus wie Eisenstaub oder Sand auf einer schwingenden Platte (Chladni-Figuren). 320 Körnchen werden dort gerüttelt, wo die Platte schwingt, und sammeln sich auf den ruhigen Knotenlinien zu einem Muster. Je lauter die Musik, desto stärker springen sie. Bei einem kräftigen Schlag wechselt die Schwingungsform, frühestens nach 5 und spätestens nach 10 Sekunden. Der Staub wandert dann zur neuen Figur.
- Die Anzeige „Tropfen“ ist entfallen. Wer sie eingestellt hatte, sieht nach dem Update die Klangfigur.

### Behoben (ESP32-S3)
- Direkt nach dem Start oder Senderwechsel erschien fälschlich „Decoder zu langsam“, weil die Messung den Verbindungsaufbau mitgezählt hat.
- Format und Abtastrate in der Diagnose werden laufend aktualisiert. Bisher blieb dort manchmal 48000 Hz stehen.

Update über System → Update (C3 und S3).
