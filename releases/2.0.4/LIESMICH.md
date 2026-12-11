**RetroRadio 2.0.4**: ESP32-S3, weniger Hacken bei https/AAC.

Die CPU-Messung aus 2.0.3 hat die Ursache gezeigt: Beim HE-AAC-Sender brauchte der Decoder über 90 % eines Kerns, Kern 0 war voll ausgelastet. Bei MP3 waren es etwa 50 %, der Empfang allein brauchte knapp 30 %.

### Änderungen (ESP32-S3)
- **Decoder-Speicher intern:** Die Arbeitsspeicher der Decoder (AAC/HE-AAC, MP3) legt die Bibliothek jetzt bevorzugt ins schnelle interne RAM statt ins Quad-PSRAM. Das PSRAM des SuperMini ist für die vielen kleinen Zugriffe der Decoder zu langsam. Es bleiben immer mindestens 80 KB internes RAM für WLAN und TLS frei, der Rest kommt wie bisher ins PSRAM. Der große Empfangspuffer bleibt im PSRAM.
- **Empfang sparsamer:** Beim Spielen wird höchstens alle 5 ms nachgeladen (bei über 40 % Puffer alle 10 ms). Bisher waren es bei Live-Streams bis zu 1000 Durchläufe pro Sekunde.
- Nebenbei behoben: ein Speicherleck in der AAC-Fehlerkorrektur der Bibliothek.

In der Diagnose zeigt die Zeile **CPU**, ob es gereicht hat. Gut wäre: PeriodicTask deutlich unter 70 % beim AAC-Sender, „Echtzeit“ bei 99–100 %.

Update über System → Update: `RetroRadio_2.0.4_S3_update.bin` (C3: `RetroRadio_2.0.4_update.bin`, keine Änderung der Funktion).
