**RetroRadio 1.9.1**: Anzeigen, die sich mit der Musik bewegen.

![Die 5 Anzeigen](https://raw.githubusercontent.com/smo0601-collab/Internet-Radio-ESP32C3/main/docs/Anzeigen.png)

### Geändert
- **Entfernt:** Große Uhr, Zeichenregen, Snake
- **Neu: Oszilloskop.** Zeigt die echte Wellenform der Musik, live aus dem Audio-Ausgang. Das Bild steht still, weil es auf den Nulldurchgang triggert, und leise Stellen werden automatisch verstärkt.
- **Neu: Welle.** Drei überlagerte Sinuskurven, Höhe und Tempo folgen dem Pegel der Musik.
- Die Anzeigen sind jetzt: Klassisch · VU-Meter · Equalizer · Oszilloskop · Welle. Die Auswahl springt nach dem Update einmal auf „Klassisch“ zurück.

### Einspielen
Web-Oberfläche → System → Firmware-Update → `RetroRadio_1.9.1_update.bin`

Die Bilder der Anzeigen sind mit dem echten Zeichencode und der U8g2-Bibliothek auf dem PC erzeugt. Gebaut mit ESP32-Core 3.3.12 und ESP8266Audio 2.4.3 (GitHub Actions). Nicht auf echter Hardware getestet.
