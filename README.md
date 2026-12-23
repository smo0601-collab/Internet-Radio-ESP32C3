# RetroRadio – Mini-Internetradio mit ESP32-C3 oder ESP32-S3

![RetroRadio](docs/Gehaeuse_Front.png)

Ein kleines Internetradio im Stil der 50er-Jahre mit ESP32-C3 oder ESP32-S3 SuperMini, 0,96"-OLED mit 4 Tasten, MAX98357A-Verstärker und 3-W-Lautsprecher. Das kompakte Gehäuse (102 × 67 × 44 mm) ist komplett 3D-druckbar. Bedient wird es am Gerät über 4 Tasten oder im Browser.

**Version 3.0.0** · [Anleitung als PDF](docs/RetroRadio_Anleitung.pdf) · [Releases](../../releases)

## Funktionen

- Webradio mit bis zu 50 Sendern und Titelanzeige als Lauftext (C3: MP3 über http, S3 zusätzlich https, AAC, FLAC, Playlisten)
- **Sendersuche** in der Web-Oberfläche mit Probehören (Verzeichnis radio-browser.info)
- **Wecker** mit Wochentagen, langsam lauter werdender Musik, Schlummern und Ersatzton, falls der Sender nicht spielt
- **Großer Stream-Puffer** (bis 64 KB ≈ 4 s): puffert vor dem Start vor und überbrückt WLAN-Aussetzer von mehreren Sekunden
- Bedienung über die 4 Tasten des Display-Moduls (^ v # \*)
- **Einrichtung per Handy:** Hotspot „RetroRadio-Setup“ mit Einrichtungsseite, alternativ WLAN-Eingabe per Tasten
- **12 Anzeigen** für den Radio-Bildschirm: Klassisch, VU-Meter, Equalizer, Oszilloskop, Welle, Klangfigur, Magisches Auge, Kassette, Lautsprecher, Sternenflug, Wasserfall, Kreis-Spektrum. Elf davon bewegen sich mit der Musik. Alle zeigen oben Uhrzeit, Datum und WLAN-Stärke. „Automatisch“ wechselt alle 2 Minuten. Auf Wunsch dunkle Uhr im Standby.
- **Web-Oberfläche** mit Admin-Passwort: Sender bearbeiten, Lautstärke, Anzeige, An-/Auszeit, Schlaf-Timer, WLAN und Passwort ändern
- **Updates ohne Kabel:** per Klick in der Web-Oberfläche, als .bin-Upload oder aus der Arduino IDE. Startet eine neue Firmware nicht richtig, kehrt das Radio zur vorigen zurück.
- Kompaktes Retro-Gehäuse mit gelochtem Lautsprechergrill, Display-Fenster und **4 losen Tastenkappen**, Halterungen für alle Platinen, ohne Stützen druckbar
- Steckbar verkabelt mit Dupont-Kabeln, ohne Lötarbeiten an Kabeln

## Inhalt des Repositorys

| Ordner | Inhalt |
|---|---|
| `RetroRadio/` | Arduino-Sketch: `RetroRadio.ino` und `webui.h` (erzeugt aus `web/`) |
| `web/` | Quelltext der Web-Oberfläche. Nach Änderungen `python3 tools/build_web.py` ausführen. |
| `tests/` | Tests für den PC: `run.sh` (Wecker, Zeiten, Senderliste), `web_test.py` (Web-Oberfläche im Browser) |
| `gehaeuse/` | Druckdateien (`.3mf`, `.stl`) und das parametrische Modell `retroradio_case.py` |
| `docs/` | Anleitung als PDF, Steckplan, Gehäuse-Ansichten, Screenshots |

## ESP32-C3 oder ESP32-S3?

Ab Version 2.0 läuft dieselbe Firmware auf beiden SuperMini-Boards. Die Bedienung, die Web-Oberfläche, die Anzeigen und die Diagnose sind gleich. Unterschiedlich ist nur der Audio-Teil:

| | **ESP32-C3 SuperMini** | **ESP32-S3 SuperMini** (ESP32-S3FH4R2, 2 MB PSRAM) |
|---|---|---|
| Audio-Bibliothek | ESP8266Audio | ESP32-audioI2S 4.0.1 (Opus/Vorbis abgeschaltet, s. u.) |
| Formate | nur MP3 | MP3, AAC und HE-AAC (AAC+), FLAC, WAV |
| Verbindung | nur http:// | http:// und **https://** |
| Playlisten | nein, direkte Stream-URL nötig | **.m3u, .pls und .m3u8 (HLS)** |
| Stream-Puffer | meist 40 KB (≈ 2,5 s) | ≈ 640 KB im PSRAM (≈ 25 s bei 192 kbit/s) |
| Klangregler | eigene Festkomma-Filter | Filter der Bibliothek |
| Dateien im Release | `RetroRadio_<Version>_update.bin` … | `RetroRadio_<Version>_S3_update.bin` … |

Die S3-Firmware ist knapp 1,9 MB groß. Damit sie bei 4 MB Flash zweimal in den Speicher passt (nötig für Updates über WLAN), sind in der Bibliothek die selten genutzten Decoder **Opus und Vorbis abgeschaltet** (`tools/patch_audioi2s.sh`). Dasselbe Skript legt den Arbeitsspeicher der Decoder bevorzugt ins interne RAM, weil das Quad-PSRAM des SuperMini für HE-AAC zu langsam ist. Dabei bleiben immer mindestens 80 KB für WLAN und TLS frei. AAC- und MP3-Decoder werden außerdem auf Tempo statt auf Größe übersetzt (`-O2`).

## Stückliste

| Teil | Hinweis |
|---|---|
| ESP32-C3 SuperMini (schwarz) **mit Stiftleisten** | Leisten so einlöten, dass die Pins **nach oben** zeigen (Kunststoff auf der Bauteilseite), oder fertig gelötet kaufen |
| 0,96" OLED SSD1315 mit 4 Tasten (Pins GND VCC SCL SDA K1–K4) | Stiftleiste zeigt nach hinten |
| **MAX98357A I2S-Verstärker** (blaues Board 18 × 20 mm) mit Stiftleiste + Schraubklemme | **zusätzlich nötig (ca. 3 €)**: Leiste und Klemme oben einlöten, Lötstummel unten auf max. 2,5 mm kürzen |
| Lautsprecher 70 × 30 × 15 mm, 3 W, 8 Ω | JST-Stecker abschneiden, Litzen in die Schraubklemme |
| **14 Dupont-Kabel Buchse–Buchse, 10 cm** | ein 40er-Flachband-Set reicht |
| **1 Dupont-Y-Kabel** (1 Buchse → 2 Buchsen) | für GND, siehe unten |
| **4 × Blechschraube M3 × 8** | Rückwand |
| **4 × Blechschraube M2 × 6** | Display-Modul auf die Schraubsäulen |
| etwas Heißkleber | Lautsprecher, wahlweise Dupont-Stecker |

**Warum ein Verstärker?** Der ESP32-C3 hat keinen eingebauten DAC und kann keinen 8-Ω-Lautsprecher treiben. Der MAX98357A nimmt das digitale I2S-Signal auf und liefert an 5 V etwa 1,8 W an 8 Ω.

## Steckplan (Dupont)

![Steckplan](docs/Steckplan.png)

Die Pinbelegung ist so gewählt, dass zusammengehörige Leitungen **nebeneinander** liegen. So kannst du sie als zusammenhängenden Streifen vom Flachband-Set abziehen:

| Block | ESP32-C3 (Pin-Reihenfolge) | Gegenstelle (Pin-Reihenfolge) |
|---|---|---|
| **4er: OLED** | G · 3.3 · 4 · 3 (linke Leiste, Pos. 2–5) | GND · VCC · SCL · SDA |
| **3er: I2S** | 5 · 6 · 7 (rechte Leiste, Pos. 1–3) | LRC · BCLK · DIN |
| Tasten | 1 · 0 (links), 10 · 20 (rechts) | K1 ^ · K2 v · K3 # · K4 * |
| Strom Verstärker | 5V | VIN |
| GND Verstärker | über **Y-Kabel** am G-Pin | GND |

**Warum ein Y-Kabel?** Der SuperMini hat nur einen GND-Pin, Display und Verstärker brauchen aber beide Masse. Steck das Y-Kabel auf G. Ein Ende geht zum OLED, das andere zum Verstärker. Kein Y-Kabel zur Hand? Dann zwei Litzen in eine Dupont-Crimphülse crimpen.

Frei bleiben absichtlich **GPIO 2, 8 und 9**. Das sind die Boot-Pins des C3. So startet das Radio immer sauber, und die BOOT-Taste sowie die blaue LED funktionieren weiter.

MAX98357A: **GAIN** und **SD** nicht belegen (9 dB, Mono-Mix). Lautsprecher-Litzen an **+** und **−** der Schraubklemme.

> **Tipps für Dupont im Gehäuse**
>
> - 10 cm lange Kabel reichen überall. Längere Kabel als Schlaufe hinter den Lautsprecher legen.
> - Die Stecker sitzen auf den dünnen SuperMini-Pins manchmal locker. Ein Tropfen Heißkleber über der Steckerreihe verhindert, dass sie beim Schließen abrutschen. Er lässt sich später wieder abziehen.
> - Über dem SuperMini und dem Verstärker sind rund 30 mm frei, das reicht für senkrecht aufgesteckte Dupont-Stecker.
>
> **Tasten prüfen:** Bei den meisten Modulen schalten K1–K4 nach GND. Das ist im Code voreingestellt (`KEY_ACTIVE_LOW 1`). Beim verwendeten Modul liegt die oberste Taste auf GPIO 20, dann folgen GPIO 10, GPIO 0 und unten GPIO 1. Die Firmware ordnet deshalb zu: `KEY_PINS = { 20, 10, 0, 1 }` für ▲, ▼, OK, ≡. Stimmt die Reihenfolge bei deinem Modul nicht, ändere nur diese Zeile oder steck die Kabel um. Hat dein Modul nur einen einzigen Tastenausgang (Widerstandsleiter), setze `KEYS_ANALOG 1` und steck ihn auf GPIO 1.

## Steckplan ESP32-S3 SuperMini

![Verdrahtung ESP32-S3](docs/Verdrahtung_ESP32-S3.png)

Blick auf die Bauteilseite, USB-C oben. Links liegen **5V, GND, 3V3, 1–6**, rechts **TX, RX, 13–7**. Es gibt S3-SuperMini-Boards mit anderer Leistenreihenfolge. Steck deshalb immer nach den Nummern auf dem Aufdruck, nicht nach der Position.

| ESP32-S3 | an |
|---|---|
| 5V | Verstärker VIN |
| GND | OLED GND **und** Verstärker GND (Y-Kabel, der S3 hat nur einen GND-Pin) |
| 3V3 | OLED VCC |
| 13 | OLED SCL |
| 12 | OLED SDA |
| 11 | K1 (≡ Menü, unterste Taste) |
| 10 | K2 (OK) |
| 9 | K3 (▼) |
| 8 | K4 (▲, oberste Taste) |
| 5 | Verstärker LRC |
| 6 | Verstärker BCLK |
| 7 | Verstärker DIN |

Am Verstärker bleiben GAIN und SD frei. Ebenfalls frei bleiben GPIO 0 (BOOT-Taste), 3, 45 und 46 (Boot-Pins), 19/20 (USB) und 48 (LED). Die Tastenzuordnung steht im Sketch in `KEY_PINS` (für den S3: `{ 8, 9, 10, 11 }` = ▲, ▼, OK, ≡).

**Arduino IDE für den S3:** Board **ESP32S3 Dev Module**, USB CDC On Boot **Enabled**, Flash Size **4MB**, PSRAM **QSPI PSRAM** (nicht OPI!), Partition Scheme **Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)**, CPU Frequency 240 MHz. Bibliothek: die gepatchte **ESP32-audioI2S** aus dem Release (`RetroRadio_<Version>_S3_Bibliothek_ESP32-audioI2S.zip`, über *Sketch → Bibliothek einbinden → .ZIP-Bibliothek hinzufügen*) oder das Original von GitHub, dann aber `tools/patch_audioi2s.sh` darauf anwenden. Sonst ist die Firmware zu groß. U8g2 wie beim C3.

## Fertige Firmware (ohne Arduino IDE)

Jede Version wird auf GitHub automatisch kompiliert und unter [Releases](../../releases) bereitgestellt:

| Datei | Wofür |
|---|---|
| `RetroRadio_<Version>_update.bin` | **Update:** Web-Oberfläche öffnen → *Firmware-Update* → Datei hochladen. Senderliste, WLAN und Einstellungen bleiben erhalten. |
| `RetroRadio_<Version>_S3_update.bin`, `…_S3_erstinstallation.bin` | dasselbe für den **ESP32-S3**. Die Dateien sind nicht austauschbar, das Radio lehnt eine Datei für den falschen Chip ab. |
| `RetroRadio_<Version>_erstinstallation.bin` | **Neues Radio:** komplettes Image per USB-Kabel an Adresse `0x0` schreiben, z. B. im Browser mit dem [ESP Web-Flasher](https://espressif.github.io/esptool-js/) (Chrome oder Edge): *Connect* → Datei wählen, Adresse `0x0` → *Program*. |

Gebaut wird mit ESP32-Core 3.3.12 sowie ESP8266Audio 2.4.3, U8g2 2.36.19 und ESP32-audioI2S 4.0.1 (`.github/workflows/firmware.yml`). Den Text des Releases liefert `releases/<Version>/LIESMICH.md`. Für eine neue Version reicht es, `FW_VERSION` im Sketch zu erhöhen und zu pushen. Der Bau legt die Update-Dateien zusätzlich im Zweig `firmware` ab, von dort holt sie die Web-Oberfläche.

## Firmware aufspielen (Arduino IDE)

1. Boardverwalter: **esp32** von Espressif (Version 3.x) installieren.
2. Bibliotheksverwalter: **ESP8266Audio** (Earle Philhower) und **U8g2** (olikraus) installieren.
3. Unter *Werkzeuge* wählen:
   - Board: **ESP32C3 Dev Module**
   - USB CDC On Boot: **Enabled**
   - CPU Frequency: **160 MHz**
   - Partition Scheme: **Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)**. Das ist nötig für die Senderliste im Flash und für Updates über die Web-Oberfläche.
4. Den Ordner `RetroRadio/` aus diesem Repository verwenden und darin `RetroRadio.ino` öffnen. Die Datei `webui.h` muss im selben Ordner liegen. Beim Download als ZIP von GitHub heißt der äußere Ordner `Internet-Radio-ESP32C3-main`, der Sketch liegt darin in `RetroRadio/`. Falls das Hochladen nicht startet: **BOOT** gedrückt halten, kurz **RST** drücken, dann BOOT loslassen.

Die bekannte Bibliothek *ESP32-audioI2S* funktioniert nicht auf dem ESP32-C3, weil er nur einen Kern hat. Deshalb verwendet der Code *ESP8266Audio* mit dem Helix-MP3-Decoder.

### Stream-Puffer

Das Radio legt beim Start einen Puffer an, der so groß ist, wie der freie Speicher sicher zulässt. Höchstens sind es 64 KB, meist ergeben sich rund 40 KB (bei 128 kbit/s etwa 2,5 Sekunden Musik). Beim Anlegen bleiben 120 KB frei, denn MP3-Decoder, Ausgabepuffer und Stream brauchen danach noch rund 75 KB, und das WLAN braucht den Rest zum Empfangen. Vor einem Firmware-Update wird der Puffer freigegeben, damit der Upload genug Speicher hat.
- **Beim Senderwechsel:** Das Radio puffert vor, bis der Puffer zu 50 % gefüllt ist. Das dauert meist 2–4 Sekunden, das Display zeigt dabei „Puffere … %“.
- **Während der Wiedergabe:** Der Puffer füllt sich weiter. Kurze WLAN-Aussetzer überbrückt er, ohne dass die Musik stoppt.
- **Wenn er doch leerläuft:** Das Radio schaltet stumm (kein Brummen), puffert wieder auf 50 % und spielt weiter.

Zum Verstärker hin gibt es einen zweiten, kleinen Puffer (8 × 576 Abtastwerte ≈ 105 ms, `I2S_DMA_BUFS`). Er überbrückt Momente, in denen das WLAN kurz den Prozessor belegt.

Größe und Füllstand stehen unter **Menü → Info** („Puf 64K 80%“) und in der Web-Oberfläche. Die Grenzwerte `STREAM_BUF_MAX`, `HEAP_RESERVE` und `PREFILL_PCT` stehen oben im Sketch.

### Eigene Sender

Sender bearbeitest du bequem in der Web-Oberfläche (siehe unten). Die Liste im Sketch (`DEFAULT_STATIONS`) wird nur beim allerersten Start verwendet. Auf dem **C3** funktionieren nur MP3-Streams über `http://` (128 kbit/s empfohlen), auf dem **S3** auch https, AAC und Playlisten. Am einfachsten geht es über **Liste → Sender suchen**: Dort erscheinen nur Sender, die dein Radio abspielen kann.

## Einrichtung per Handy (nach dem Flashen)

1. Nach dem ersten Flashen (oder wenn das gespeicherte WLAN nicht erreichbar ist) öffnet das Radio den Hotspot **„RetroRadio-Setup“**. Das Display zeigt die Anleitung an.
2. Verbinde dein Handy oder deinen Laptop mit diesem WLAN. Die Einrichtungsseite öffnet sich meist von selbst. Falls nicht: **http://192.168.4.1** im Browser aufrufen.
3. Wähle dein WLAN aus der Liste, gib das WLAN-Passwort ein und lege ein **Admin-Passwort** (mind. 6 Zeichen) für die Web-Oberfläche fest.
4. Tippe auf *Speichern & verbinden*. Das Radio startet neu und spielt los.

Du kannst den Hotspot jederzeit wieder starten: **Menü → WLAN per Handy**. Auf diesem Bildschirm wechselt **#** zur Eingabe per Tasten, **\*** bricht ab. Läuft der Hotspot 3 Minuten ohne Besucher und ist ein WLAN gespeichert, versucht das Radio sich wieder damit zu verbinden. Das hilft z. B., wenn der Router beim Einschalten noch nicht bereit war.

## Web-Oberfläche

Aufruf im Browser: **http://retroradio.local**. Unter Android klappt das manchmal nicht, dann die IP-Adresse aus **Menü → Info** verwenden. Login: Benutzer **admin**, Passwort wie bei der Einrichtung festgelegt.

Hast du das WLAN per Tasten eingerichtet, erzeugt das Radio ein zufälliges Passwort. Es steht unter **Menü → Info**. Du kannst es in der Web-Oberfläche ändern.

| Bedienoberfläche | Einrichtung per Handy |
|---|---|
| ![Web-Oberfläche](docs/Web_Oberflaeche.png) | ![Einrichtung](docs/Web_Einrichtung.png) |

Oben stehen immer Senderanzeige, Start/Stopp und Lautstärke, darunter folgen Reiter:
- **Sender:** Senderliste zum Antippen, WLAN-Signal und Puffer
- **Liste → Sender suchen:** Namen eingeben, mit ▶ am Radio probehören, mit **+ Liste** speichern. Die Suche läuft über deinen Browser im freien Verzeichnis radio-browser.info.
- **Liste:** Senderliste bearbeiten (hinzufügen, umbenennen, sortieren, löschen). Maximal 50 Sender, sie werden im Flash gespeichert. Darunter kannst du die Liste **exportieren** (.m3u, .txt, .json), etwa als Sicherung oder zum Übertragen auf ein zweites Radio, und **importieren**. Erkannt werden die eigene .txt (Name, Tab, URL), M3U/M3U8, PLS, CSV (Name;URL), JSON (auch Exporte von radio-browser.info) und Listen mit nur URLs. Du kannst die Liste ersetzen oder anhängen. Der Import landet zuerst im Editor, erst **Speichern** überträgt ihn ins Radio. Beim C3 werden https-Sender beim Import übersprungen.
- **Anzeige:** Auswahl der 12 Anzeigen für den Radio-Bildschirm
- **Zeiten:** **Wecker** (siehe unten), **An- und Auszeit**, Schlaf-Timer, Standby. Zur Auszeit schaltet das Radio täglich entweder nur das Display ab oder geht ganz in Standby, zur Anzeit wieder an. Die Uhrzeit holt es sich per NTP aus dem Internet (Sommer-/Winterzeit automatisch). Bei abgeschaltetem Display schaltet ein Tastendruck es für 30 s ein.
- **System:** Firmware-Update, Sicherung, WLAN ändern, Admin-Passwort ändern, Neustart. **Nach Update suchen** fragt GitHub nach einer neuen Version, **Jetzt installieren** überträgt sie. Beides macht dein Browser, das Radio selbst nimmt keinen Kontakt auf. **Sicherung** speichert alle Einstellungen, Wecker und Sender in einer Datei (ohne Passwörter) und spielt sie wieder ein, auch auf einem zweiten Radio. Für ein Update von Hand die Datei `RetroRadio_<Version>_update.bin` aus den [Releases](../../releases) hochladen. Selbst kompiliert: in der Arduino-IDE *Sketch → Kompilierte Binärdatei exportieren* und die `RetroRadio.ino.bin` nehmen.
- **Diagnose:** siehe unten

> **Sicherheit:** Die Web-Oberfläche nutzt einfaches HTTP mit Passwort-Login. Sie ist für das Heimnetz gedacht, gib sie nicht per Portfreigabe ins Internet frei. Der Einrichtungs-Hotspot hat kein Passwort, ist aber nur während der Einrichtung aktiv.
>
> **Admin-Passwort vergessen?** Richte das WLAN über **Menü → WLAN per Handy** neu ein und lege dabei ein neues Admin-Passwort fest. Wer das Radio in der Hand hat, kann das Passwort also zurücksetzen.

## Bedienung

Die Tasten am Modul sind von oben nach unten mit **^ v # \*** bedruckt. Im Radio heißen sie auf dem Rahmen ▲ lauter, ▼ leiser, OK und ≡ Menü.

| Ansicht | ^ (oben) | v | # | \* (unten) |
|---|---|---|---|---|
| Radio | lauter | leiser | nächster Sender · *lang:* vorheriger | Menü · *lang:* Standby |
| Listen / Menü | hoch | runter | auswählen (OK) | zurück |
| Passwort-Eingabe | Zeichen zurück | Zeichen vor | Zeichen anhängen · *lang:* verbinden | Zeichen löschen · *lang:* abbrechen |

Halte ^ oder v gedrückt, um schnell durchzublättern. Im Standby weckt jede Taste das Radio wieder auf.

**Menü:** Senderliste · WLAN per Handy · WLAN per Tasten · Anzeige · Klang · Wecker · Helligkeit · Schlaf-Timer (15/30/60/90 min) · Info (Web-Adresse, Login, Signal) · Standby

### Wecker

Einstellen am Radio unter **Menü → Wecker** (OK springt weiter, ▲/▼ ändern, ≡ speichert) oder in der Web-Oberfläche unter **Zeiten**. Einzelne Wochentage, Sender und Lautstärke gibt es nur in der Web-Oberfläche. Ist kein Tag gewählt, klingelt er einmal. Ein gestellter Wecker zeigt eine kleine Glocke in der Statuszeile.
- **Es klingelt:** Der Sender startet leise und erreicht nach 45 s die eingestellte Lautstärke.
- **OK** = 9 Minuten schlummern, **≡** = aus. ▲/▼ stellen die Lautstärke.
- **Ersatzton:** Spielt der Sender 25 s lang nicht, piept das Radio.
- **Nach 60 Minuten** ohne Tastendruck geht das Radio wieder in Standby.
- **Grenze:** Die Uhr läuft nur mit Strom und stellt sich über das Internet. War nachts der Strom weg und das Internet ist noch nicht zurück, kennt das Radio die Zeit nicht und kann nicht wecken.

Der **Schlaf-Timer** blendet die Musik in den letzten 30 Sekunden aus.

### Steuern aus anderen Programmen (z. B. Home Assistant)

Alle Funktionen gibt es auch als einfache HTTP-Aufrufe mit Benutzer `admin` und deinem Passwort (Basic Auth):

| Aufruf | Wirkung |
|---|---|
| `GET /api/status` | Zustand als JSON (Sender, Titel, Lautstärke, Standby, Wecker …) |
| `POST /api/cmd?c=play&i=0` | Sender Nr. 1 spielen (`i` zählt ab 0), ohne `i` weiterspielen |
| `POST /api/cmd?c=stop`, `next`, `prev` | Stopp, nächster, vorheriger Sender |
| `POST /api/cmd?c=vol&v=8` | Lautstärke 0–20 |
| `POST /api/cmd?c=standby&on=1` | Standby, `on=0` schaltet ein |
| `POST /api/cmd?c=url&u=<URL>&n=<Name>` | beliebigen Stream spielen |

Beispiel: `curl -u admin:PASSWORT -X POST "http://retroradio.local/api/cmd?c=vol&v=8"`

### Klang (Bass · Mitten · Höhen)

Ein 3-Band-Klangregler, je −10 bis +10 dB:
- **Am Radio:** Menü → **Klang**. ▲/▼ ändern den Wert, OK springt zur nächsten Zeile (lang: alles auf 0), ≡ speichert und geht zurück.
- **In der Web-Oberfläche:** oben unter der Lautstärke auf **„Klang: Bass · Mitten · Höhen“** tippen, dann erscheinen drei Schieberegler und „Klang zurücksetzen“.

Technik:
- **Filter:** Bass ist ein Kuhschwanzfilter bei 200 Hz, die Mitten eine Glocke bei 1 kHz, die Höhen ein Kuhschwanzfilter bei 4 kHz.
- **Festkomma:** Der ESP32-C3 hat keine Gleitkomma-Einheit, deshalb wird mit ganzen Zahlen gerechnet. Auf dem PC gemessen treffen die Filter die Sollwerte auf 0,1 dB genau.
- **Reserve:** Bei Anhebungen wird das Signal vorher um die halbe Anhebung abgesenkt, damit es nicht übersteuert.
- **Kein Aufwand bei 0 dB:** Stehen alle drei auf 0, wird gar nicht gefiltert.

### Anzeigen

![Die 12 Anzeigen](docs/Anzeigen.png)

Unter **Menü → Anzeige** oder in der Web-Oberfläche (Reiter **Anzeige**) wählst du, wie der Radio-Bildschirm aussieht. Oben steht bei allen Anzeigen eine Statuszeile: Uhrzeit, Wochentag und Datum, „Zz“ bei laufendem Schlaf-Timer, WLAN-Stärke in dBm und als Balken. Vor dem ersten Zeitabgleich steht dort „--:--“. Bei den animierten Anzeigen läuft unten „Sender · Titel“ durch.

| Anzeige | Inhalt |
|---|---|
| **Klassisch** | Sendername groß, Titel als Lauftext, Senderskala mit Sendernummer |
| **VU-Meter** | analoges Zeigerinstrument von −30 bis +3 dB, folgt dem echten Pegel der Musik |
| **Equalizer** | echtes Frequenzspektrum in 16 Bändern (Bass links, Höhen rechts) mit Spitzenwert-Strichen |
| **Oszilloskop** | die echte Wellenform der Musik, live aus dem Audio-Ausgang. Das Bild steht still, weil es wie bei einem echten Oszilloskop auf den Nulldurchgang triggert. Leise Stellen werden automatisch verstärkt. |
| **Welle** | drei überlagerte Sinuskurven, Höhe und Tempo folgen dem Pegel der Musik |
| **Klangfigur** | Wie Eisenstaub oder Sand auf einer schwingenden Platte (Chladni-Figuren): 320 Körnchen werden dort gerüttelt, wo die Platte schwingt, und sammeln sich auf den ruhigen Knotenlinien. Je lauter die Musik, desto stärker springen sie. Bei einem kräftigen Schlag (frühestens nach 5 s, spätestens nach 10 s) wechselt die Schwingungsform, und der Staub wandert zur neuen Figur. |
| **Magisches Auge** | die leuchtende Abstimmanzeige alter Röhrenradios (EM 84). Der dunkle Schattenfächer schließt sich, je lauter die Musik ist. |
| **Kassette** | Kassette mit Etikett (Sendername), die Spulen drehen sich, das Band wandert in 10 Minuten von links nach rechts (dann Seite B). Dazu Zählwerk und Pegelstreifen. |
| **Lautsprecher** | Lautsprecher von vorn. Die Membran pumpt mit dem Pegel, bei Schlägen laufen Schallwellen als Ringe nach außen. |
| **Sternenflug** | Sterne fliegen aus der Tiefe auf dich zu. Das Tempo folgt dem Pegel, bei Schlägen gibt es einen Warp-Stoß mit Lichtstreifen. |
| **Wasserfall** | Das Frequenzspektrum läuft von oben (jetzt) nach unten (etwa 3 s alt) durch, Bass links, Höhen rechts. So sieht man Gesang, Bass und Pausen als Spuren. |
| **Kreis-Spektrum** | 32 Frequenzstrahlen rund um ein Oval, gespiegelt, mit Spitzenpunkten. In der Mitte steht die Uhrzeit. |

Beim Senderwechsel erscheint immer kurz die klassische Ansicht mit der Skala. Die animierten Anzeigen laufen mit etwa 14 Bildern pro Sekunde. Der Pegel wird vor der Lautstärkeregelung gemessen, die Ausschläge sind also bei jeder Lautstärke gleich. Das Spektrum (Equalizer, Wasserfall, Kreis-Spektrum) berechnet das Radio selbst mit einer 256-Punkt-FFT. Beim ESP32-S3 läuft sie auf dem Kern der Anzeige, damit der Decoder auf dem anderen Kern nicht gebremst wird.

**Erster Start:** siehe *Einrichtung per Handy*. Ohne Handy drückst du auf dem Hotspot-Bildschirm **OK**. Dann wählst du dein Netz mit den Tasten aus und gibst das Passwort Zeichen für Zeichen ein, mit **OK lang** verbindest du. WLAN-Daten, Sender, Lautstärke und Helligkeit bleiben auch nach dem Ausschalten gespeichert.

## Update über WLAN aus der Arduino-IDE

Ist das Radio einmal per USB mit Version 1.4 oder neuer geflasht, brauchst du kein Kabel mehr. Die Arduino IDE spielt neue Versionen direkt über WLAN auf:

1. Radio einschalten. Der PC muss im **selben WLAN/Heimnetz** sein.
2. Arduino-IDE: **Werkzeuge → Port → Netzwerk-Ports → „retroradio at 192.168.x.x“** wählen. Taucht der Port nicht auf: IDE einmal neu starten oder 1–2 Minuten warten.
3. Ganz normal **Hochladen** klicken. Fragt die IDE nach einem Passwort, gib das **Admin-Passwort** der Web-Oberfläche ein.
4. Das Display zeigt „WLAN-Update“ mit Fortschrittsbalken, danach startet das Radio neu.

Hinweise:
- Die Board-Einstellungen bleiben wie beim USB-Flashen, insbesondere das Partitionsschema **Minimal SPIFFS (… with OTA …)**.
- **Windows-Firewall:** Beim ersten WLAN-Upload fragt Windows meist, ob `espota` bzw. die Arduino IDE ins Netzwerk darf. Erlaube das für **private Netzwerke**, sonst bricht der Upload mit „No response from device“ ab.
- Senderliste, WLAN-Daten und Einstellungen bleiben beim Update erhalten.
- Während der Einrichtung per Hotspot ist das WLAN-Update aus Sicherheitsgründen aus.

Ohne Arduino IDE geht es auch über die **Web-Oberfläche**: in der IDE *Sketch → Kompilierte Binärdatei exportieren* und die `RetroRadio.ino.bin` unter **Firmware-Update** hochladen.

## Gehäuse

![Gehäuse-Ansichten](docs/Gehaeuse_Ansichten.png)

Gehäuse-Version 3. Außenmaß **102 × 67 × 46 mm** (B × H × T) plus 2 mm Füße.
- **Lautsprecher (70 × 30 × 17 mm):** liegt waagerecht unten links hinter dem Schlitzgrill.
- **Display-Modul:** sitzt rechts oben auf 4 Schraubsäulen.
- **ESP32-C3 SuperMini:** für **nach unten eingelötete Stiftleisten** mit aufgesteckten Dupont-Buchsen. Er steht hochkant an der rechten Wand, Bauteilseite und USB-C zur Wand. Die Stifte zeigen waagerecht ins Gehäuse, davor sind rund 23 mm Platz für Dupont-Buchse und Kabelbogen. USB-C kommt hinten rechts unten heraus.
- **MAX98357A:** hängt waagerecht in zwei Schienen unter dem Deckel, oben links hinter dem Grill. Darunter und darüber sind je rund 22 mm Platz. Es spielt also keine Rolle, ob die Stiftleiste nach unten oder nach oben eingelötet ist.
- **Dupont am Display:** Hinter der Stiftleiste an der Oberkante ist Platz für die Stecker.

### Dateien (`gehaeuse/`)

- `RetroRadio_Gehaeuse.3mf`: alle Teile auf einer Platte (Schale, Rückwand, 4 Tastenkappen), druckfertig ausgerichtet, ca. 102 × 153 mm. **Zweifarbig:** Der Schriftzug „Smo’s RetroRadio“ und die Tastensymbole sind eigene Teile und in Bambu Studio / OrcaSlicer schon **Filament 2** zugeordnet. Passt auch auf 180-mm-Drucker wie den A1 mini.
- `RetroRadio_Schale.stl` + `RetroRadio_Schale_Schriftzug.stl`, `RetroRadio_Rueckwand.stl`, `RetroRadio_Tastenkappen.stl` + `RetroRadio_Tastenkappen_Symbole.stl`: einzeln. Für andere Slicer die beiden Dateien jeweils zusammen als ein Objekt mit zwei Teilen laden (z. B. PrusaSlicer: auf „Ja“ bei „mehrteiliges Objekt“).
- `retroradio_case.py`: parametrisches Modell. Maße oben anpassen, dann `python3 retroradio_case.py`.

### Drucken

PLA oder PETG, 0,2 mm Schichthöhe (Tastenkappen besser 0,12 mm), 3 Wandlinien, 15 % Infill, **keine Stützen**.
- **Schale:** mit der Front auf dem Druckbett. Die Front ist durchgehend glatt: Der Grill besteht aus durchgehenden senkrechten Schlitzen, das Display-Fenster hat gerade Wände mit nur 0,8 mm Fase. Es gibt keine vertieften Flächen, die in der Luft hängen würden. Zierlinien und Schriftzug sind nur schmale, 0,4 mm tiefe Rillen. Alle Halter im Inneren laufen in Druckrichtung und beginnen mit 45°-Schrägen. Schraubdome, Schienen und Leisten drucken deshalb ohne Stützen.
- **Rückwand:** mit der Außenseite nach unten.
- **Tastenkappen:** mit dem Kragen nach unten, die Symbole ▲ ▼ OK ≡ liegen oben bündig in der Stirnfläche. So gibt es keinen Überhang.

**Zweifarbig drucken (AMS, MMU oder Farbwechsel):** Schriftzug und Symbole sind 0,6 mm tiefe Einlagen. Sie liegen direkt auf dem Druckbett, es wechselt also nur in den ersten 3 Schichten die Farbe. Das geht schnell und braucht kaum Spülmaterial. Ohne Mehrfarbdrucker druckst du einfarbig und füllst die Vertiefungen danach mit Acrylfarbe.

Farb-Tipp: Gehäuse in Mint oder Rot, Kappen in Creme mit braunen Symbolen, Schriftzug in Creme oder Gold.

### Lose Tastenkappen

![Bedienfeld](docs/Bedienfeld.png)

Die 4 Kappen werden **von innen** durch die Frontwand gesteckt. Ihr Stößel mit dem Symbol (6,2 × 3,6 mm) schaut vorn 1 mm aus dem Loch (6,6 × 4,0 mm). Der Kragen (7,6 × 5,0 mm, 1,65 mm dick) liegt hinten an der Wand an, und das Display-Modul liegt direkt dahinter auf den Kappen. Jede Kappe drückt also direkt auf ihren Taster, kann nicht herausfallen und braucht weder Kleber noch Federn. Die Löcher haben vorn eine 0,4-mm-Fase gegen die breitgedrückte erste Schicht. Klemmt eine Kappe trotzdem, das Loch mit einer Nadelfeile leicht nacharbeiten.

![Schnitt durch eine Tastenkappe](docs/Tastenkappe_Schnitt.png)

> **Vorher nachmessen:** Die Tiefenlage ist auf Taster mit etwa **2,5 mm Höhe** über der Platine abgestimmt (`KEY_H`). Die Befestigungslöcher des Moduls liegen 19,75 mm seitlich und 11,35 mm über bzw. unter der Modulmitte (`MOD_HOLES`). Weichen deine Werte ab, trag sie oben im Skript ein und erzeuge die Dateien neu. Display- und Tastenpositionen wurden aus einem Foto des Moduls ermittelt.

### Halterungen

| Bauteil | Halterung | So geht's |
|---|---|---|
| **Display-Modul** | 4 Schraubsäulen | Erst die 4 Tastenkappen von innen in die Löcher stecken, dann das Modul darauflegen und mit **4 × M2 × 6** festschrauben. Schrauben nur handfest anziehen. |
| **Lautsprecher** | 2 Winkel an den oberen Ecken (je 10 mm), unten liegt er auf dem Boden | Von hinten unter die beiden Winkel hinter dem Grill schieben, an die Frontwand drücken und mit etwas Heißkleber sichern. |
| **ESP32-C3** | Halter mit Schlitz am Antennen-Ende, USB-Öffnung der Rückwand am USB-Ende | Dupont-Buchsen vorher aufstecken. Platine hochkant, **USB-C zur Wand und nach hinten**, mit dem Antennen-Ende in den Schlitz an der rechten Wand stecken (bis zum Anschlag). Beim Aufsetzen der Rückwand die USB-Buchse in ihre Öffnung führen. Die Öffnung legt Höhe und Wandabstand fest. |
| **MAX98357A** | 2 Schienen unter dem Deckel mit Anschlag vorn | Von hinten einschieben, **Schraubklemme vorn**, Stiftleiste hinten. Die Schienenlippen enden 4,5 mm vor dem hinteren Ende, dort ist Platz für die Stiftleiste. |

Der ESP-Halter fasst nur die ersten 1,0 mm am Antennen-Ende, denn die Stiftleisten beginnen erst 1,1 mm hinter der Kante. Auf der Bauteilseite liegt nichts an, Lötstellen, Antenne und USB-Buchse bleiben frei, und bis zur Wand sind dort 5 mm Platz. Der Schlitz ist 1,6 mm breit und nimmt Platinen bis 1,45 mm Dicke auf. **Ist die Platine dicker als 1,1 mm**, stößt sie an den kleinen Finger innen an der Rückwand neben der USB-Öffnung. Diesen Finger schneidest du dann einfach mit einem Cutter ab, neu drucken musst du die Rückwand nicht. Am Verstärker fassen die Lippen 0,9 mm über die Kanten.

## Zusammenbau

1. Alles nach Steckplan zusammenstecken und auf dem Tisch testen (Ton, Display, Tasten).
2. Lautsprecher hinter dem Grill unter die beiden Eckwinkel schieben, an die Frontwand drücken und mit etwas Heißkleber sichern.
3. Schale mit der Front nach unten hinlegen. Die 4 Tastenkappen von innen in ihre Löcher stecken: ▲ oben, dann ▼, OK und ≡ unten.
4. Display-Modul auf die Säulen legen, Display zum Fenster, Stiftleiste oben. Mit 4 × M2 × 6 festschrauben und prüfen, ob jede Kappe sauber klickt.
5. Dupont-Kabel auf ESP und Verstärker stecken. Dann beide von hinten in ihre Halter schieben: den ESP hochkant an der rechten Wand, den Verstärker oben links in die Schienen.
6. Rückwand aufsetzen und mit 4 × M3 × 8 festschrauben. Die USB-C-Buchse sitzt hochkant im Ausschnitt unten rechts (von hinten gesehen links).

## Diagnose

Ab Version 1.7 führt das Radio ein Fehlerprotokoll. Es übersteht Abstürze und Neustarts, nur beim Ausschalten geht es verloren. Nach einem Absturz wird es zusätzlich dauerhaft gespeichert.

- **Web-Oberfläche → Diagnose:** Übersicht (wird alle 5 s aktualisiert), **Protokoll anzeigen**, **Herunterladen** als Textdatei, **Absturz-Protokoll** vom letzten Absturz, **Löschen**.
- **Am Radio:** Menü → Info, dann **^** oder **v** für die Seite „Diagnose“.
- **Serieller Monitor** (115200 Baud): dieselben Meldungen live.

Was die Werte bedeuten:

| Wert | Bedeutung | Abhilfe |
|---|---|---|
| **Puffer leer** | Der Stream kam zu langsam an, die Musik setzt für einige Sekunden aus | WLAN-Signal (besser als −70 dBm), Sender mit niedrigerer Bitrate |
| **Ausgabe blockiert** | Der Verstärker bekam über 100 ms keine Daten, das hört man als Hacken | Audio-Last ansehen; Serieller Monitor/Web-Seite schließen und vergleichen |
| **Audio-Last** | Anteil der Rechenzeit für Empfang und MP3-Dekodierung | über 85 % wird es knapp (z. B. 320-kbit/s-Sender) |
| **Empfang** | ankommende Datenrate in kbit/s | sollte etwa der Bitrate des Senders entsprechen |
| **Letzter Start: SPANNUNGSEINBRUCH** | Die Versorgung bricht ein, meist bei lauter Musik | stärkeres Netzteil (≥ 1 A), kurzes USB-Kabel, Lautstärke testen |
| **Letzter Start: ABSTURZ** | Programmfehler oder Watchdog | Absturz-Protokoll herunterladen und mitschicken |
| **Speicherabzug** | erscheint nach einem Absturz: in welchem Programmteil (Task) und an welcher Adresse es passiert ist | mitschicken. Mit der `RetroRadio_<Version>_debug.elf` aus dem Release lassen sich die Adressen Funktionen im Code zuordnen. |
| **Speicher** | freier Speicher jetzt und Minimum seit dem Start | während der Wiedergabe sollten über 30 KB frei sein; unter 20 KB bremst das WLAN, Aussetzer folgen |
| **MP3-Fehler** | einige direkt nach jedem Senderstart sind normal (Einstieg mitten im Datenstrom) | nur bedenklich, wenn sie während der Wiedergabe ständig steigen |

Bleibt ein Firmware-Update 30 Sekunden lang ohne neue Daten stehen, startet das Radio neu. Im Protokoll steht dann, bei wie viel KB der Upload stehen blieb und wie viel Speicher frei war.

## Fehlersuche

- **Hotspot „RetroRadio-Setup“ erscheint nicht:** Menü → WLAN per Handy wählen. Manche Handys verbinden sich erst, wenn man „ohne Internet verbunden bleiben“ bestätigt.
- **retroradio.local geht nicht:** die IP-Adresse aus Menü → Info verwenden.
- **Update über die Web-Oberfläche geht nicht:** Die Meldung unter dem Knopf nennt den Grund. „Kein Update-Bereich“ heißt: Beim letzten Hochladen per USB war ein falsches Partition Scheme eingestellt (z. B. „Huge APP“). Einmal per USB mit „Minimal SPIFFS (… with OTA)“ hochladen. Unter Diagnose steht in der Zeile „Partitionen“, ob Updates möglich sind.
- **WLAN-Update bricht ab:** „No response from device“ → Windows-Firewall für die Arduino IDE in privaten Netzwerken freigeben. „Partition zu klein?“ → Partitionsschema muss „Minimal SPIFFS (… with OTA …)“ sein.
- **Senderliste wird nicht gespeichert / „LittleFS nicht verfügbar“ im Serial-Monitor:** falsches Partitionsschema. Mit „Minimal SPIFFS (… with OTA …)“ neu flashen.

- **Kein Ton, Display ok:** BCLK/LRC/DIN vertauscht? Hat VIN am MAX98357A 5 V? Im Serial-Monitor (115200) sollte „läuft“ erscheinen.
- **Hacken / Stottern:** Zuerst Menü → Info → **v** (Diagnose) ansehen. Steigt „Blockiert“, ist der Prozessor überlastet. Steigt „Leer“, ist das WLAN zu langsam. Steigt keiner der Werte, liegt es meist an der Stromversorgung oder Übersteuerung: leiser stellen und vergleichen, anderes Netzteil oder Kabel probieren.
- **Aussetzer:** Unter Menü → Info den Puffer ansehen. Steht er dauerhaft niedrig, liefert das WLAN zu wenig. WLAN-Signal prüfen (Menü → Info, besser als −70 dBm). Einen Sender mit 128 kbit/s wählen. Die kleine Keramikantenne der SuperMini ist schwach: Router möglichst nah, Gehäuse nicht direkt an Metall stellen. Hilft das nicht, gibt es einen bekannten Umbau mit einem 31 mm langen Draht als Antenne.
- **Display bleibt schwarz:** SDA/SCL vertauscht (GPIO 3 = SDA, GPIO 4 = SCL)? Sitzen die Dupont-Stecker fest? Manche Module haben die Adresse 0x3D. Dann im Sketch `u8g2.setI2CAddress(0x3D * 2);` vor `u8g2.begin()` einfügen.
- **Wackelkontakt / Radio startet neu beim Berühren:** meist ein lockerer Dupont-Stecker, oft am GND-Y-Kabel. Stecker leicht zusammendrücken oder mit Heißkleber sichern.

## Versionen

| Version | Änderungen |
|---|---|
| 2.0.0 | **ESP32-S3 SuperMini** zusätzlich zum C3: https, AAC/HE-AAC, FLAC, Playlisten (.m3u/.pls/.m3u8), ≈ 640 KB Puffer im PSRAM, echte Spektralanalyse für die Equalizer-Anzeige. Eigene Release-Dateien `…_S3_…`. |
| 2.0.1 | Senderliste **exportieren und importieren** (Web-Oberfläche → Liste): Export als .m3u, .txt oder .json; Import von Textlisten, M3U/M3U8, PLS, CSV, JSON (auch radio-browser.info) und reinen URL-Listen, wahlweise ersetzen oder anhängen. Verdrahtungsplan für den ESP32-S3. |
| 2.0.2 | ESP32-S3: Lautstärke wie beim C3 (vorher bis etwa Stufe 9 sehr leise), Decoder auf eigenem Kern (gegen Hacken bei HE-AAC und animierten Anzeigen), VU-Meter empfindlicher (+6 dB), Diagnose zeigt Ausgabe-Pausen und Echtzeit-Wert des Decoders. |
| 2.0.3 | ESP32-S3: Decoder wieder auf Kern 0, Empfang und Anzeige auf Kern 1 (2.0.2 bremste die Anzeigen aus), Empfang bei vollem Puffer nur noch alle 10 ms, Klangfilter aus bei flacher Einstellung. VU-Meter (beide Chips) misst jetzt den Mittelwert statt der Spitze und bewegt sich mit der Musik. Diagnose: CPU-Auslastung je Kern und Task. |
| 2.0.4 | ESP32-S3: Arbeitsspeicher der Decoder (AAC, MP3) liegt bevorzugt im schnellen internen RAM statt im Quad-PSRAM (HE-AAC brauchte über 90 % eines Kerns), Empfang lädt beim Spielen höchstens alle 5 bis 10 ms nach (vorher bis zu 30 % CPU). |
| 2.0.5 | Statuszeile mit Uhrzeit, Datum und WLAN-Stärke in allen Anzeigen, neue Anzeige **Tropfen** (Wassertropfen im Takt, Ringwellen, Schallbögen). Animierte Anzeigen zeigen unten „Sender · Titel“. |
| 2.0.6 | Anzeige **Klangfigur** ersetzt „Tropfen“ (Staub auf schwingender Platte, Chladni-Figuren). Diagnose: keine falsche Meldung „Decoder zu langsam“ direkt nach dem Senderwechsel mehr, Format und Abtastrate werden laufend aktualisiert. |
| 2.1.0 | Sechs neue Anzeigen: Magisches Auge, Kassette, Lautsprecher, Sternenflug, Wasserfall, Kreis-Spektrum. Eigene Frequenzanalyse für beide Chips (auch der C3 zeigt jetzt ein echtes Spektrum). Beim S3 rechnet sie auf dem Anzeige-Kern statt im Decoder, damit AAC-Sender mit dem Equalizer nicht mehr knacken. |
| 3.0.0 | **Wecker**, **Sendersuche** mit Probehören, **Update per Klick** mit Rückfall auf die vorige Firmware, **Sicherung**, Uhr im Standby, automatischer Anzeigenwechsel, Schlaf-Timer blendet aus. Schnellerer AAC-/MP3-Decoder (S3). Viele Verbesserungen bei Zuverlässigkeit und Sicherheit, siehe [Versionshinweise](releases/3.0.0/LIESMICH.md). |
| 1.10.2 | Störgeräusch und Stille beim Senderwechsel behoben (I2S-Kanal wird angehalten statt weiterzulaufen). Absturz beim Start behoben: Zeitserver per IP-Adresse, keine gleichzeitigen DNS-Abfragen mehr. |
| 1.10.1 | Absturz beim Senderwechsel behoben: Der I2S-Ausgang bleibt jetzt dauerhaft offen, statt bei jedem Wechsel mit 18 KB DMA-Puffer neu angelegt zu werden. Gefunden über den Speicherabzug von 1.9.3. |
| 1.10.0 | Klangregler Bass/Mitten/Höhen (−10…+10 dB) am Radio (Menü → Klang) und in der Web-Oberfläche, Festkomma-Filter |
| 1.9.4 | Untere zwei Tasten getauscht: OK (3. Taste) wechselt den Sender, ≡ (unten) öffnet das Menü |
| 1.9.3 | Tasten-Reihenfolge korrigiert: von oben ▲ lauter, ▼ leiser, OK, ≡ Menü (vorher Menü, OK, lauter, leiser) |
| 1.9.2 | Diagnose liest den Speicherabzug des letzten Absturzes aus (Task, Adresse, Ursache, Stapel). Jedes Release enthält die `…_debug.elf` zum Zuordnen der Adressen. |
| 1.9.1 | Anzeigen: Große Uhr, Zeichenregen und Snake entfernt, dafür Oszilloskop (echte Wellenform) und Welle (Sinuskurven, folgen der Musik) |
| 1.9.0 | 6 Anzeigen für den Radio-Bildschirm (Klassisch, Große Uhr, VU-Meter, Equalizer, Zeichenregen, Snake), neuer Reiter „Anzeige“ und Menüpunkt „Anzeige“, Pegelmessung im Audio-Ausgang |
| 1.8.1 | Reiter ließen sich nicht wählen, wenn der Browser noch das alte Stylesheet gespeichert hatte. Das Stylesheet wird jetzt mit der Version geladen. |
| 1.8.0 | Web-Oberfläche mit Reitern; An- und Auszeit (Display aus oder Standby) mit Uhrzeit per NTP statt Helligkeitsregler; Update-Text korrigiert |
| Gehäuse v3.5 | Lautsprecher-Rahmen unten entfernt, nur noch Winkel an den beiden oberen Ecken (Schenkel je 10 mm) |
| Gehäuse v3.7 | Rückwand passt auch für den ESP32-S3 SuperMini: Finger auf der Stiftseite nur noch mittig (9 mm statt 17 mm), Finger neben der USB-Buchse entfernt (Lötstellen der ersten Pins); alle anderen Teile unverändert |
| Gehäuse v3.4 | Nach Probedruck: Tastenkappen-Kragen 0,4 mm dicker (Modul bleibt an seiner Stelle), Verstärker-Schienen nochmals 0,6 mm enger (Innenweite 17,4 mm), ESP-Halter am Antennen-Ende 1 mm höher. Rückwand unverändert. |
| Gehäuse v3.3 | Verstärker-Schienen 0,6 mm enger (Innenweite 18,0 mm statt 18,6 mm, nach Probedruck) |
| Gehäuse v3.2 | ESP-Halter neu: nur noch ein Halter mit 1,6-mm-Schlitz am Antennen-Ende, das USB-Ende sitzt in der USB-Öffnung der Rückwand. Die Leisten mit Lippen sind weg (Platine passte nicht, Lötstellen stießen an). Die Rückwand ist unverändert. |
| Gehäuse v3.1 | Tastenkappen ließen sich nicht einsetzen (Kopf und Kragen größer als das Loch): jetzt von innen einsetzbar, Stößel steht 1 mm vor. Display-Fenster 0,5 mm nach rechts und 0,5 mm nach unten. Kappen werden mit dem Kragen nach unten gedruckt. |
| Gehäuse v3 | Lautsprecher 17 mm, ESP mit Stiftleisten nach unten (hochkant), Verstärker unter dem Deckel, druckfreundliche Front mit Schlitzgrill, zweifarbiger Schriftzug „Smo’s RetroRadio“ und Tastensymbole |
| 1.7.2 | Speicher: Stream-Puffer lässt 120 KB frei (vorher sank der freie Speicher beim Abspielen bis auf 1 KB, das WLAN wurde langsam), Ausgabepuffer 8 statt 10. Diagnose: Startgrund mit Code, keine falsche Warnung „Audio-Task reagiert nicht“, Senderwechsel zählt nicht mehr als Aussetzer. |
| 1.7.1 | Web-Update: Fehler im Klartext (z. B. falsches Partitionsschema, falsche Datei), Prüfung der Datei schon im Browser, Partitionen in der Diagnose. |
| 1.7.0 | Diagnose: Fehlerprotokoll (übersteht Abstürze), Messwerte für Aussetzer, CPU-Last, WLAN und Speicher in der Web-Oberfläche und am Radio, Update-Wächter. Gegen Hacken: Ausgabepuffer zum Verstärker verdoppelt, USB-Ausgabe blockiert die Wiedergabe nicht mehr, Stream-Puffer 64 KB. |
| 1.6.2 | Web-/WLAN-Update hing (Speicher): Stream-Puffer wird vor Updates freigegeben, max. 96 KB mit 80 KB Reserve. Nach fehlgeschlagenem Update automatischer Neustart. |
| 1.6.1 | Fehlerbehebung: Sender blieben nach dem Start auf „Gestoppt“ (Vorpuffern brach den angeforderten Sender ab). |
| 1.6 | Neues kompaktes Gehäuse (102 × 67 × 44 mm) mit losen Tastenkappen, Lochgrill und Schraubsäulen fürs Display. Firmware: eigener Ringpuffer bis 128 KB mit Vorpuffern und stummem Nachpuffern bei Aussetzern, Füllstand in Display und Web-Oberfläche. |
| 1.5 | Online-Updates aus dem Internet entfernt, Updates nur noch per WLAN aus der Arduino IDE oder per Web-Upload |
| 1.4 | Update über WLAN direkt aus der Arduino IDE (Netzwerk-Port, Admin-Passwort) |
| 1.3 | Signierte Online-Updates (in 1.5 wieder entfernt) |
| 1.2 | Tastenbelegung passend zum Modul (^ lauter, v leiser, # OK, \* Menü) |
| 1.1 | Einrichtung per Handy-Hotspot, Web-Oberfläche mit Admin-Passwort, Senderliste im Flash, Firmware-Upload per Web |
| 1.0 | Erste Version: Webradio, 4-Tasten-Bedienung, WLAN-Eingabe per Tasten |

## Lizenz

Der eigene Code dieses Projekts steht unter der MIT-Lizenz (`LICENSE`). Die verwendeten Audio-Bibliotheken ESP8266Audio und ESP32-audioI2S stehen unter der GPL-3.0. Für die fertig gebauten Firmware-Dateien, die sie enthalten, gelten deshalb die Bedingungen der GPL-3.0.
