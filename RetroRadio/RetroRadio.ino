/*
  ===========================================================================
   RetroRadio – Mini-Internetradio
   ESP32-C3 SuperMini + 0,96" OLED (SSD1315, I2C) + 4 Tasten
   + MAX98357A I2S-Verstärker + 3 W / 8 Ohm Lautsprecher
  ===========================================================================

  Bibliotheken (Arduino IDE -> Bibliotheksverwalter):
    - "ESP8266Audio" von Earle F. Philhower   (>= 2.0, getestet mit 2.4.x)
    - "U8g2" von olikraus                      (>= 2.35)
  Board-Paket: "esp32" von Espressif (>= 3.0)
    Board: "ESP32C3 Dev Module"
    USB CDC On Boot: "Enabled"   (sonst keine Serial-Ausgabe über USB-C)
    Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA/190KB SPIFFS)"
                      (nötig für Senderliste im Flash + Firmware-Update per Web)
    CPU Frequency: 160 MHz

  Hinweis: Die bekannte Bibliothek "ESP32-audioI2S" läuft NICHT auf dem
  ESP32-C3 (Single-Core). Deshalb wird hier ESP8266Audio (Helix-MP3) benutzt.
  Es werden nur MP3-Streams über http:// unterstützt (kein https, kein AAC).

  Bedienung (4 Tasten am Modul, von oben nach unten):  [^]  [v]  [#]  [*]
    Radio-Anzeige:  ^/v  Lautstärke +/-   (gedrückt halten = schnell)
                    #    = OK, *  = MENÜ
                    OK   nächster Sender, lang: vorheriger Sender
                    MENÜ Menü öffnen,     lang: Standby (aus/an)
    In Listen:      ^/v  hoch/runter, OK auswählen, MENÜ zurück
    Passwort:       ^/v  Zeichen wählen, OK Zeichen anhängen,
                    MENÜ Zeichen löschen, OK lang: verbinden,
                    MENÜ lang: abbrechen

  Einrichtung per Handy (nach dem ersten Flashen automatisch):
    Das Radio öffnet das WLAN "RetroRadio-Setup". Handy verbinden, die Seite
    öffnet sich von selbst (sonst http://192.168.4.1). Dort WLAN und
    Admin-Passwort eintragen.
  Online-Update: Das Radio prüft einmal täglich eine Manifest-Datei (z. B. in
    einem GitHub-Release) und installiert neue Versionen auf Wunsch selbst.
    Adresse in der Web-Oberfläche eintragen, Release mit tools/release.py bauen.
  Update aus der Arduino-IDE über WLAN (ohne USB-Kabel):
    Werkzeuge -> Port -> Netzwerk-Ports -> "retroradio at 192.168.x.x" wählen,
    dann normal hochladen. Passwort = Admin-Passwort der Web-Oberfläche.
  Web-Oberfläche: http://retroradio.local oder http://<IP> (siehe Menü -> Info)
    Benutzer: admin, Passwort: bei der Einrichtung festgelegt
    (ohne Einrichtung per Handy: zufälliges Passwort, steht unter Menü -> Info)
*/

#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <Preferences.h>
#include <U8g2lib.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <ArduinoOTA.h>
#include <LittleFS.h>
#include <vector>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <memory>
#include "mbedtls/sha256.h"
#include "mbedtls/pk.h"
#include "mbedtls/base64.h"
#include "webui.h"
// Öffentlicher Schlüssel für signierte Online-Updates (optional).
// Fehlt update_key.h im Sketch-Ordner, gilt ein leerer Schlüssel:
// Online-Updates werden dann nur per SHA-256-Prüfsumme kontrolliert.
#if __has_include("update_key.h")
#include "update_key.h"
#else
static const char UPDATE_PUBKEY[] = "";
#endif

#include "AudioFileSourceICYStream.h"
#include "AudioFileSourceBuffer.h"
#include "AudioGeneratorMP3a.h"   // Helix-MP3-Decoder (schneller als libmad)
#include "AudioOutputI2S.h"

#define FW_VERSION "1.4"

// =========================== PINBELEGUNG ===================================
// Optimiert für Dupont-Steckkabel am ESP32-C3 SuperMini (Stiftleisten nach oben):
//
//   linke Leiste (USB oben):  5V  G  3.3  4   3   2   1   0
//                             |   |   |   |   |   -   |   |
//                           AMP OLED OLED SCL SDA frei K1  K2
//                           VIN GND  VCC
//   rechte Leiste:            5   6   7   8   9   10  20  21
//                             |   |   |   -   -   |   |   -
//                           LRC BCLK DIN frei frei K3  K4 frei
//
// - OLED: GND/VCC/SCL/SDA liegen nebeneinander wie am Modul (4er-Block)
// - MAX98357A: LRC/BCLK/DIN liegen nebeneinander wie am Verstärker (3er-Block)
// - Die Strapping-Pins 2, 8 und 9 bleiben frei -> sicheres Booten,
//   BOOT-Taste und blaue LED funktionieren weiter.
#define PIN_I2C_SDA    3
#define PIN_I2C_SCL    4

#define PIN_I2S_LRC    5   // MAX98357A  LRC
#define PIN_I2S_BCLK   6   // MAX98357A  BCLK
#define PIN_I2S_DOUT   7   // MAX98357A  DIN

// --- Tasten -----------------------------------------------------------------
// KEYS_ANALOG 0: jede Taste an eigenem GPIO (gegen GND, interne Pull-ups)
// KEYS_ANALOG 1: alle Tasten über Widerstandsleiter an EINEM ADC-Pin
//               (manche OLED-Tastenmodule haben nur einen "KEY"/"AD"-Ausgang)
#define KEYS_ANALOG    0

// Reihenfolge: ^ (K1, oben), v (K2), # = OK (K3), * = MENÜ (K4, unten)
// Intern heißen ^/v K_LEFT/K_RIGHT (= hoch/runter in Listen).
const uint8_t KEY_PINS[4] = { 1, 0, 10, 20 };
#define KEY_ACTIVE_LOW 1   // 1 = Taste zieht nach GND (Standard)

// Nur für KEYS_ANALOG 1:
#define PIN_KEY_ADC    1
// Rohwerte (0..4095) je Taste. Zum Kalibrieren KEY_ADC_DEBUG auf 1 setzen,
// Serial-Monitor öffnen, jede Taste drücken und Werte hier eintragen.
const int KEY_ADC_LEVEL[4] = { 0, 800, 1650, 2500 };
#define KEY_ADC_TOL    250
#define KEY_ADC_DEBUG  0

// =========================== SENDERLISTE ===================================
// Standardliste für den ersten Start. Danach wird die Liste im Flash
// gespeichert (/stations.txt) und über die Web-Oberfläche bearbeitet.
// Nur MP3 über http:// ! Leitet ein Sender auf https um, spielt er nicht.
struct Station { const char *name; const char *url; };
const Station DEFAULT_STATIONS[] = {
  { "Deutschlandfunk",   "http://st01.dlf.de/dlf/01/128/mp3/stream.mp3" },
  { "DLF Kultur",        "http://st02.dlf.de/dlf/02/128/mp3/stream.mp3" },
  { "1LIVE",             "http://wdr-1live-live.icecast.wdr.de/wdr/1live/live/mp3/128/stream.mp3" },
  { "WDR 2",             "http://wdr-wdr2-rheinland.icecast.wdr.de/wdr/wdr2/rheinland/mp3/128/stream.mp3" },
  { "NDR 2",             "http://icecast.ndr.de/ndr/ndr2/niedersachsen/mp3/128/stream.mp3" },
  { "SWR3",              "http://liveradio.swr.de/sw282p3/swr3/play.mp3" },
  { "Radio Bob!",        "http://streams.radiobob.de/bob-national/mp3-192/streams.radiobob.de/" },
  { "Radio Swiss Classic","http://stream.srg-ssr.ch/m/rsc_de/mp3_128" },
  { "Radio Paradise",    "http://stream.radioparadise.com/mp3-128" },
  { "SomaFM Groove Salad","http://ice1.somafm.com/groovesalad-128-mp3" },
  { "SomaFM Secret Agent","http://ice1.somafm.com/secretagent-128-mp3" },
  { "SomaFM Underground 80s","http://ice1.somafm.com/u80s-128-mp3" },
};
const int NUM_DEFAULT_STATIONS = sizeof(DEFAULT_STATIONS) / sizeof(DEFAULT_STATIONS[0]);
#define MAX_STATIONS 50

struct StationEntry { String name; String url; };
std::vector<StationEntry> stations;
SemaphoreHandle_t stMutex;               // schützt "stations" gegen den Audio-Task
#define NUM_STATIONS ((int)stations.size())

// =========================== WLAN / WEB =====================================
#define AP_SSID        "RetroRadio-Setup"
#define MDNS_NAME      "retroradio"
#define ADMIN_USER     "admin"

// Online-Update: Standard-Adresse der Manifest-Datei (kann in der Web-Oberfläche
// geändert werden), z. B.
// "https://github.com/DEINNAME/RetroRadio/releases/latest/download/manifest.json"
#define UPDATE_URL_DEFAULT ""
#define UPD_CHECK_MS       (24UL * 3600UL * 1000UL)   // täglich prüfen

// =========================== EINSTELLUNGEN =================================
#define VOL_MAX          20
#define VOL_DEFAULT      8
#define MAX_GAIN         1.0f      // 1.0 = volle Aussteuerung (MAX98357A hat +9 dB)
#define STREAM_BUF_SIZE  (24 * 1024)
#define RETRY_MS         4000
#define STATION_DELAY_MS 700       // Wartezeit nach Senderwechsel per Taste
#define SAVE_DELAY_MS    3000      // Einstellungen verzögert speichern (Flash schonen)
#define WIFI_TIMEOUT_MS  15000

WebServer server(80);
DNSServer dns;
bool     portalActive = false;
bool     mdnsStarted  = false;
bool     otaRunning   = false;
bool     otaAuthOk    = false;
bool     arduinoOtaOn = false;
#define  OTA_PORT     3232
uint32_t restartAt    = 0;
String   adminPass;
String   portalNetsJson = "[]";
bool     adminIsCustom = false;   // Admin-Passwort selbst festgelegt?
bool     wantPlay      = false;   // soll gerade Musik laufen?
uint32_t portalSince   = 0;

// Online-Update
String   updUrl, updAvail, updNotes, updBinUrl, updSha, updSig, updMsg;
bool     updAuto = false, updCheckReq = false, updInstallReq = false, updAutoTried = false;
bool     updWasPlaying = true;
uint32_t updNextCheck = 0;

// ===========================================================================
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Preferences prefs;

// ---------------- gemeinsamer Zustand Audio-Task <-> UI --------------------
enum PlayState : uint8_t { PS_STOPPED, PS_CONNECTING, PS_PLAYING, PS_ERROR };
volatile PlayState playState = PS_STOPPED;

enum CmdType : uint8_t { CMD_PLAY, CMD_STOP, CMD_VOL };
struct AudioCmd { CmdType type; int16_t arg; };
QueueHandle_t audioQ;

SemaphoreHandle_t titleMutex;
char streamTitle[160] = "";
volatile uint32_t titleVersion = 0;

// ---------------- Tasten-Typen ----------------------------------------------
// Muss vor der ersten Funktion stehen: Die Arduino-IDE erzeugt automatisch
// Funktionsprototypen und setzt sie vor die erste Funktion.
enum Key : int8_t { K_NONE = -1, K_LEFT = 0, K_RIGHT, K_OK, K_MENU };
enum KeyEvt : uint8_t { EV_SHORT, EV_LONG, EV_REPEAT };
struct KeyEvent { Key key; KeyEvt ev; };

// ---------------- Einstellungen ---------------------------------------------
int  curStation = 0;
int  volume     = VOL_DEFAULT;
int  contrast   = 200;
bool standby    = false;
uint32_t saveAt = 0;

// ===========================================================================
//                               AUDIO-TASK
// ===========================================================================
static AudioOutputI2S            *aOut = nullptr;
static AudioGeneratorMP3a        *aMp3 = nullptr;
static AudioFileSourceICYStream  *aSrc = nullptr;
static AudioFileSourceBuffer     *aBuf = nullptr;
static uint8_t                   *aBufMem = nullptr;

static float volToGain(int v) {
  float f = (float)v / VOL_MAX;
  return f * f * MAX_GAIN;          // quadratisch -> gehörrichtiger
}

// ICY-Titel kommen oft als Latin-1. Für U8g2 nach UTF-8 wandeln.
static void toUtf8(const char *in, char *out, size_t outLen) {
  // gültiges UTF-8?
  bool valid = true;
  for (const uint8_t *p = (const uint8_t *)in; *p && valid; ) {
    if (*p < 0x80) { p++; continue; }
    int n = (*p & 0xE0) == 0xC0 ? 1 : (*p & 0xF0) == 0xE0 ? 2 : (*p & 0xF8) == 0xF0 ? 3 : -1;
    if (n < 0) { valid = false; break; }
    p++;
    for (int i = 0; i < n; i++, p++) if ((*p & 0xC0) != 0x80) { valid = false; break; }
  }
  size_t o = 0;
  for (const uint8_t *p = (const uint8_t *)in; *p && o + 3 < outLen; p++) {
    if (valid || *p < 0x80) out[o++] = *p;
    else { out[o++] = 0xC0 | (*p >> 6); out[o++] = 0x80 | (*p & 0x3F); }
  }
  out[o] = 0;
}

static void setTitle(const char *t) {
  xSemaphoreTake(titleMutex, portMAX_DELAY);
  toUtf8(t, streamTitle, sizeof(streamTitle));
  // Leerzeichen am Rand entfernen
  size_t l = strlen(streamTitle);
  while (l && streamTitle[l - 1] == ' ') streamTitle[--l] = 0;
  titleVersion++;
  xSemaphoreGive(titleMutex);
}

static void mdCallback(void *, const char *type, bool, const char *str) {
  if (strcmp(type, "StreamTitle") == 0) setTitle(str);
}

static void closeStream() {
  if (aMp3 && aMp3->isRunning()) aMp3->stop();
  if (aBuf) { delete aBuf; aBuf = nullptr; }
  if (aSrc) { aSrc->close(); delete aSrc; aSrc = nullptr; }
}

static bool openStream(int idx) {
  closeStream();
  setTitle("");
  playState = PS_CONNECTING;
  if (WiFi.status() != WL_CONNECTED) { playState = PS_ERROR; return false; }

  static char url[256];
  xSemaphoreTake(stMutex, portMAX_DELAY);
  bool valid = idx >= 0 && idx < (int)stations.size();
  if (valid) strlcpy(url, stations[idx].url.c_str(), sizeof(url));
  xSemaphoreGive(stMutex);
  if (!valid) { playState = PS_ERROR; return false; }

  Serial.printf("[Audio] Verbinde: %s\n", url);
  aSrc = new AudioFileSourceICYStream();
  aSrc->RegisterMetadataCB(mdCallback, nullptr);
  if (!aSrc->open(url)) {
    Serial.println("[Audio] HTTP-Fehler");
    delete aSrc; aSrc = nullptr;
    playState = PS_ERROR;
    return false;
  }
  aBuf = new AudioFileSourceBuffer(aSrc, aBufMem, STREAM_BUF_SIZE);
  if (!aMp3->begin(aBuf, aOut)) {
    Serial.println("[Audio] Decoder-Start fehlgeschlagen");
    closeStream();
    playState = PS_ERROR;
    return false;
  }
  playState = PS_PLAYING;
  Serial.printf("[Audio] läuft, freier Heap: %u\n", ESP.getFreeHeap());
  return true;
}

static void audioTask(void *) {
  aBufMem = (uint8_t *)malloc(STREAM_BUF_SIZE);
  aOut = new AudioOutputI2S();
  aOut->SetPinout(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
  aOut->SetOutputModeMono(true);
  aOut->SetGain(volToGain(volume));
  aMp3 = new AudioGeneratorMP3a();

  int      wantStation = -1;
  uint32_t retryAt = 0;

  for (;;) {
    // Alle anstehenden Befehle abholen – nur der letzte Senderwunsch zählt
    AudioCmd c;
    int  playReq = -2;                         // -2 = nichts, -1 = stopp
    TickType_t wait = aMp3->isRunning() ? 0 : pdMS_TO_TICKS(50);
    while (xQueueReceive(audioQ, &c, wait) == pdTRUE) {
      wait = 0;
      if (c.type == CMD_VOL)  aOut->SetGain(volToGain(c.arg));
      if (c.type == CMD_PLAY) playReq = c.arg;
      if (c.type == CMD_STOP) playReq = -1;
    }
    if (playReq == -1) {
      wantStation = -1;
      closeStream();
      playState = PS_STOPPED;
    } else if (playReq >= 0) {
      wantStation = playReq;
      if (!openStream(wantStation)) retryAt = millis() + RETRY_MS;
    }

    if (aMp3->isRunning()) {
      if (!aMp3->loop()) {                     // Stream abgerissen
        Serial.println("[Audio] Stream unterbrochen");
        closeStream();
        playState = PS_ERROR;
        retryAt = millis() + 1000;
      }
      vTaskDelay(1);                           // UI & WLAN Luft lassen
    } else if (wantStation >= 0 && playState == PS_ERROR &&
               (int32_t)(millis() - retryAt) >= 0) {
      if (!openStream(wantStation)) retryAt = millis() + RETRY_MS;
    }
  }
}

static void audioSend(CmdType t, int arg = 0) {
  AudioCmd c{ t, (int16_t)arg };
  xQueueSend(audioQ, &c, 0);
}

// ===========================================================================
//                                 TASTEN
// ===========================================================================

#define LONG_MS    700
#define REPEAT_MS  450
#define REPEAT_IV  110

static Key readRawKey() {
#if KEYS_ANALOG
  int v = analogRead(PIN_KEY_ADC);
#if KEY_ADC_DEBUG
  static uint32_t t = 0;
  if (millis() - t > 300) { t = millis(); Serial.printf("ADC: %d\n", v); }
#endif
  for (int i = 0; i < 4; i++)
    if (abs(v - KEY_ADC_LEVEL[i]) < KEY_ADC_TOL) return (Key)i;
  return K_NONE;
#else
  for (int i = 0; i < 4; i++) {
    bool on = digitalRead(KEY_PINS[i]) == (KEY_ACTIVE_LOW ? LOW : HIGH);
    if (on) return (Key)i;
  }
  return K_NONE;
#endif
}

// Liefert true, wenn ein Ereignis vorliegt. Kurz = beim Loslassen,
// Lang = nach LONG_MS, Repeat für ◄/► während des Haltens.
static bool pollKeys(KeyEvent &e) {
  static Key      stable = K_NONE, last = K_NONE;
  static uint32_t changedAt = 0, pressedAt = 0, lastRep = 0;
  static bool     longDone = false;

  uint32_t now = millis();
  Key k = readRawKey();
  if (k != last) { last = k; changedAt = now; }
  if (now - changedAt < 25) return false;      // Entprellung

  if (k != stable) {
    Key prev = stable;
    stable = k;
    if (k != K_NONE) { pressedAt = now; lastRep = now; longDone = false; return false; }
    if (prev != K_NONE && !longDone) { e = { prev, EV_SHORT }; return true; }
    return false;
  }
  if (stable == K_NONE) return false;

  uint32_t held = now - pressedAt;
  if ((stable == K_LEFT || stable == K_RIGHT) && held > REPEAT_MS && now - lastRep > REPEAT_IV) {
    lastRep = now; longDone = true;
    e = { stable, EV_REPEAT }; return true;
  }
  if ((stable == K_OK || stable == K_MENU) && !longDone && held > LONG_MS) {
    longDone = true;
    e = { stable, EV_LONG }; return true;
  }
  return false;
}

// ===========================================================================
//                                ANZEIGE / UI
// ===========================================================================
enum Screen : uint8_t { SCR_RADIO, SCR_MENU, SCR_STATIONS, SCR_WIFI_SCAN,
                        SCR_WIFI_PASS, SCR_CONTRAST, SCR_SLEEP, SCR_INFO, SCR_PORTAL, SCR_UPDATE };
Screen screen = SCR_RADIO;
bool   dirty  = true;

int      menuSel = 0, listSel = 0, listTop = 0;
uint32_t volShownUntil = 0;
int      pendingStation = -1;
uint32_t pendingAt = 0;
uint32_t sleepAt = 0;          // 0 = Sleep-Timer aus
int      sleepSel = 0;
const int SLEEP_OPTS[] = { 0, 15, 30, 60, 90 };

// Lauftext
int      scrollX = 0;
uint32_t scrollT = 0, lastTitleVer = 0;
char     titleCopy[160] = "";

// WLAN-Einrichtung
int      numNets = 0;
String   ssidSel;
String   passBuf;
int      charIdx = 0;
const char CHARSET[] =
  "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
  " !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";
const int CHARSET_LEN = sizeof(CHARSET) - 1;

const char *MENU_ITEMS[] = { "Senderliste", "WLAN per Handy", "WLAN per Tasten",
                             "Helligkeit", "Schlaf-Timer", "Update", "Info", "Standby" };
const int MENU_N = 8;

// ------------------------------------------------------------------------
static void drawWifiIcon(int x, int y) {               // y = Unterkante
  int bars = 0;
  if (WiFi.status() == WL_CONNECTED) {
    int r = WiFi.RSSI();
    bars = r > -55 ? 4 : r > -65 ? 3 : r > -75 ? 2 : 1;
  }
  for (int i = 0; i < 4; i++) {
    int h = 2 + i * 2;
    if (i < bars) u8g2.drawBox(x + i * 3, y - h, 2, h);
    else          u8g2.drawPixel(x + i * 3, y - 1);
  }
  if (WiFi.status() != WL_CONNECTED) { u8g2.drawLine(x, y - 8, x + 10, y); }
}

static void drawHeader(const char *title) {
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawUTF8(0, 8, title);
  drawWifiIcon(116, 9);
  u8g2.drawHLine(0, 11, 128);
}

// Retro-Senderskala mit Zeiger
static void drawDial(int sel) {
  const int y = 54, x0 = 6, x1 = 121;
  u8g2.drawHLine(x0, y, x1 - x0 + 1);
  for (int x = x0; x <= x1; x += 5) u8g2.drawVLine(x, y - ((x - x0) % 25 == 0 ? 4 : 2), (x - x0) % 25 == 0 ? 4 : 2);
  int px = NUM_STATIONS > 1 ? x0 + (long)(x1 - x0) * sel / (NUM_STATIONS - 1) : (x0 + x1) / 2;
  u8g2.drawBox(px - 1, y - 9, 3, 13);
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.drawStr(x0 - 2, 63, "MW");
  u8g2.drawStr(x1 - 6, 63, "UKW");
}

static void drawRadio() {
  char hdr[24];
  int shown = pendingStation >= 0 ? pendingStation : curStation;
  snprintf(hdr, sizeof(hdr), "%02d/%02d", shown + 1, NUM_STATIONS);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 8, hdr);
  // Status
  const char *st = standby ? "" :
                   playState == PS_PLAYING ? "\xE2\x99\xAA" :   // ♪
                   playState == PS_CONNECTING ? "..." :
                   playState == PS_ERROR ? "!" : "";
  u8g2.setFont(u8g2_font_6x12_t_symbols);
  u8g2.drawUTF8(40, 9, st);
  if (sleepAt) { u8g2.setFont(u8g2_font_4x6_tf); u8g2.drawStr(52, 7, "Zz"); }
  if (updAvail.length()) { u8g2.setFont(u8g2_font_4x6_tf); u8g2.drawStr(62, 7, "UPD"); }
  u8g2.setFont(u8g2_font_6x10_tf);
  char v[8]; snprintf(v, sizeof(v), "%d", volume);
  u8g2.drawStr(102 - u8g2.getStrWidth(v), 8, v);
  drawWifiIcon(116, 9);

  // Sendername groß, zentriert
  u8g2.setFont(u8g2_font_helvB10_tf);
  const char *nm = shown < NUM_STATIONS ? stations[shown].name.c_str() : "-";
  int w = u8g2.getUTF8Width(nm);
  if (w > 128) { u8g2.setFont(u8g2_font_7x13B_tf); w = u8g2.getUTF8Width(nm); }
  u8g2.drawUTF8(max(0, (128 - w) / 2), 26, nm);

  // Zeile 2: Titel (Lauftext) bzw. Status
  u8g2.setFont(u8g2_font_6x10_tf);
  const char *line = titleCopy;
  if (pendingStation >= 0)               line = "";
  else if (playState == PS_CONNECTING)   line = "Verbinde ...";
  else if (playState == PS_ERROR)        line = WiFi.status() == WL_CONNECTED ? "Sender nicht erreichbar" : "Kein WLAN";
  else if (playState == PS_STOPPED)      line = "Gestoppt";
  int tw = u8g2.getUTF8Width(line);
  u8g2.setClipWindow(0, 30, 127, 41);
  if (tw <= 128) u8g2.drawUTF8((128 - tw) / 2, 39, line);
  else {
    u8g2.drawUTF8(-scrollX, 39, line);
    u8g2.drawUTF8(-scrollX + tw + 24, 39, line);
  }
  u8g2.setMaxClipWindow();

  // Lautstärke-Overlay oder Skala
  if (millis() < volShownUntil) {
    u8g2.drawFrame(6, 47, 116, 10);
    u8g2.drawBox(8, 49, 112 * volume / VOL_MAX, 6);
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(6, 63, "Lautst\xC3\xA4rke");
  } else drawDial(shown);
}

static void drawList(const char *title, int n, const char *(*item)(int), int mark) {
  drawHeader(title);
  const int rows = 4;
  if (listSel < listTop) listTop = listSel;
  if (listSel >= listTop + rows) listTop = listSel - rows + 1;
  u8g2.setFont(u8g2_font_6x10_tf);
  for (int r = 0; r < rows && listTop + r < n; r++) {
    int i = listTop + r, y = 23 + r * 12;
    if (i == listSel) { u8g2.drawBox(0, y - 9, 122, 12); u8g2.setDrawColor(0); }
    u8g2.drawUTF8(3, y, i == mark ? ">" : " ");
    u8g2.drawUTF8(10, y, item(i));
    u8g2.setDrawColor(1);
  }
  if (n > rows) {                                    // Scrollbalken
    int h = 52 * rows / n, y = 12 + (52 - h) * listTop / max(1, n - rows);
    u8g2.drawVLine(126, 12, 52);
    u8g2.drawBox(125, y, 3, h);
  }
}

static const char *stationItem(int i) { return stations[i].name.c_str(); }
static const char *menuItem(int i)    { return MENU_ITEMS[i]; }
static String netBuf;
static const char *netItem(int i) {
  if (i == numNets) return "[Neu suchen]";
  netBuf = WiFi.SSID(i);
  netBuf += WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "" : " *";
  return netBuf.c_str();
}
static char sleepBuf[16];
static const char *sleepItem(int i) {
  if (SLEEP_OPTS[i] == 0) return "Aus";
  snprintf(sleepBuf, sizeof(sleepBuf), "%d Minuten", SLEEP_OPTS[i]);
  return sleepBuf;
}

static void drawPassword() {
  drawHeader("Passwort");
  u8g2.setFont(u8g2_font_5x7_tf);
  String s = ssidSel; if (s.length() > 25) s = s.substring(0, 25);
  u8g2.drawStr(0, 20, s.c_str());
  // Eingabefeld (Ende sichtbar halten)
  u8g2.drawFrame(0, 23, 128, 12);
  u8g2.setFont(u8g2_font_6x10_tf);
  String p = passBuf; if (p.length() > 19) p = String("\xC2\xAB") + p.substring(p.length() - 18);
  u8g2.drawUTF8(2, 32, p.c_str());
  int cx = 2 + u8g2.getUTF8Width(p.c_str());
  if ((millis() / 400) & 1) u8g2.drawVLine(cx + 1, 25, 8);
  // Zeichen-Karussell
  for (int d = -4; d <= 4; d++) {
    int i = (charIdx + d + CHARSET_LEN) % CHARSET_LEN;
    char c[2] = { CHARSET[i], 0 };
    int x = 60 + d * 13;
    if (d == 0) { u8g2.drawBox(x - 3, 37, 13, 13); u8g2.setDrawColor(0); }
    u8g2.drawStr(x, 47, c[0] == ' ' ? "_" : c);
    u8g2.setDrawColor(1);
  }
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.drawStr(0, 63, "#:+ *:Del  #lang:Los *lang:X");
}

static void drawInfo() {
  drawHeader("Info");
  u8g2.setFont(u8g2_font_5x7_tf);
  char b[48];
  snprintf(b, sizeof(b), "WLAN: %s", WiFi.SSID().c_str());                 u8g2.drawStr(0, 20, b);
  snprintf(b, sizeof(b), "Web:  %s", WiFi.localIP().toString().c_str());   u8g2.drawStr(0, 29, b);
  u8g2.drawStr(0, 38, "      " MDNS_NAME ".local");
  snprintf(b, sizeof(b), "Login admin / %s", adminIsCustom ? "(eigenes PW)" : adminPass.c_str());
  u8g2.drawStr(0, 47, b);
  snprintf(b, sizeof(b), "%d dBm  v" FW_VERSION, WiFi.RSSI());             u8g2.drawStr(0, 56, b);
}

static void drawUpdate() {
  drawHeader("Online-Update");
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(0, 21, "Installiert: v" FW_VERSION);
  char b[40];
  if (updAvail.length()) {
    snprintf(b, sizeof(b), "Neu: v%s", updAvail.c_str());
    u8g2.setFont(u8g2_font_6x10_tf);
    u8g2.drawStr(0, 33, b);
    u8g2.setFont(u8g2_font_5x7_tf);
  } else if (!updUrl.length()) {
    u8g2.drawStr(0, 31, "Keine Adresse.");
    u8g2.drawStr(0, 40, "Im Web eintragen.");
  } else {
    String m = updMsg.length() ? updMsg : String("Noch nicht geprueft");
    if (m.length() > 25) m = m.substring(0, 25);
    u8g2.drawUTF8(0, 32, m.c_str());
  }
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.drawStr(0, 54, updAvail.length() ? "#: pruefen   # lang: installieren"
                                        : "#: jetzt pruefen");
  u8g2.drawStr(0, 63, "*: zurueck");
}

static void drawPortal() {
  drawHeader("WLAN per Handy");
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(0, 21, "1. Handy verbinden mit:");
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(6, 32, AP_SSID);
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(0, 43, "2. Seite oeffnet sich, sonst");
  u8g2.drawStr(6, 52, "http://192.168.4.1");
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.drawStr(0, 63, "#: per Tasten    *: zurueck");
}

static void drawContrast() {
  drawHeader("Helligkeit");
  u8g2.drawFrame(6, 28, 116, 12);
  u8g2.drawBox(8, 30, 112 * contrast / 255, 8);
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.drawStr(0, 63, "^ v einstellen    # / *: fertig");
}

static void message(const char *l1, const char *l2 = "") {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x13B_tf);
  u8g2.drawUTF8((128 - u8g2.getUTF8Width(l1)) / 2, 28, l1);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawUTF8(max(0, (128 - u8g2.getUTF8Width(l2)) / 2), 46, l2);
  u8g2.sendBuffer();
}

static void render() {
  if (standby) return;
  u8g2.clearBuffer();
  switch (screen) {
    case SCR_RADIO:     drawRadio(); break;
    case SCR_MENU:      drawList("Men\xC3\xBC", MENU_N, menuItem, -1); break;
    case SCR_STATIONS:  drawList("Sender", NUM_STATIONS, stationItem, curStation); break;
    case SCR_WIFI_SCAN: drawList("WLAN w\xC3\xA4hlen", numNets + 1, netItem, -1); break;
    case SCR_WIFI_PASS: drawPassword(); break;
    case SCR_CONTRAST:  drawContrast(); break;
    case SCR_SLEEP:     drawList("Schlaf-Timer", 5, sleepItem, -1); break;
    case SCR_INFO:      drawInfo(); break;
    case SCR_PORTAL:    drawPortal(); break;
    case SCR_UPDATE:    drawUpdate(); break;
  }
  u8g2.sendBuffer();
}

// ===========================================================================
//                              LOGIK / AKTIONEN
// ===========================================================================
static void scheduleSave() { saveAt = millis() + SAVE_DELAY_MS; }

static void saveSettings() {
  prefs.putInt("station", curStation);
  prefs.putInt("volume", volume);
  prefs.putInt("contrast", contrast);
}

static void playStation(int i) {
  if (NUM_STATIONS == 0) return;
  curStation = (i + NUM_STATIONS) % NUM_STATIONS;
  pendingStation = -1;
  titleCopy[0] = 0;
  wantPlay = true;
  audioSend(CMD_PLAY, curStation);
  scheduleSave();
}

static void setVolume(int v) {
  volume = constrain(v, 0, VOL_MAX);
  audioSend(CMD_VOL, volume);
  volShownUntil = millis() + 1500;
  scheduleSave();
}

static void enterStandby(bool on) {
  standby = on;
  if (on) {
    audioSend(CMD_STOP);
    wantPlay = false;
    sleepAt = 0;
    message("Gute Nacht", "");
    delay(700);
    u8g2.setPowerSave(1);
  } else {
    u8g2.setPowerSave(0);
    screen = SCR_RADIO;
    playStation(curStation);
  }
  dirty = true;
}

static void startWifiScan() {
  message("Suche WLAN ...", "");
  WiFi.scanDelete();
  numNets = WiFi.scanNetworks();
  if (numNets < 0) numNets = 0;
  listSel = 0; listTop = 0;
  screen = SCR_WIFI_SCAN;
}

static bool connectWifi(const String &ssid, const String &pass, bool showMsg) {
  if (ssid.isEmpty()) return false;
  if (showMsg) message("Verbinde mit", ssid.c_str());
  WiFi.disconnect();
  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_TIMEOUT_MS) delay(100);
  return WiFi.status() == WL_CONNECTED;
}

static void openWifiSetup() {
  audioSend(CMD_STOP);
  wantPlay = false;          // Scan & Streaming zusammen sind zu viel
  startWifiScan();
}

// ===========================================================================
//                     SENDERLISTE IM FLASH (LittleFS)
// ===========================================================================
// Format /stations.txt: eine Zeile pro Sender, "Name<TAB>URL"
static bool parseStations(const String &txt, std::vector<StationEntry> &out, String &err) {
  out.clear();
  int start = 0;
  while (start < (int)txt.length()) {
    int end = txt.indexOf('\n', start);
    if (end < 0) end = txt.length();
    String line = txt.substring(start, end);
    start = end + 1;
    line.replace("\r", "");
    int tab = line.indexOf('\t');
    if (tab < 0) {
      line.trim();
      if (line.length()) { err = "Format falsch: " + line; return false; }
      continue;
    }
    StationEntry e;
    e.name = line.substring(0, tab);
    e.url  = line.substring(tab + 1);
    e.name.trim(); e.url.trim();
    if (!e.name.length()) e.name = "Sender " + String((int)out.size() + 1);
    if (e.name.length() > 40) e.name = e.name.substring(0, 40);
    if (!e.url.startsWith("http://")) { err = e.name + ": URL muss mit http:// beginnen"; return false; }
    if (e.url.length() > 250)        { err = e.name + ": URL zu lang"; return false; }
    if ((int)out.size() >= MAX_STATIONS) { err = "Maximal " + String(MAX_STATIONS) + " Sender"; return false; }
    out.push_back(e);
  }
  if (out.empty()) { err = "Mindestens ein Sender ist n\xC3\xB6tig"; return false; }
  return true;
}

static String stationsToText() {
  String t;
  for (auto &e : stations) { t += e.name; t += '\t'; t += e.url; t += '\n'; }
  return t;
}

static bool saveStations() {
  File f = LittleFS.open("/stations.txt", "w");
  if (!f) return false;
  f.print(stationsToText());
  f.close();
  return true;
}

static void loadStations() {
  std::vector<StationEntry> v;
  String err;
  bool fromFile = false;
  if (LittleFS.exists("/stations.txt")) {
    File f = LittleFS.open("/stations.txt", "r");
    String t = f.readString();
    f.close();
    if (parseStations(t, v, err)) fromFile = true;
    else { Serial.printf("[Sender] Datei fehlerhaft: %s\n", err.c_str()); v.clear(); }
  }
  if (v.empty())
    for (int i = 0; i < NUM_DEFAULT_STATIONS; i++)
      v.push_back({ String(DEFAULT_STATIONS[i].name), String(DEFAULT_STATIONS[i].url) });
  xSemaphoreTake(stMutex, portMAX_DELAY);
  stations.swap(v);
  xSemaphoreGive(stMutex);
  if (!fromFile) saveStations();
  Serial.printf("[Sender] %d Sender geladen\n", NUM_STATIONS);
}

// ===========================================================================
//                     ADMIN-PASSWORT / HILFSFUNKTIONEN
// ===========================================================================
static void initAdminPass() {
  adminPass     = prefs.getString("admin", "");
  adminIsCustom = prefs.getBool("adminSet", false);
  if (adminPass.length() < 6) {                 // erster Start: Zufallspasswort
    const char cs[] = "abcdefghkmnpqrstuvwxyz23456789";
    adminPass = "";
    for (int i = 0; i < 8; i++) adminPass += cs[esp_random() % (sizeof(cs) - 1)];
    prefs.putString("admin", adminPass);
    prefs.putBool("adminSet", false);
    adminIsCustom = false;
  }
}

static String jsonEsc(const String &in) {
  String o;
  o.reserve(in.length() + 8);
  for (size_t i = 0; i < in.length(); i++) {
    char c = in[i];
    if (c == '"' || c == '\\') { o += '\\'; o += c; }
    else if ((uint8_t)c < 0x20) o += ' ';
    else o += c;
  }
  return o;
}

// ===========================================================================
//            UPDATE AUS DER ARDUINO-IDE ÜBER WLAN (ArduinoOTA)
// ===========================================================================
static void otaProgressScreen(const char *l1, int pct) {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x13B_tf);
  u8g2.drawStr((128 - u8g2.getStrWidth(l1)) / 2, 22, l1);
  u8g2.drawFrame(8, 32, 112, 12);
  u8g2.drawBox(10, 34, 108 * constrain(pct, 0, 100) / 100, 8);
  char b[8];
  snprintf(b, sizeof(b), "%d %%", pct);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr((128 - u8g2.getStrWidth(b)) / 2, 58, b);
  u8g2.sendBuffer();
}

static void startArduinoOta() {
  if (arduinoOtaOn || WiFi.status() != WL_CONNECTED) return;
  ArduinoOTA.setHostname(MDNS_NAME);
  ArduinoOTA.setPort(OTA_PORT);
  ArduinoOTA.setPassword(adminPass.c_str());     // gleiches Passwort wie die Web-Oberfläche
  ArduinoOTA.setMdnsEnabled(false);              // mDNS übernimmt startMdns()
  ArduinoOTA.onStart([]() {
    otaRunning = true;
    audioSend(CMD_STOP);
    wantPlay = false;
    if (standby) { standby = false; u8g2.setPowerSave(0); }
    Serial.println("[OTA] Update aus der Arduino-IDE startet");
    otaProgressScreen("WLAN-Update", 0);
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    static int last = -1;
    int pct = total ? (int)((uint64_t)done * 100 / total) : 0;
    if (pct / 5 != last / 5) { last = pct; otaProgressScreen("WLAN-Update", pct); }
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("[OTA] fertig, Neustart");
    otaProgressScreen("Update fertig", 100);
  });
  ArduinoOTA.onError([](ota_error_t err) {
    const char *msg = err == OTA_AUTH_ERROR    ? "Passwort falsch" :
                      err == OTA_BEGIN_ERROR   ? "Partition zu klein?" :
                      err == OTA_CONNECT_ERROR ? "Keine Verbindung" :
                      err == OTA_RECEIVE_ERROR ? "Empfangsfehler" : "Abschluss-Fehler";
    Serial.printf("[OTA] Fehler: %s\n", msg);
    message("Update-Fehler", msg);
    delay(2500);
    otaRunning = false;
    dirty = true;
  });
  ArduinoOTA.begin();
  arduinoOtaOn = true;
  Serial.printf("[OTA] bereit: Netzwerk-Port \"%s\" in der Arduino-IDE\n", MDNS_NAME);
}

static void startMdns() {
  if (mdnsStarted || WiFi.status() != WL_CONNECTED) return;
  if (MDNS.begin(MDNS_NAME)) {
    MDNS.addService("http", "tcp", 80);
    MDNS.enableArduino(OTA_PORT, true);          // zeigt das Radio als Netzwerk-Port in der Arduino-IDE
    mdnsStarted = true;
    Serial.println("[Web] http://" MDNS_NAME ".local");
  }
  startArduinoOta();
}

// ===========================================================================
//                     EINRICHTUNG PER HANDY (Hotspot)
// ===========================================================================
static void buildNetsJson() {
  int n = WiFi.scanNetworks();
  String j = "[";
  int cnt = 0;
  for (int i = 0; i < n && cnt < 25; i++) {
    String ss = WiFi.SSID(i);
    if (!ss.length()) continue;
    bool dup = false;                              // doppelte SSIDs ausblenden
    for (int k = 0; k < i; k++) if (WiFi.SSID(k) == ss) { dup = true; break; }
    if (dup) continue;
    if (cnt++) j += ',';
    j += "{\"s\":\"" + jsonEsc(ss) + "\",\"r\":" + String(WiFi.RSSI(i)) +
         ",\"e\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "0" : "1") + "}";
  }
  j += "]";
  WiFi.scanDelete();
  portalNetsJson = j;
}

static void startPortal() {
  audioSend(CMD_STOP);
  wantPlay = false;
  message("Starte Hotspot", AP_SSID);
  WiFi.disconnect();
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID);
  delay(300);
  dns.start(53, "*", WiFi.softAPIP());
  portalActive = true;
  portalSince  = millis();
  buildNetsJson();
  Serial.printf("[Setup] Hotspot %s aktiv, http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
  screen = SCR_PORTAL;
  dirty = true;
}

static void stopPortal() {
  if (!portalActive) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  portalActive = false;
}

// ===========================================================================
//                              WEB-SERVER
// ===========================================================================
static const char *TXT = "text/plain; charset=utf-8";

static bool checkAuth() {
  if (portalActive) {                              // im Setup nur die Setup-Seite
    server.sendHeader("Location", "/", true);
    server.send(302, TXT, "");
    return false;
  }
  if (!server.authenticate(ADMIN_USER, adminPass.c_str())) {
    server.requestAuthentication(BASIC_AUTH, "RetroRadio", "Login erforderlich");
    return false;
  }
  return true;
}

static void handleRoot() {
  if (portalActive) {
    String h = SETUP_HTML;
    h.replace("%NEEDADMIN%", adminIsCustom ? "false" : "true");
    server.send(200, "text/html; charset=utf-8", h);
    return;
  }
  if (!checkAuth()) return;
  server.send_P(200, "text/html; charset=utf-8", MAIN_HTML);
}

static void handleCss() {
  server.sendHeader("Cache-Control", "max-age=86400");
  server.send_P(200, "text/css", STYLE_CSS);
}

static void handleScan() {
  if (!portalActive) { server.send(404, TXT, ""); return; }
  if (server.hasArg("refresh")) buildNetsJson();
  server.send(200, "application/json", portalNetsJson);
}

static void handleSave() {
  if (!portalActive) { server.send(404, TXT, ""); return; }
  String ssid = server.arg("ssid"), pass = server.arg("pass"), adm = server.arg("admin");
  ssid.trim();
  if (!ssid.length()) { server.send(400, TXT, "SSID fehlt"); return; }
  if ((adm.length() || !adminIsCustom) && adm.length() < 6) {
    server.send(400, TXT, "Admin-Passwort: mindestens 6 Zeichen");
    return;
  }
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  if (adm.length()) {
    adminPass = adm;
    prefs.putString("admin", adm);
    prefs.putBool("adminSet", true);
    adminIsCustom = true;
  }
  server.send_P(200, "text/html; charset=utf-8", SAVED_HTML);
  message("Gespeichert", "Neustart ...");
  restartAt = millis() + 2500;
}

static void handleStatus() {
  if (!checkAuth()) return;
  xSemaphoreTake(titleMutex, portMAX_DELAY);
  String t = streamTitle;
  xSemaphoreGive(titleMutex);
  int idx = curStation;
  String nm = idx < NUM_STATIONS ? stations[idx].name : String("");
  String j = "{\"idx\":" + String(idx);
  j += ",\"name\":\""  + jsonEsc(nm) + "\"";
  j += ",\"title\":\"" + jsonEsc(t) + "\"";
  j += ",\"state\":"   + String((int)playState);
  j += ",\"play\":"    + String(wantPlay ? "true" : "false");
  j += ",\"standby\":" + String(standby ? "true" : "false");
  j += ",\"vol\":"     + String(volume);
  j += ",\"bright\":"  + String(contrast);
  j += ",\"sleep\":"   + String(SLEEP_OPTS[sleepSel]);
  j += ",\"ssid\":\""  + jsonEsc(WiFi.SSID()) + "\"";
  j += ",\"rssi\":"    + String(WiFi.RSSI());
  j += ",\"ip\":\""    + WiFi.localIP().toString() + "\"";
  j += ",\"heap\":"    + String(ESP.getFreeHeap());
  j += ",\"upd\":\""    + jsonEsc(updAvail) + "\"";
  j += ",\"ver\":\"" FW_VERSION "\"}";
  server.send(200, "application/json", j);
}

static void wakeIfStandby() {
  if (!standby) return;
  standby = false;
  u8g2.setPowerSave(0);
  screen = SCR_RADIO;
}

static void handleCmd() {
  if (!checkAuth()) return;
  String c = server.arg("c");
  if (c == "play") {
    wakeIfStandby();
    playStation(server.hasArg("i") ? server.arg("i").toInt() : curStation);
  } else if (c == "stop") {
    audioSend(CMD_STOP);
    wantPlay = false;
  } else if (c == "next" || c == "prev") {
    wakeIfStandby();
    playStation(curStation + (c == "next" ? 1 : -1));
  } else if (c == "vol") {
    setVolume(server.arg("v").toInt());
  } else if (c == "standby") {
    bool on = server.arg("on").toInt() != 0;
    if (on != standby) enterStandby(on);
  } else if (c == "bright") {
    contrast = constrain(server.arg("v").toInt(), 0, 255);
    u8g2.setContrast(contrast);
    scheduleSave();
  } else if (c == "sleep") {
    int m = server.arg("m").toInt();
    sleepSel = 0;
    for (int i = 0; i < 5; i++) if (SLEEP_OPTS[i] == m) sleepSel = i;
    sleepAt = SLEEP_OPTS[sleepSel] ? millis() + SLEEP_OPTS[sleepSel] * 60000UL : 0;
  } else {
    server.send(400, TXT, "Unbekannter Befehl");
    return;
  }
  dirty = true;
  server.send(200, TXT, "OK");
}

static void handleStationsGet() {
  if (!checkAuth()) return;
  server.send(200, TXT, stationsToText());
}

static void handleStationsPost() {
  if (!checkAuth()) return;
  std::vector<StationEntry> v;
  String err;
  if (!parseStations(server.arg("plain"), v, err)) { server.send(400, TXT, err); return; }
  String oldUrl = curStation < NUM_STATIONS ? stations[curStation].url : String("");
  xSemaphoreTake(stMutex, portMAX_DELAY);
  stations.swap(v);
  xSemaphoreGive(stMutex);
  bool ok = saveStations();
  pendingStation = -1;
  if (screen == SCR_STATIONS) { screen = SCR_MENU; listSel = menuSel; }
  if (curStation >= NUM_STATIONS) curStation = 0;
  if (wantPlay && stations[curStation].url != oldUrl) playStation(curStation);
  scheduleSave();
  dirty = true;
  server.send(ok ? 200 : 500, TXT, ok ? "Gespeichert: " + String(NUM_STATIONS) + " Sender"
                                      : String("Fehler beim Speichern im Flash"));
}

static void handleWifiPost() {
  if (!checkAuth()) return;
  String ssid = server.arg("ssid");
  ssid.trim();
  if (!ssid.length()) { server.send(400, TXT, "SSID fehlt"); return; }
  prefs.putString("ssid", ssid);
  prefs.putString("pass", server.arg("pass"));
  server.send(200, TXT, "Gespeichert. Das Radio startet neu und verbindet sich mit " + ssid + ".");
  restartAt = millis() + 2000;
}

static void handleAdminPost() {
  if (!checkAuth()) return;
  String p = server.arg("pass");
  if (p.length() < 6) { server.send(400, TXT, "Mindestens 6 Zeichen"); return; }
  adminPass = p;
  prefs.putString("admin", p);
  prefs.putBool("adminSet", true);
  ArduinoOTA.setPassword(adminPass.c_str());     // gilt auch für Updates aus der IDE
  adminIsCustom = true;
  server.send(200, TXT, "Passwort ge\xC3\xA4ndert. Beim n\xC3\xA4" "chsten Klick bitte neu anmelden.");
}

static void handleRestart() {
  if (!checkAuth()) return;
  server.send(200, TXT, "Radio startet neu ...");
  restartAt = millis() + 1500;
}

// Firmware-Update: Upload der .bin-Datei
static void handleUpdateUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    otaAuthOk = !portalActive && server.authenticate(ADMIN_USER, adminPass.c_str());
    if (!otaAuthOk) return;
    otaRunning = true;
    audioSend(CMD_STOP);
    wantPlay = false;
    message("Firmware-Update", "bitte warten ...");
    Serial.printf("[OTA] Start: %s\n", up.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (otaAuthOk && Update.write(up.buf, up.currentSize) != up.currentSize) Update.printError(Serial);
  } else if (up.status == UPLOAD_FILE_END) {
    if (otaAuthOk) {
      if (Update.end(true)) Serial.printf("[OTA] fertig, %u Bytes\n", up.totalSize);
      else Update.printError(Serial);
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (otaAuthOk) Update.abort();
    otaRunning = false;
  }
}

static void handleUpdateDone() {
  if (!otaAuthOk) {
    server.requestAuthentication(BASIC_AUTH, "RetroRadio", "Login erforderlich");
    return;
  }
  bool ok = !Update.hasError() && Update.isFinished();
  server.send(ok ? 200 : 500, TXT, ok ? "Update erfolgreich. Das Radio startet neu."
                                      : "Update fehlgeschlagen. Richtige .bin-Datei?");
  otaRunning = false;
  if (ok) { message("Update fertig", "Neustart ..."); restartAt = millis() + 1500; }
  else    { dirty = true; }
}

static void handleNotFound() {
  if (portalActive) {                              // Captive Portal: alles auf die Setup-Seite
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, TXT, "");
    return;
  }
  server.send(404, TXT, "Nicht gefunden");
}

// ===========================================================================
//                     ONLINE-UPDATE (Manifest + Firmware aus dem Netz)
// ===========================================================================
// Manifest (JSON), z. B. als Asset in einem GitHub-Release:
//   {"version":"1.4","url":"https://…/RetroRadio.bin","size":123456,
//    "sha256":"<64 hex>","sig":"<Base64, ECDSA-P256 über SHA-256>","notes":"…"}
// Erzeugt wird es mit tools/release.py. Die Transportverschlüsselung (HTTPS)
// prüft kein Zertifikat; die Echtheit sichern SHA-256 und – wenn ein Schlüssel
// in update_key.h steht – die Signatur.

// Versionen vergleichen ("1.10" > "1.9")
static int verCmp(const String &a, const String &b) {
  int i = 0, j = 0;
  while (i < (int)a.length() || j < (int)b.length()) {
    while (i < (int)a.length() && !isdigit((unsigned char)a[i])) i++;   // "v", "." überspringen
    while (j < (int)b.length() && !isdigit((unsigned char)b[j])) j++;
    long x = 0, y = 0;
    while (i < (int)a.length() && isdigit((unsigned char)a[i])) x = x * 10 + (a[i++] - '0');
    while (j < (int)b.length() && isdigit((unsigned char)b[j])) y = y * 10 + (b[j++] - '0');
    if (x != y) return x < y ? -1 : 1;
  }
  return 0;
}

// Einfacher JSON-Leser für flache Objekte
static String jsonStr(const String &j, const char *key) {
  String k = String("\"") + key + "\"";
  int p = j.indexOf(k);
  if (p < 0) return "";
  p = j.indexOf(':', p + k.length());
  if (p < 0) return "";
  p++;
  while (p < (int)j.length() && (j[p] == ' ' || j[p] == '\n' || j[p] == '\r' || j[p] == '\t')) p++;
  String out;
  if (p < (int)j.length() && j[p] == '"') {
    for (p++; p < (int)j.length() && j[p] != '"'; p++) {
      if (j[p] == '\\' && p + 1 < (int)j.length()) {
        char c = j[++p];
        out += c == 'n' ? '\n' : c == 't' ? ' ' : c;
      } else out += j[p];
    }
  } else {
    while (p < (int)j.length() && j[p] != ',' && j[p] != '}' && j[p] != ' ') out += j[p++];
  }
  return out;
}

static bool httpBegin(HTTPClient &http, std::unique_ptr<WiFiClient> &plain,
                      std::unique_ptr<WiFiClientSecure> &secure, const String &url) {
  bool ok;
  if (url.startsWith("https://")) {
    secure.reset(new WiFiClientSecure());
    secure->setInsecure();                    // Echtheit: SHA-256 + Signatur
    ok = http.begin(*secure, url);
  } else {
    plain.reset(new WiFiClient());
    ok = http.begin(*plain, url);
  }
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);   // GitHub leitet um
  http.setTimeout(15000);
  http.setUserAgent("RetroRadio/" FW_VERSION);
  return ok;
}

static bool checkForUpdate() {
  updMsg = "";
  if (!updUrl.length()) { updMsg = "Keine Update-Adresse eingetragen"; return false; }
  if (WiFi.status() != WL_CONNECTED) { updMsg = "Kein WLAN"; return false; }
  HTTPClient http;
  std::unique_ptr<WiFiClient> pc;
  std::unique_ptr<WiFiClientSecure> sc;
  if (!httpBegin(http, pc, sc, updUrl)) { updMsg = "Adresse ung\xC3\xBCltig"; return false; }
  int code = http.GET();
  if (code != 200) {
    updMsg = code < 0 ? "Server nicht erreichbar" : "Manifest: HTTP " + String(code);
    http.end();
    return false;
  }
  String j = http.getString();
  http.end();
  String v = jsonStr(j, "version"), u = jsonStr(j, "url");
  if (!v.length() || !u.length()) { updMsg = "Manifest unvollst\xC3\xA4ndig"; return false; }
  updBinUrl = u;
  updSha    = jsonStr(j, "sha256");
  updSig    = jsonStr(j, "sig");
  updNotes  = jsonStr(j, "notes");
  updSha.toLowerCase();
  if (verCmp(v, FW_VERSION) > 0) { updAvail = v; updMsg = "Version " + v + " verf\xC3\xBCgbar"; }
  else                           { updAvail = ""; updMsg = "Aktuell (v" FW_VERSION ")"; }
  Serial.printf("[Update] %s\n", updMsg.c_str());
  dirty = true;
  return true;
}

// Ziel für HTTPClient::writeToStream: schreibt in den Flash und rechnet SHA-256 mit
class UpdateSink : public Stream {
 public:
  mbedtls_sha256_context sha;
  size_t total = 0, done = 0;
  bool   failed = false;
  int    lastPct = -1;
  UpdateSink()  { mbedtls_sha256_init(&sha); mbedtls_sha256_starts(&sha, 0); }
  ~UpdateSink() { mbedtls_sha256_free(&sha); }
  size_t write(const uint8_t *b, size_t n) override {
    if (failed) return 0;
    mbedtls_sha256_update(&sha, b, n);
    if (Update.write((uint8_t *)b, n) != n) { failed = true; return 0; }
    done += n;
    int pct = total ? (int)(done * 100 / total) : -1;
    if (pct >= 0 && pct / 5 != lastPct / 5) {
      lastPct = pct;
      char t[16]; snprintf(t, sizeof(t), "%d %%", pct);
      message("Lade Update ...", t);
    }
    return n;
  }
  size_t write(uint8_t c) override { return write(&c, 1); }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() {}
};

static void updateFailed(const String &why) {
  updMsg = "Fehler: " + why;
  Serial.printf("[Update] %s\n", updMsg.c_str());
  otaRunning = false;
  message("Update fehlgeschlagen", why.c_str());
  delay(2500);
  dirty = true;
  if (standby) u8g2.setPowerSave(1);
  else if (updWasPlaying) { screen = SCR_RADIO; playStation(curStation); }
}

static void installUpdate() {
  if (!updAvail.length() || !updBinUrl.length()) { updMsg = "Kein Update verf\xC3\xBCgbar"; return; }
  if (updSha.length() != 64) { updateFailed("Manifest ohne SHA-256"); return; }
  bool needSig = strlen(UPDATE_PUBKEY) > 0;
  uint8_t sig[160];
  size_t  sigLen = 0;
  if (needSig && (mbedtls_base64_decode(sig, sizeof(sig), &sigLen,
                                        (const uint8_t *)updSig.c_str(), updSig.length()) != 0 || !sigLen)) {
    updateFailed("Signatur fehlt");
    return;
  }

  // Radio anhalten, damit Speicher und Rechenzeit frei sind
  updWasPlaying = wantPlay && !standby;
  audioSend(CMD_STOP);
  wantPlay   = false;
  otaRunning = true;
  if (standby) { u8g2.setPowerSave(0); }
  message("Online-Update", ("v" + updAvail).c_str());
  delay(600);
  Serial.printf("[Update] Lade %s (Heap %u)\n", updBinUrl.c_str(), ESP.getFreeHeap());

  HTTPClient http;
  std::unique_ptr<WiFiClient> pc;
  std::unique_ptr<WiFiClientSecure> sc;
  if (!httpBegin(http, pc, sc, updBinUrl)) { updateFailed("Adresse ung\xC3\xBCltig"); return; }
  int code = http.GET();
  if (code != 200) { http.end(); updateFailed(code < 0 ? String("nicht erreichbar") : "HTTP " + String(code)); return; }
  int len = http.getSize();
  if (!Update.begin(len > 0 ? (size_t)len : UPDATE_SIZE_UNKNOWN)) {
    http.end(); updateFailed("zu gro\xC3\x9F / Partition?"); return;
  }
  UpdateSink sink;
  sink.total = len > 0 ? len : 0;
  int written = http.writeToStream(&sink);
  http.end();
  if (written <= 0 || sink.failed || (len > 0 && (int)sink.done != len)) {
    Update.abort(); updateFailed("Download abgebrochen"); return;
  }

  // Prüfsumme
  uint8_t hash[32];
  mbedtls_sha256_finish(&sink.sha, hash);
  char hex[65];
  for (int i = 0; i < 32; i++) sprintf(hex + i * 2, "%02x", hash[i]);
  if (updSha != hex) { Update.abort(); updateFailed("Pr\xC3\xBC" "fsumme falsch"); return; }

  // Signatur (ECDSA P-256 über den SHA-256 der Firmware)
  if (needSig) {
    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    int r = mbedtls_pk_parse_public_key(&pk, (const unsigned char *)UPDATE_PUBKEY, strlen(UPDATE_PUBKEY) + 1);
    if (r == 0) r = mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, hash, sizeof(hash), sig, sigLen);
    mbedtls_pk_free(&pk);
    if (r != 0) { Update.abort(); updateFailed("Signatur ung\xC3\xBCltig"); return; }
  }

  if (!Update.end(true)) { updateFailed("Flash-Fehler"); return; }
  Serial.println("[Update] erfolgreich, Neustart");
  prefs.putBool("bootSb", !updWasPlaying);         // nach dem Neustart wieder still, wenn vorher still
  message("Update fertig", ("v" + updAvail + " - Neustart").c_str());
  delay(1500);
  ESP.restart();
}

static void loadUpdateSettings() {
  updUrl  = prefs.getString("updUrl", UPDATE_URL_DEFAULT);
  updAuto = prefs.getBool("updAuto", false);
  updNextCheck = millis() + 60000;                 // erste Prüfung 1 min nach dem Start
}

// Aufruf aus loop()
static void updateTick(uint32_t now) {
  if (portalActive || otaRunning) return;
  bool due = updUrl.length() && WiFi.status() == WL_CONNECTED && (int32_t)(now - updNextCheck) >= 0;
  if (updCheckReq || due) {
    updCheckReq  = false;
    updNextCheck = now + UPD_CHECK_MS;
    checkForUpdate();
  }
  // Automatisch installieren, aber nur wenn gerade keine Musik läuft
  if (updAuto && updAvail.length() && !updAutoTried && (standby || !wantPlay)) {
    updAutoTried = true;
    updInstallReq = true;
  }
  if (updInstallReq) {
    updInstallReq = false;
    installUpdate();
  }
}

static void handleUpdateGet() {
  if (!checkAuth()) return;
  String j = "{\"cur\":\"" FW_VERSION "\"";
  j += ",\"avail\":\"" + jsonEsc(updAvail) + "\"";
  j += ",\"notes\":\"" + jsonEsc(updNotes) + "\"";
  j += ",\"url\":\""   + jsonEsc(updUrl) + "\"";
  j += ",\"auto\":"    + String(updAuto ? "true" : "false");
  j += ",\"signed\":"  + String(strlen(UPDATE_PUBKEY) ? "true" : "false");
  j += ",\"msg\":\""   + jsonEsc(updMsg) + "\"}";
  server.send(200, "application/json", j);
}

static void handleUpdatePost() {
  if (!checkAuth()) return;
  String a = server.arg("action");
  if (a == "save") {
    String u = server.arg("url");
    u.trim();
    if (u.length() && !u.startsWith("http://") && !u.startsWith("https://")) {
      server.send(400, TXT, "Adresse muss mit http:// oder https:// beginnen");
      return;
    }
    updUrl  = u;
    updAuto = server.arg("auto") == "1";
    prefs.putString("updUrl", updUrl);
    prefs.putBool("updAuto", updAuto);
    updAvail = ""; updMsg = ""; updAutoTried = false;
    server.send(200, TXT, "Gespeichert");
  } else if (a == "check") {
    checkForUpdate();
    updAutoTried = false;
    server.send(200, TXT, updMsg);
  } else if (a == "install") {
    if (!updAvail.length()) { server.send(400, TXT, "Kein Update verf\xC3\xBCgbar"); return; }
    server.send(200, TXT, "Update auf v" + updAvail + " wird installiert. Das Radio startet danach neu (ca. 1 Minute).");
    updInstallReq = true;
  } else {
    server.send(400, TXT, "Unbekannte Aktion");
  }
}

static void setupWeb() {
  server.on("/",             HTTP_GET,  handleRoot);
  server.on("/s.css",        HTTP_GET,  handleCss);
  server.on("/scan",         HTTP_GET,  handleScan);
  server.on("/save",         HTTP_POST, handleSave);
  server.on("/api/status",   HTTP_GET,  handleStatus);
  server.on("/api/cmd",      HTTP_POST, handleCmd);
  server.on("/api/stations", HTTP_GET,  handleStationsGet);
  server.on("/api/stations", HTTP_POST, handleStationsPost);
  server.on("/api/wifi",     HTTP_POST, handleWifiPost);
  server.on("/api/admin",    HTTP_POST, handleAdminPost);
  server.on("/api/restart",  HTTP_POST, handleRestart);
  server.on("/update",       HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.on("/api/update",   HTTP_GET,  handleUpdateGet);
  server.on("/api/update",   HTTP_POST, handleUpdatePost);
  server.onNotFound(handleNotFound);
  server.begin();
}

static void doConnect() {
  if (connectWifi(ssidSel, passBuf, true)) {
    prefs.putString("ssid", ssidSel);
    prefs.putString("pass", passBuf);
    message("Verbunden!", WiFi.localIP().toString().c_str());
    startMdns();
    delay(1200);
    screen = SCR_RADIO;
    playStation(curStation);
  } else {
    message("Fehlgeschlagen", "Passwort pr\xC3\xBC" "fen");
    delay(1500);
    screen = SCR_WIFI_PASS;
  }
}

static void handleKey(const KeyEvent &e) {
  if (standby) {                                     // jede Taste weckt
    if (e.ev != EV_REPEAT) enterStandby(false);
    return;
  }
  dirty = true;
  bool step = e.ev == EV_SHORT || e.ev == EV_REPEAT;

  switch (screen) {
    // ---------------------------------------------------------------- RADIO
    case SCR_RADIO:
      if (e.key == K_LEFT  && step) setVolume(volume + 1);   // ^ lauter
      if (e.key == K_RIGHT && step) setVolume(volume - 1);   // v leiser
      if (e.key == K_OK && NUM_STATIONS > 0) {
        int base = pendingStation >= 0 ? pendingStation : curStation;
        pendingStation = (base + (e.ev == EV_LONG ? -1 : 1) + NUM_STATIONS) % NUM_STATIONS;
        pendingAt = millis() + STATION_DELAY_MS;
      }
      if (e.key == K_MENU && e.ev == EV_SHORT) { screen = SCR_MENU; listSel = menuSel; listTop = 0; }
      if (e.key == K_MENU && e.ev == EV_LONG)  enterStandby(true);
      break;

    // ----------------------------------------------------------------- MENÜ
    case SCR_MENU:
      if (e.key == K_LEFT  && step) listSel = (listSel + MENU_N - 1) % MENU_N;
      if (e.key == K_RIGHT && step) listSel = (listSel + 1) % MENU_N;
      if (e.key == K_MENU) screen = SCR_RADIO;
      if (e.key == K_OK && e.ev == EV_SHORT) {
        menuSel = listSel;
        switch (menuSel) {
          case 0: screen = SCR_STATIONS; listSel = curStation; listTop = 0; break;
          case 1: startPortal(); break;
          case 2: openWifiSetup(); break;
          case 3: screen = SCR_CONTRAST; break;
          case 4: screen = SCR_SLEEP; listSel = sleepSel; listTop = 0; break;
          case 5: screen = SCR_UPDATE; break;
          case 6: screen = SCR_INFO; break;
          case 7: screen = SCR_RADIO; enterStandby(true); break;
        }
      }
      break;

    // -------------------------------------------------------------- SENDER
    case SCR_STATIONS:
      if (e.key == K_LEFT  && step) listSel = (listSel + NUM_STATIONS - 1) % NUM_STATIONS;
      if (e.key == K_RIGHT && step) listSel = (listSel + 1) % NUM_STATIONS;
      if (e.key == K_OK && e.ev == EV_SHORT) { playStation(listSel); screen = SCR_RADIO; }
      if (e.key == K_MENU) { screen = SCR_MENU; listSel = menuSel; }
      break;

    // ----------------------------------------------------------- WLAN-LISTE
    case SCR_WIFI_SCAN:
      if (e.key == K_LEFT  && step) listSel = (listSel + numNets) % (numNets + 1);
      if (e.key == K_RIGHT && step) listSel = (listSel + 1) % (numNets + 1);
      if (e.key == K_MENU) {                         // zurück, Radio wieder an
        screen = SCR_MENU; listSel = menuSel;
        if (WiFi.status() == WL_CONNECTED) playStation(curStation);
      }
      if (e.key == K_OK && e.ev == EV_SHORT) {
        if (listSel == numNets) { startWifiScan(); break; }
        ssidSel = WiFi.SSID(listSel);
        passBuf = "";
        if (WiFi.encryptionType(listSel) == WIFI_AUTH_OPEN) { doConnect(); break; }
        // gespeichertes Passwort vorschlagen, falls gleiches Netz
        if (prefs.getString("ssid", "") == ssidSel) passBuf = prefs.getString("pass", "");
        charIdx = 0;
        screen = SCR_WIFI_PASS;
      }
      break;

    // ------------------------------------------------------------- PASSWORT
    case SCR_WIFI_PASS:
      if (e.key == K_LEFT  && step) charIdx = (charIdx + CHARSET_LEN - 1) % CHARSET_LEN;
      if (e.key == K_RIGHT && step) charIdx = (charIdx + 1) % CHARSET_LEN;
      if (e.key == K_OK && e.ev == EV_SHORT && passBuf.length() < 63) passBuf += CHARSET[charIdx];
      if (e.key == K_MENU && e.ev == EV_SHORT && passBuf.length()) passBuf.remove(passBuf.length() - 1);
      if (e.key == K_MENU && e.ev == EV_LONG) { screen = SCR_WIFI_SCAN; }
      if (e.key == K_OK && e.ev == EV_LONG) doConnect();
      break;

    // ----------------------------------------------------------- HELLIGKEIT
    case SCR_CONTRAST:
      if (e.key == K_LEFT  && step) contrast = min(255, contrast + 15);   // ^ heller
      if (e.key == K_RIGHT && step) contrast = max(0, contrast - 15);     // v dunkler
      u8g2.setContrast(contrast);
      if (e.key == K_OK || e.key == K_MENU) { scheduleSave(); screen = SCR_MENU; listSel = menuSel; }
      break;

    // ---------------------------------------------------------- SCHLAF-TIMER
    case SCR_SLEEP:
      if (e.key == K_LEFT  && step) listSel = (listSel + 4) % 5;
      if (e.key == K_RIGHT && step) listSel = (listSel + 1) % 5;
      if (e.key == K_OK && e.ev == EV_SHORT) {
        sleepSel = listSel;
        sleepAt = SLEEP_OPTS[sleepSel] ? millis() + SLEEP_OPTS[sleepSel] * 60000UL : 0;
        screen = SCR_RADIO;
      }
      if (e.key == K_MENU) { screen = SCR_MENU; listSel = menuSel; }
      break;

    case SCR_INFO:
      if (e.key == K_OK || e.key == K_MENU) { screen = SCR_MENU; listSel = menuSel; }
      break;

    case SCR_UPDATE:
      if (e.key == K_OK && e.ev == EV_SHORT) {
        message("Pruefe Update ...", "");
        checkForUpdate();
      }
      if (e.key == K_OK && e.ev == EV_LONG && updAvail.length()) updInstallReq = true;
      if (e.key == K_MENU) { screen = SCR_MENU; listSel = menuSel; }
      break;

    case SCR_PORTAL:
      if (e.key == K_OK && e.ev == EV_SHORT) { stopPortal(); startWifiScan(); }
      if (e.key == K_MENU && e.ev == EV_SHORT) {
        stopPortal();
        if (connectWifi(prefs.getString("ssid", ""), prefs.getString("pass", ""), true)) {
          startMdns(); screen = SCR_RADIO; playStation(curStation);
        } else startWifiScan();
      }
      break;
  }
}

// ===========================================================================
//                                SETUP / LOOP
// ===========================================================================
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("\nRetroRadio v" FW_VERSION);

#if KEYS_ANALOG
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
#else
  for (int i = 0; i < 4; i++) pinMode(KEY_PINS[i], KEY_ACTIVE_LOW ? INPUT_PULLUP : INPUT_PULLDOWN);
#endif

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);
  u8g2.begin();
  u8g2.enableUTF8Print();

  prefs.begin("radio", false);
  stMutex = xSemaphoreCreateMutex();
  if (!LittleFS.begin(true)) Serial.println("[FS] LittleFS nicht verfÃ¼gbar (Partitionsschema?)");
  loadStations();
  initAdminPass();
  loadUpdateSettings();
  curStation = constrain(prefs.getInt("station", 0), 0, NUM_STATIONS - 1);
  volume     = constrain(prefs.getInt("volume", VOL_DEFAULT), 0, VOL_MAX);
  contrast   = constrain(prefs.getInt("contrast", 200), 0, 255);
  u8g2.setContrast(contrast);

  // Startbild
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_helvB12_tf);
  u8g2.drawStr(18, 30, "RetroRadio");
  u8g2.drawFrame(10, 14, 108, 22);
  u8g2.setFont(u8g2_font_5x7_tf);
  u8g2.drawStr(46, 50, "v" FW_VERSION);
  u8g2.sendBuffer();

  titleMutex = xSemaphoreCreateMutex();
  audioQ     = xQueueCreate(16, sizeof(AudioCmd));

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                  // wichtig für flüssiges Streaming
  WiFi.setAutoReconnect(true);

  String ssid = prefs.getString("ssid", "");
  bool ok = false;
  if (ssid.length()) ok = connectWifi(ssid, prefs.getString("pass", ""), true);

  xTaskCreate(audioTask, "audio", 12288, nullptr, 2, nullptr);

  setupWeb();
  bool bootStandby = prefs.getBool("bootSb", false);
  if (bootStandby) prefs.putBool("bootSb", false);
  if (ok && bootStandby) {                         // nach nächtlichem Auto-Update still bleiben
    startMdns(); screen = SCR_RADIO; standby = true; u8g2.setPowerSave(1);
  } else if (ok) { startMdns(); screen = SCR_RADIO; playStation(curStation); }
  else    { message("Kein WLAN", "Bitte einrichten"); delay(1500); startPortal(); }
  dirty = true;
}

void loop() {
  uint32_t now = millis();

  server.handleClient();
  if (arduinoOtaOn && !portalActive) ArduinoOTA.handle();   // blockiert nur während eines IDE-Updates
  if (portalActive) dns.processNextRequest();
  if (restartAt && (int32_t)(now - restartAt) >= 0) { delay(100); ESP.restart(); }
  if (otaRunning) { delay(1); return; }            // während des Updates nichts anderes tun
  updateTick(now);

  // Hotspot läuft lange ohne Besucher, aber ein WLAN ist gespeichert
  // (z. B. Router war beim Einschalten aus): erneut verbinden versuchen
  if (portalActive && now - portalSince > 180000UL && WiFi.softAPgetStationNum() == 0 &&
      prefs.getString("ssid", "").length()) {
    stopPortal();
    if (connectWifi(prefs.getString("ssid", ""), prefs.getString("pass", ""), true)) {
      startMdns(); screen = SCR_RADIO; playStation(curStation);
    } else startPortal();
  }

  KeyEvent e;
  if (pollKeys(e)) handleKey(e);

  // verzögerter Senderwechsel (mehrfaches Drücken sammeln)
  if (pendingStation >= 0 && (int32_t)(now - pendingAt) >= 0) { playStation(pendingStation); dirty = true; }

  // Sleep-Timer
  if (sleepAt && (int32_t)(now - sleepAt) >= 0) { sleepAt = 0; enterStandby(true); }

  // Einstellungen speichern
  if (saveAt && (int32_t)(now - saveAt) >= 0) { saveAt = 0; saveSettings(); }

  // neuer Titel?
  if (titleVersion != lastTitleVer) {
    xSemaphoreTake(titleMutex, portMAX_DELAY);
    strlcpy(titleCopy, streamTitle, sizeof(titleCopy));
    lastTitleVer = titleVersion;
    xSemaphoreGive(titleMutex);
    Serial.printf("[Titel] %s\n", titleCopy);
    scrollX = 0; scrollT = now + 1500; dirty = true;
  }

  // Lauftext: 2 px alle 80 ms
  if (screen == SCR_RADIO && !standby && (int32_t)(now - scrollT) >= 0) {
    u8g2.setFont(u8g2_font_6x10_tf);
    int tw = u8g2.getUTF8Width(titleCopy);
    if (tw > 128 && playState == PS_PLAYING && pendingStation < 0) {
      scrollX += 2;
      if (scrollX >= tw + 24) { scrollX = 0; scrollT = now + 1500; }
      else scrollT = now + 80;
      dirty = true;
    }
  }

  // periodisch neu zeichnen (Status, WLAN-Balken, Cursor, Overlay-Ende)
  static uint32_t lastDraw = 0;
  uint32_t period = screen == SCR_WIFI_PASS ? 200 : 1000;
  if (now - lastDraw > period) dirty = true;
  static PlayState lastPs = PS_STOPPED;
  if (playState != lastPs) { lastPs = playState; dirty = true; }

  if (dirty && !standby) { dirty = false; lastDraw = now; render(); }

  delay(5);
}
