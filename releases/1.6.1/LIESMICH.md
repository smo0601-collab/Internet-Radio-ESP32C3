**RetroRadio 1.6.1** – Fehlerbehebung: Sender starten wieder.

### Behoben
- In 1.6 blieb das Radio nach dem Senderstart auf **„Gestoppt“**: Das Vorpuffern hielt den gerade angeforderten Sender fälschlich für einen weiteren Senderwechsel und brach ab. Jetzt startet der Sender, puffert vor („Puffere … %“) und spielt.
- Eine Compiler-Warnung entfernt.

Alles andere wie in 1.6 (kompaktes Gehäuse, großer Stream-Puffer).

### Einspielen
- **Radio mit 1.6 oder älter:** Web-Oberfläche öffnen (`http://retroradio.local`) → **Firmware-Update** → `RetroRadio_1.6.1_update.bin` hochladen. Senderliste, WLAN und Einstellungen bleiben erhalten.
- **Neues Radio:** `RetroRadio_1.6.1_erstinstallation.bin` per USB an **`0x0`** schreiben, z. B. mit <https://espressif.github.io/esptool-js/> (Chrome/Edge).

### Dateien
| Datei | Wofür |
|---|---|
| `RetroRadio_1.6.1_update.bin` | Update über die Web-Oberfläche |
| `RetroRadio_1.6.1_erstinstallation.bin` | komplettes Image per USB an `0x0` (löscht Einstellungen) |
| `RetroRadio_Gehaeuse.3mf` | Schale, Rückwand, 4 Tastenkappen |
| `RetroRadio_Anleitung.pdf` | Anleitung |
| `RetroRadio_1.6.1_komplett.zip` | Quellcode, Gehäuse, Doku |

Gebaut mit ESP32-Core 3.3.12 (GitHub Actions). Nicht auf echter Hardware getestet.
