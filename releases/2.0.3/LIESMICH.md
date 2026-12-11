**RetroRadio 2.0.3**: Anzeigen wieder flüssig, VU-Meter mit mehr Bewegung, CPU-Messung in der Diagnose.

### ESP32-S3
- **Aufteilung der Kerne neu:** Kern 0 hat WLAN und den Decoder, Kern 1 Anzeige, Bedienung und Empfang (https/TLS). In 2.0.2 lief der Decoder auf Kern 1 und hat den Anzeigen fast alle Rechenzeit genommen.
- **Weniger Last neben dem Decoder:** Bei gut gefülltem Puffer wird nur noch alle 10 ms nachgeladen statt jede Millisekunde. Steht der Klang auf 0/0/0, ist der Klangfilter aus.
- **Diagnose → CPU:** Auslastung beider Kerne und der größten Tasks (PeriodicTask = Decoder, audio = Empfang, loopTask = Anzeige). Hackt es noch, steht im Protokoll eine Zeile „Decoder zu langsam“ mit diesen Werten.

### Beide Chips
- **VU-Meter:** Es misst den Mittelwert der Musik statt der Spitzen, wie ein echtes VU-Meter. Der Zeiger klebt nicht mehr oben und bewegt sich mit der Musik. Er reagiert schneller und fällt schneller zurück. Die +6 dB aus 2.0.2 sind zurückgenommen.

Update über System → Update: `RetroRadio_2.0.3_S3_update.bin` bzw. `RetroRadio_2.0.3_update.bin`.
