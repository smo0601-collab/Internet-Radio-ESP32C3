# RetroRadio – Mini-Internetradio mit ESP32-C3

![RetroRadio](docs/Front_Blende.png)

Ein kleines Internetradio im Stil der 50er-Jahre mit ESP32-C3 SuperMini, 0,96"-OLED mit 4 Tasten, MAX98357A-Verstärker und 3-W-Lautsprecher. Das Gehäuse ist komplett 3D-druckbar. Bedient wird es am Gerät über 4 Tasten oder im Browser.

**Version 1.4** · [Anleitung als PDF](docs/RetroRadio_Anleitung.pdf) · [Releases](../../releases)

## Funktionen

- MP3-Webradio (http-Streams), Senderliste mit bis zu 50 Sendern, Titelanzeige als Lauftext
- Bedienung über die 4 Tasten des Display-Moduls (^ v # \*)
- **Einrichtung per Handy:** Hotspot „RetroRadio-Setup“ mit Einrichtungsseite, alternativ WLAN-Eingabe per Tasten
- **Web-Oberfläche** mit Admin-Passwort: Sender bearbeiten, Lautstärke, Helligkeit, Schlaf-Timer, WLAN und Passwort ändern
- **Updates ohne Kabel:** aus der Arduino IDE über WLAN, als .bin-Upload in der Web-Oberfläche oder als signiertes Online-Update von GitHub
- Retro-Gehäuse mit Halterungen für alle Platinen (keine Klebe-Montage im Inneren), Beschriftungsrahmen und Schiebeblende vor dem Display
- Steckbar verkabelt mit Dupont-Kabeln, ohne Lötarbeiten an Kabeln

## Inhalt des Repositorys

| Ordner | Inhalt |
|---|---|
| `RetroRadio/` | Arduino-Sketch: `RetroRadio.ino`, `webui.h`, `update_key.h`, `tools/release.py` |
| `gehaeuse/` | Druckdateien (`.3mf`, `.stl`) und das parametrische Modell `retroradio_case.py` |
| `docs/` | Anleitung als PDF, Steckplan, Zeichnungen, Screenshots |

## Stückliste

| Teil | Hinweis |
|---|---|
| ESP32-C3 SuperMini (schwarz) **mit Stiftleisten** | Leisten so einlöten, dass die Pins **nach oben** zeigen (Kunststoff auf der Bauteilseite), oder fertig gelötet kaufen |
| 0,96" OLED SSD1315 mit 4 Tasten (Pins GND VCC SCL SDA K1–K4) | Stiftleiste zeigt nach hinten |
| **MAX98357A I2S-Verstärker** (blaues Board 18 × 20 mm) mit Stiftleiste + Schraubklemme | **zusätzlich nötig (ca. 3 €)**: Leiste und Klemme oben einlöten, Lötstummel unten auf max. 2,5 mm kürzen |
| Lautsprecher 70 × 30 × 15 mm, 3 W, 8 Ω | JST-Stecker abschneiden, Litzen in die Schraubklemme |
| **14 Dupont-Kabel Buchse–Buchse, 10 cm** | ein 40er-Flachband-Set reicht |
| **1 Dupont-Y-Kabel** (1 Buchse → 2 Buchsen) | für GND, siehe unten |
| Sekundenkleber-Gel oder dünnes doppelseitiges Klebeband | für den Front-Aufsatz |
| **6 × Blechschraube M3 × 8** | 4 × Rückwand, 2 × Display-Klemmbügel |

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
> **Tasten prüfen:** Bei den meisten Modulen schalten K1–K4 nach GND. Das ist im Code voreingestellt (`KEY_ACTIVE_LOW 1`). Stimmen Richtung oder Reihenfolge nicht mit den aufgedruckten Symbolen überein, steck einfach die Kabel um oder ändere `KEY_PINS`. Hat dein Modul nur einen einzigen Tastenausgang (Widerstandsleiter), setze `KEYS_ANALOG 1` und steck ihn auf GPIO 1.

## Firmware aufspielen (Arduino IDE)

1. Boardverwalter: **esp32** von Espressif (Version 3.x) installieren.
2. Bibliotheksverwalter: **ESP8266Audio** (Earle Philhower) und **U8g2** (olikraus) installieren.
3. Unter *Werkzeuge* wählen:
   - Board: **ESP32C3 Dev Module**
   - USB CDC On Boot: **Enabled**
   - CPU Frequency: **160 MHz**
   - Partition Scheme: **Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)**. Das ist nötig für die Senderliste im Flash und für Updates über die Web-Oberfläche.
4. Den Ordner `RetroRadio/` aus diesem Repository verwenden und darin `RetroRadio.ino` öffnen. Die Dateien `webui.h` und `update_key.h` müssen im selben Ordner liegen. Beim Download als ZIP von GitHub heißt der äußere Ordner `Internet-Radio-ESP32C3-main`, der Sketch liegt darin in `RetroRadio/`. Falls das Hochladen nicht startet: **BOOT** gedrückt halten, kurz **RST** drücken, dann BOOT loslassen.

Die bekannte Bibliothek *ESP32-audioI2S* funktioniert nicht auf dem ESP32-C3, weil er nur einen Kern hat. Deshalb verwendet der Code *ESP8266Audio* mit dem Helix-MP3-Decoder.

### Eigene Sender

Sender bearbeitest du bequem in der Web-Oberfläche (siehe unten). Die Liste im Sketch (`DEFAULT_STATIONS`) wird nur beim allerersten Start verwendet. Es funktionieren nur **MP3-Streams über `http://`** (128 kbit/s empfohlen). HTTPS- und AAC-Streams spielen nicht. Passende URLs findest du z. B. auf radio-browser.info (Filter: Codec MP3).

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

Das kann die Web-Oberfläche:
- **Bedienung:** Sender wechseln, Start/Stopp, Lautstärke, aktuellen Titel sehen
- **Senderliste bearbeiten:** hinzufügen, umbenennen, sortieren, löschen. Maximal 50 Sender, sie werden im Flash gespeichert.
- **Einstellungen:** Display-Helligkeit, Schlaf-Timer, Standby
- **WLAN ändern** und **Admin-Passwort ändern**
- **Firmware-Update ohne Kabel:** in der Arduino-IDE *Sketch → Kompilierte Binärdatei exportieren*, dann die `RetroRadio.ino.bin` aus dem Sketch-Ordner (Unterordner `build`) hochladen.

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

**Menü:** Senderliste · WLAN per Handy · WLAN per Tasten · Helligkeit · Schlaf-Timer (15/30/60/90 min) · Update · Info (Web-Adresse, Login, Signal) · Standby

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

Ohne Arduino IDE geht es weiterhin über die **Web-Oberfläche** (.bin-Datei hochladen) oder über die **Online-Updates** unten.

## Online-Updates

Das Radio holt neue Firmware-Versionen selbst aus dem Internet. Es prüft **einmal täglich** (und 1 Minute nach dem Start) eine kleine Manifest-Datei. Gibt es eine neuere Version, zeigt es **„UPD“** im Display und in der Web-Oberfläche an. Installiert wird auf Knopfdruck oder auf Wunsch automatisch.

**So läuft ein Update ab:** Das Radio lädt die Firmware per HTTPS, prüft die **SHA-256-Prüfsumme** und die **digitale Signatur** und schreibt sie in den zweiten Programmspeicher. Erst wenn alles stimmt, startet es neu. Schlägt etwas fehl (Abbruch, falsche Prüfsumme, falsche Signatur), bleibt die alte Firmware unverändert und das Radio spielt weiter.

### Einmalig einrichten

1. Python installieren, dann im Sketch-Ordner `RetroRadio/`: `pip install cryptography`
2. **Schlüssel erzeugen:** `python tools/release.py keygen`
   - schreibt den öffentlichen Schlüssel nach `update_key.h`
   - legt den **privaten Schlüssel** `tools/update_private_key.pem` an. **Gut sichern und nie veröffentlichen.** Wer ihn hat, kann Firmware für dein Radio signieren. Geht er verloren, nimmt das Radio keine Online-Updates mehr an, bis du es einmal per USB oder Web-Upload neu flashst.
3. Sketch neu kompilieren und **einmal per USB oder Web-Upload flashen**. Erst dann kennt das Radio den Schlüssel.
4. Für eigene Releases ein GitHub-Repository verwenden (z. B. einen Fork dieses Repositorys). Es darf öffentlich sein, die `.gitignore` hält den privaten Schlüssel heraus.
5. In der Web-Oberfläche unter **Online-Update** als Adresse eintragen:
   `https://github.com/smo0601-collab/Internet-Radio-ESP32C3/releases/latest/download/manifest.json`
   Dann **Speichern**. Wahlweise „automatisch installieren“ anhaken. Das Radio installiert dann nur, wenn es gerade still ist (Standby oder gestoppt), und bleibt danach still.

### Neue Version veröffentlichen

1. In `RetroRadio.ino` die Versionsnummer erhöhen, z. B. `#define FW_VERSION "1.4"`.
2. Arduino-IDE: **Sketch → Kompilierte Binärdatei exportieren**.
3. `python tools/release.py build --url-base https://github.com/smo0601-collab/Internet-Radio-ESP32C3/releases/latest/download/ --notes "Was ist neu"`
   Das legt im Ordner `release/` die Dateien **RetroRadio.bin** und **manifest.json** an.
4. Bei GitHub: **Releases → Draft a new release**, Tag z. B. `v1.4`, beide Dateien als Anhang hochladen und **Publish release**.
5. Fertig. Die Radios melden die neue Version spätestens am nächsten Tag. Sofort geht es mit **Jetzt prüfen** in der Web-Oberfläche oder **Menü → Update → #**. Installieren kannst du dann mit dem Knopf in der Web-Oberfläche oder mit **# lang** am Radio.

Statt GitHub geht jeder Webserver: `manifest.json` und `RetroRadio.bin` in denselben Ordner legen und `--url-base` auf diesen Ordner setzen.

> **Ohne Schlüssel:** Ist `update_key.h` leer (Auslieferungszustand), prüft das Radio nur die SHA-256-Prüfsumme aus dem Manifest. Das schützt vor kaputten Downloads, aber nicht vor absichtlich untergeschobener Firmware. Richte deshalb besser den Schlüssel ein.
>
> **Zur Verbindung:** Das Radio nutzt HTTPS, prüft aber das Server-Zertifikat nicht, weil sich die Zertifikate von GitHub regelmäßig ändern. Die Echtheit der Firmware sichert stattdessen die Signatur.

## Gehäuse drucken

![Gehäuse-Ansichten](docs/Vorschau.png)

Dateien in `gehaeuse/` (Bilder und Zeichnungen in `docs/`):

- `RetroRadio_Gehaeuse.3mf`: alle 4 Teile auf einer Platte, druckfertig ausgerichtet (Schale, Rückwand, 2 Display-Klemmbügel)
- `RetroRadio_Schale.stl`, `RetroRadio_Rueckwand.stl`, `RetroRadio_Display_Klemmbuegel.stl` (2× drucken): einzeln
- `RetroRadio_Front_Aufsatz.3mf`: Beschriftungsrahmen, Schiebeblende, Endstopper (separat drucken)
- `docs/Rahmen_Zeichnung.png`: Maßzeichnung des Rahmens zum Vergleich mit deinem Display-Modul
- `retroradio_case.py`: parametrisches Modell. Maße oben anpassen, dann `python3 retroradio_case.py`.

Außenmaß: 136 × 72 × 48 mm (B × H × T), plus 2,5 mm Füße.

**Druckplatte:** Alle Teile zusammen brauchen ca. 196 × 155 mm. Das passt auf 220er-Drucker (Ender 3, Bambu A1/P1/X1, Prusa MK3/MK4). Bei kleineren Druckbetten (z. B. A1 mini) druckst du die Teile einzeln, jedes passt auch auf 180 × 180 mm.

**Druck:** PLA/PETG, 0,2 mm Schichthöhe, 3 Wandlinien, 15 % Infill, **keine Stützen**. Die Schale liegt mit der Front auf dem Druckbett, die Rückwand mit der Außenseite, die Klemmbügel mit dem flachen Rücken. Retro-Tipp: Schale in Holz-PLA oder Braun drucken, Rückwand in Creme. Die Zierrillen kannst du danach mit Goldlack nachziehen.

> **Vor dem Druck nachmessen!** Die Maße des Tastenmoduls (`MOD_W`, `MOD_H`) und des SuperMini (`ESP_L` inkl. Überstand der USB-Buchse) schwanken je nach Händler. Das Frontfenster (41 × 24 mm) lässt Display und alle 4 Tasten frei. Die Front ist dort nur 1,6 mm dick, damit die Tasten gut herausragen.

## Front-Aufsatz: Beschriftungsrahmen und Schiebeblende

![Schiebeblende offen und geschlossen](docs/Front_Blende.png)

![Beschriftungsrahmen](docs/Rahmen_Zeichnung.png)

Vor das Display kommt ein **Beschriftungsrahmen**. Er hat einen Ausschnitt für das Display, Löcher für die 4 Tasten, gravierte Symbole rechts neben jeder Taste (▲ ▼ OK ≡) und eine Legende unter dem Display („▲ lauter ▼ leiser / OK Sender ≡ Menü“). Oben und unten hat er Führungsschienen. Darin läuft eine **Schiebeblende**, die Display und Tasten abdeckt. Zum Öffnen schiebst du sie nach links über den Lautsprechergrill. Ihre Schlitze liegen dann genau über den Grillschlitzen, rund 96 % der Grillfläche bleiben frei.

**Drucken** (`RetroRadio_Front_Aufsatz.3mf`, ohne Stützen):
- Rahmen mit der Klebefläche nach unten. Die Schienen haben 45°-Schrägen, die druckt jeder Drucker sauber.
- **Tipp für farbige Schrift:** Druck den Rahmen in Gold oder Messing und stell einen **Farbwechsel bei 0,8 mm Höhe** ein (zuerst Schwarz oder Dunkelbraun). Die Gravuren erscheinen dann dunkel auf Gold. Ohne Farbwechsel kannst du die Gravuren mit Acrylfarbe auslegen und die Oberfläche abwischen.
- Schiebeblende in Creme oder Elfenbein, die Griffleiste zeigt nach oben.

**Montage:**
1. Zuerst den Rahmen **ohne Kleber** anhalten, mit eingeschaltetem Display. Display-Ausschnitt und Tastenlöcher müssen über Display und Tasten sitzen. Der rechte Rahmenrand liegt etwa 2 mm vor der rechten Gehäusekante.
2. Rahmen aufkleben (Gel-Sekundenkleber sparsam, oder dünnes doppelseitiges Klebeband).
3. Schiebeblende von links in die Schienen schieben.
4. Den **Endstopper** links in die untere Schiene kleben, damit die Blende nicht herausrutscht.

> **Lage von Display und Tasten:** Sie wurde aus einem Foto des Moduls ermittelt (Schrägansicht herausgerechnet, die 4 Befestigungslöcher als Bezug). `docs/Rahmen_Zeichnung.png` zeigt den Rahmen über dem Modul. Halte den Rahmen vor dem Kleben trotzdem einmal an. Weichen die Positionen ab, trägst du in `retroradio_case.py` die gemessenen Werte bei `DISP_DX/DISP_DZ`, `KEY_DX` und `KEY_DZ` ein (Abstand von der Modulmitte in mm) und lässt das Skript neu laufen. Die Symbole stellst du mit `KEY_SYM` ein, die Legende mit `LEGEND`.
>
> **Tastenhöhe:** Die Tasten liegen im Fenster der Front, vor ihnen ist nur der 1,2 mm dünne Rahmen mit 7 × 4,2 mm großen Schlitzen. Flache SMD-Taster (ca. 2,5 mm hoch) liegen damit etwa 0,3 mm unter der Rahmenoberfläche. Mit der Fingerkuppe lassen sie sich gut drücken. Liegen die Tasten bei deinem Modul tiefer, helfen kleine aufgeklebte Tastenstößel.

## Halterungen

![Halterungen](docs/Halterungen.png)

Alle drei Platinen werden ohne Kleber gehalten:

| Bauteil | Halterung | So geht's |
|---|---|---|
| **Display-Modul** | 4 Eckwinkel + **2 Klemmbügel** (separat gedruckt) | Modul von innen ins Fenster legen, Bügel oben und unten aufsetzen, je 1 Schraube M3 × 8. Die Bügel drücken nur auf die 4 Platinenecken. So bleibt die Stiftleiste an jeder Kante frei, auch mit aufgesteckten Dupont-Steckern. |
| **ESP32-C3** | Schiebeführung am Boden, **2 Krallen** vorn, **Niederhalter** an der Rückwand | Platine mit den Pins nach oben von hinten einschieben, bis die Vorderkante unter die Krallen rutscht. Die Rückwand drückt beim Zuschrauben von oben auf die USB-Buchse. |
| **MAX98357A** | **Schiebeschienen** mit Lippen links/rechts | Von hinten einschieben, **Schraubklemme (+/−) vorn** Richtung Lautsprecher, Stiftleiste hinten. Er stößt vorn an einen Anschlag. Die Lautsprecherkabel gehen so auf kurzem Weg in die Klemme. |

Die Auflagen unter ESP (2 mm) und Verstärker (3 mm) liegen nur in der Mitte. Die Lötstummel der Stiftleisten an der Unterseite stoßen also nicht an. Stummel, die länger als 1,5 mm sind, kürzt du mit dem Seitenschneider.

> **Vorher nachmessen:** Die Klemmbügel gehen von 1,6 mm Platinenstärke beim Display aus (`MOD_PCB_T`). Ist deine Platine dünner, klemmt der Bügel nicht fest. Dann eine Lage Isolierband auf die Ecken kleben oder den Wert im Skript anpassen und neu erzeugen.

## Zusammenbau

1. Alles nach Steckplan zusammenstecken und auf dem Tisch testen (Ton, Display, Tasten).
2. Lautsprecher in den Rahmen hinter dem Grill setzen und am Rand mit etwas Heißkleber fixieren. Er ist das einzige Teil ohne eigene Klemmung.
3. Display-Modul von innen einlegen und die beiden Klemmbügel festschrauben. Schrauben nur handfest anziehen, sonst kann die Glasscheibe des Displays brechen.
4. Verstärker und ESP von hinten in ihre Halter schieben.
5. Dupont-Kabel aufstecken. Wenn du magst, einen Tropfen Heißkleber über die Steckerreihen geben.
6. Rückwand aufsetzen und mit 4 Schrauben festziehen. Die USB-C-Buchse muss mittig im Ausschnitt sitzen.

## Fehlersuche

- **Hotspot „RetroRadio-Setup“ erscheint nicht:** Menü → WLAN per Handy wählen. Manche Handys verbinden sich erst, wenn man „ohne Internet verbunden bleiben“ bestätigt.
- **retroradio.local geht nicht:** die IP-Adresse aus Menü → Info verwenden.
- **Online-Update: „Server nicht erreichbar“:** Adresse prüfen (im Browser öffnen, dort muss die manifest.json erscheinen). **„Signatur ungültig“:** Das Release wurde mit einem anderen Schlüssel signiert als dem im Radio. **„zu groß / Partition?“:** Partitionsschema muss „Minimal SPIFFS (… with OTA …)“ sein.
- **Senderliste wird nicht gespeichert / „LittleFS nicht verfügbar“ im Serial-Monitor:** falsches Partitionsschema. Mit „Minimal SPIFFS (… with OTA …)“ neu flashen.

- **Kein Ton, Display ok:** BCLK/LRC/DIN vertauscht? Hat VIN am MAX98357A 5 V? Im Serial-Monitor (115200) sollte „läuft“ erscheinen.
- **Aussetzer:** WLAN-Signal prüfen (Menü → Info, besser als −70 dBm). Einen Sender mit 128 kbit/s wählen. Die kleine Keramikantenne der SuperMini ist schwach: Router möglichst nah, Gehäuse nicht direkt an Metall stellen. Hilft das nicht, gibt es einen bekannten Umbau mit einem 31 mm langen Draht als Antenne.
- **Display bleibt schwarz:** SDA/SCL vertauscht (GPIO 3 = SDA, GPIO 4 = SCL)? Sitzen die Dupont-Stecker fest? Manche Module haben die Adresse 0x3D. Dann im Sketch `u8g2.setI2CAddress(0x3D * 2);` vor `u8g2.begin()` einfügen.
- **Wackelkontakt / Radio startet neu beim Berühren:** meist ein lockerer Dupont-Stecker, oft am GND-Y-Kabel. Stecker leicht zusammendrücken oder mit Heißkleber sichern.

## Versionen

| Version | Änderungen |
|---|---|
| 1.4 | Update über WLAN direkt aus der Arduino IDE (Netzwerk-Port, Admin-Passwort) |
| 1.3 | Signierte Online-Updates (Manifest + SHA-256 + Signatur) |
| 1.2 | Tastenbelegung passend zum Modul (^ lauter, v leiser, # OK, \* Menü) |
| 1.1 | Einrichtung per Handy-Hotspot, Web-Oberfläche mit Admin-Passwort, Senderliste im Flash, Firmware-Upload per Web |
| 1.0 | Erste Version: Webradio, 4-Tasten-Bedienung, WLAN-Eingabe per Tasten |
