**RetroRadio 1.6** – kompaktes Gehäuse mit losen Tastenkappen und großer Stream-Puffer.

### Neu
**Gehäuse**
- Neues Gehäuse, **102 × 67 × 44 mm** (rund 40 % kleiner): gerundeter Korpus, gelochter Lautsprechergrill, Display-Fenster, graviertes Typenschild, umlaufende Zierlinien
- **4 lose Tastenkappen** (▲ ▼ OK ≡). Ein Kragen hält sie hinter der Front, das Display-Modul liegt direkt dahinter
- Display-Modul auf 4 Schraubsäulen (M2 × 6), Halter für Lautsprecher, ESP32 und Verstärker, Platz für Dupont-Stecker
- Druckplatte 102 × 153 mm, stützenfrei, passt auf 180-mm-Drucker

**Firmware**
- Großer Stream-Puffer: eigener Ringpuffer bis 128 KB (≈ 8 s bei 128 kbit/s), passt sich dem freien Speicher an
- Vorpuffern auf 50 % vor dem Start und nach Aussetzern („Puffere … %“ im Display)
- Läuft der Puffer leer, wird stumm geschaltet statt zu brummen
- Füllstand unter Menü → Info und in der Web-Oberfläche

### Einspielen
- **Radio läuft schon (ab 1.1):** Web-Oberfläche öffnen (`http://retroradio.local`) → **Firmware-Update** → `RetroRadio_1.6_update.bin` hochladen. Senderliste, WLAN und Einstellungen bleiben erhalten.
- **Neues Radio:** `RetroRadio_1.6_erstinstallation.bin` per USB an Adresse **`0x0`** schreiben, z. B. mit dem Browser-Flasher <https://espressif.github.io/esptool-js/> (Chrome/Edge). Danach öffnet das Radio den Hotspot „RetroRadio-Setup“.

### Dateien
| Datei | Wofür |
|---|---|
| `RetroRadio_1.6_update.bin` | Update über die Web-Oberfläche |
| `RetroRadio_1.6_erstinstallation.bin` | komplettes Image per USB an `0x0` (löscht Einstellungen) |
| `RetroRadio_Gehaeuse.3mf` | Schale, Rückwand, 4 Tastenkappen |
| `RetroRadio_Anleitung.pdf` | Anleitung |
| `RetroRadio_1.6_komplett.zip` | Quellcode, Gehäuse, Doku |

Board: ESP32-C3 SuperMini · gebaut mit ESP32-Core 3.3.12 (GitHub Actions). Nicht auf echter Hardware getestet.
