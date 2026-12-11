**RetroRadio 2.0.0**: unterstützt jetzt auch den **ESP32-S3 SuperMini**.

### Neu: ESP32-S3 SuperMini (ESP32-S3FH4R2, 4 MB Flash, 2 MB PSRAM)
Dieselbe Firmware wie für den C3 mit Bedienung, Web-Oberfläche, Anzeigen, Klangregler, An-/Auszeit und Diagnose. Der Audio-Teil läuft auf dem S3 aber mit **ESP32-audioI2S 4.0.1**:
- **https://** und http://
- **MP3, AAC und HE-AAC (AAC+), FLAC, WAV**. Opus und Vorbis sind abgeschaltet, sonst passt die Firmware mit Updates über WLAN nicht in 4 MB Flash.
- **Playlisten** direkt als Sender-URL: .m3u, .pls, .m3u8 (HLS)
- **Puffer ≈ 640 KB im PSRAM**, das sind bei 192 kbit/s etwa 25 s. Kurze WLAN-Aussetzer hört man nicht mehr.
- Die **Equalizer-Anzeige** zeigt eine echte 15-Band-Spektralanalyse.
- In der Diagnose stehen Codec, Abtastrate und freier PSRAM.

### Dateien
| Datei | Chip | Wofür |
|---|---|---|
| `RetroRadio_2.0.0_update.bin` | C3 | Update über die Web-Oberfläche |
| `RetroRadio_2.0.0_erstinstallation.bin` | C3 | per USB an `0x0` (löscht Einstellungen) |
| `RetroRadio_2.0.0_S3_update.bin` | **S3** | Update über die Web-Oberfläche |
| `RetroRadio_2.0.0_S3_erstinstallation.bin` | **S3** | **erstes Aufspielen** per USB an `0x0` |
| `RetroRadio_2.0.0_S3_Bibliothek_ESP32-audioI2S.zip` | S3 | gepatchte Bibliothek für eigene Builds in der Arduino IDE |
| `…_debug.elf` / `…_S3_debug.elf` | beide | Symbole zur Absturzanalyse |

### S3 in Betrieb nehmen
1. Verkabeln nach dem Steckplan in der Anleitung (Abschnitt „Steckplan ESP32-S3 SuperMini“). Das OLED kommt mit einem geraden 8er-Flachband an 5V/GND/3V3/13…8, der Verstärker an 5, 6, 7.
2. `RetroRadio_2.0.0_S3_erstinstallation.bin` mit https://espressif.github.io/esptool-js/ an `0x0` schreiben. Klappt die Verbindung nicht: BOOT halten, RST drücken, BOOT loslassen.
3. Einrichten wie gewohnt über den Hotspot „RetroRadio-Setup“.

Arduino IDE: Board „ESP32S3 Dev Module“, USB CDC On Boot „Enabled“, Flash 4MB, **PSRAM „QSPI PSRAM“**, Partition „Minimal SPIFFS (… with OTA)“.

### Für den C3
Keine Änderung der Funktion. Intern greifen die Anzeigen jetzt auf gemeinsame Messwerte zu.

Gebaut mit ESP32-Core 3.3.12, ESP8266Audio 2.4.3 (C3) und ESP32-audioI2S 4.0.1 (S3) über GitHub Actions. **Die S3-Fassung ist nicht auf echter Hardware getestet.** Die Pinreihenfolge der Leisten bitte am Aufdruck des Boards prüfen. Ob der ESP-Halter im Gehäuse für den S3 passt, ist noch offen.
