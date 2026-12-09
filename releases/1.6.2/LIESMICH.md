**RetroRadio 1.6.2** – Firmware-Updates laufen wieder zuverlässig durch.

### Behoben
- **Update über die Web-Oberfläche blieb hängen** (z. B. bei 39 %): Der Stream-Puffer aus 1.6 belegte dauerhaft bis zu 128 KB RAM. Beim schnellen Upload fehlte dem WLAN dann Speicher für Empfangspuffer. Jetzt wird der Puffer **vor jedem Update freigegeben**, beim Web-Upload genauso wie beim WLAN-Update aus der Arduino IDE.
- Stream-Puffer auf höchstens **96 KB** begrenzt (≈ 6 s), mindestens 80 KB bleiben frei.
- Scheitert oder bricht ein Update ab, startet das Radio neu und spielt wieder.
- Enthält die Korrektur aus 1.6.1 (Sender blieben auf „Gestoppt“).

### Einspielen
**Von 1.6 oder 1.6.1 aus** kann das Update per Web-Oberfläche aus demselben Grund hängen bleiben. Einmalig per USB einspielen:
- **Einstellungen behalten:** in der Arduino IDE den Sketch per USB hochladen (Board „ESP32C3 Dev Module“, USB CDC On Boot „Enabled“, Partition „Minimal SPIFFS … with OTA …“). Senderliste, WLAN und Passwort bleiben erhalten.
- **Ohne Arduino IDE:** `RetroRadio_1.6.2_erstinstallation.bin` mit <https://espressif.github.io/esptool-js/> (Chrome/Edge) an **`0x0`** schreiben. Danach das Radio neu einrichten (Hotspot „RetroRadio-Setup“). Die Senderliste ist dann wieder die Standardliste.

**Von 1.5 oder älter**, und künftig ab 1.6.2: Web-Oberfläche → **Firmware-Update** → `RetroRadio_1.6.2_update.bin`.

### Dateien
| Datei | Wofür |
|---|---|
| `RetroRadio_1.6.2_update.bin` | Update über die Web-Oberfläche |
| `RetroRadio_1.6.2_erstinstallation.bin` | komplettes Image per USB an `0x0` (löscht Einstellungen) |
| `RetroRadio_Gehaeuse.3mf` | Schale, Rückwand, 4 Tastenkappen |
| `RetroRadio_Anleitung.pdf` | Anleitung |
| `RetroRadio_1.6.2_komplett.zip` | Quellcode, Gehäuse, Doku |

Gebaut mit ESP32-Core 3.3.12 (GitHub Actions). Nicht auf echter Hardware getestet.
