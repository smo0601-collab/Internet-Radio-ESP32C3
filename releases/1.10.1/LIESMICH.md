**RetroRadio 1.10.1**: Absturz beim Senderwechsel behoben.

### Behoben
- **Absturz beim Senderwechsel bzw. Start eines Streams.** Gefunden über den Speicherabzug (Firmware 1.9.3, Task „audio“):
  `openStream → AudioGeneratorMP3a::begin → AudioOutputI2S::begin → i2s_register_channel → assert`

  Die Audio-Bibliothek gab bei jedem Senderwechsel den I2S-Ausgang samt rund 18 KB DMA-Puffer frei und legte ihn neu an. War der Speicher gerade knapp oder zerstückelt (im Protokoll zeitweise nur 6 KB frei), schlug das Anlegen fehl, und die Bibliothek brach mit `assert` ab.

  Jetzt bleibt der I2S-Ausgang dauerhaft offen. Beim Senderwechsel wird nur Stille hineingeschrieben. Nur vor einem Firmware-Update wird er wirklich abgebaut, damit das WLAN genug Speicher hat.
- Das dürfte auch den einzelnen Absturz nach dem Update auf 1.9.1 erklären, der ebenfalls beim Verbinden passierte.

### Einspielen
Web-Oberfläche → System → Firmware-Update → `RetroRadio_1.10.1_update.bin`

Danach unter Diagnose einmal „Löschen“ drücken. So ist der alte Speicherabzug weg, und ein neuer Absturz wäre gleich zu erkennen.

Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
