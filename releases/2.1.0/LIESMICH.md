**RetroRadio 2.1.0**: sechs neue Anzeigen, echtes Spektrum auf beiden Chips.

### Neue Anzeigen (Menü → Anzeige oder Web-Oberfläche → Anzeige)
- **Magisches Auge:** die leuchtende Abstimmanzeige alter Röhrenradios. Der Schattenfächer schließt sich mit dem Pegel.
- **Kassette:** Die Spulen drehen sich, das Band wandert (10 Minuten je Seite). Dazu Zählwerk, Sendername auf dem Etikett und Pegelstreifen.
- **Lautsprecher:** Die Membran pumpt mit der Musik, bei Schlägen laufen Schallwellen nach außen.
- **Sternenflug:** Sterne fliegen auf dich zu. Das Tempo folgt dem Pegel, bei Schlägen gibt es einen Warp-Stoß.
- **Wasserfall:** Das Frequenzspektrum läuft von oben nach unten durch (etwa 3 Sekunden).
- **Kreis-Spektrum:** Frequenzstrahlen rund um ein Oval, in der Mitte die Uhrzeit.

### Frequenzanalyse
- Das Radio rechnet das Spektrum jetzt selbst (256-Punkt-FFT, 32 Bänder bis 11 kHz). Der **C3** zeigt damit im Equalizer erstmals ein echtes Spektrum statt nachgeahmter Balken.
- **S3:** Die Analyse läuft auf dem Kern der Anzeige. Bisher rechnete die Audio-Bibliothek sie auf dem ohnehin vollen Decoder-Kern. Bei AAC-Sendern mit der Equalizer-Anzeige gab es dadurch kurze Knackser.
- Die Anzeige „Klangfigur“ rechnet ihre Winkel jetzt über eine Tabelle. Das entlastet vor allem den C3, der keine Gleitkomma-Einheit hat.

Update über System → Update (C3 und S3).
