**RetroRadio 2.0.1**: Senderliste exportieren und importieren.

### Neu
- **Web-Oberfläche → Liste → Exportieren / Importieren**
  - **Export** der aktuellen Liste als `.m3u` (läuft auch in VLC und anderen Playern), `.txt` oder `.json`. Gut als Sicherung vor einem Update oder zum Übertragen auf ein zweites Radio (C3 ↔ S3).
  - **Import** von RetroRadio-`.txt` (Name, Tab, URL), M3U/M3U8, PLS, CSV (`Name;URL` oder `Name,URL`), JSON (auch Exporte von radio-browser.info) und reinen URL-Listen.
  - Wahlweise **Liste ersetzen** oder **anhängen**. Höchstens 50 Sender, Sender ohne Namen bekommen den Servernamen.
  - Der Import erscheint zuerst im Editor. Ins Radio kommt er erst mit **Speichern**.
  - Auf dem ESP32-C3 werden https-Sender beim Import übersprungen und gemeldet.
- Anleitung: Verdrahtungsplan für den ESP32-S3 SuperMini (Bild und Tabelle).

### Dateien
Wie bei 2.0.0: `RetroRadio_2.0.1_update.bin` (C3) bzw. `RetroRadio_2.0.1_S3_update.bin` (S3) über die Web-Oberfläche einspielen, die Einstellungen bleiben erhalten.
