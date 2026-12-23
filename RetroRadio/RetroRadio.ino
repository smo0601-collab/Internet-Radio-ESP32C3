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
    Partition Scheme: "Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)"
                      (nötig für Senderliste im Flash + Firmware-Update per Web)
    CPU Frequency: 160 MHz

  Hinweis: Die bekannte Bibliothek "ESP32-audioI2S" läuft NICHT auf dem
  ESP32-C3 (Single-Core). Deshalb wird hier ESP8266Audio (Helix-MP3) benutzt.
  ESP32-C3: nur MP3-Streams über http:// (kein https, kein AAC).
  ESP32-S3 (mit PSRAM): MP3, AAC/AAC+, FLAC, WAV über http und https,
  Playlisten (.m3u/.pls/.m3u8). Board „ESP32S3 Dev Module“, PSRAM „QSPI PSRAM“,
  Bibliothek ESP32-audioI2S statt ESP8266Audio.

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
#include <esp_ota_ops.h>
#include <time.h>
#if __has_include("esp_core_dump.h")
#include "esp_core_dump.h"
#endif
#if defined(CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH) && defined(CONFIG_ESP_COREDUMP_DATA_FORMAT_ELF)
#define HAVE_COREDUMP 1
#else
#define HAVE_COREDUMP 0
#endif
#include <ArduinoOTA.h>
#include <LittleFS.h>
#include <vector>
#define FW_VERSION "3.0.0"
#include "webui.h"

// ---- Zielchip: ESP32-C3 (ESP8266Audio, nur MP3/http) oder ESP32-S3 mit PSRAM
//      (ESP32-audioI2S: https, Playlisten, MP3/AAC/FLAC/WAV, großer Puffer im PSRAM)
#if CONFIG_IDF_TARGET_ESP32S3
#define RR_S3   1
#define RR_CHIP "ESP32-S3"
#include "Audio.h"                // ESP32-audioI2S (schreibfaul1)
#else
#define RR_S3   0
#define RR_CHIP "ESP32-C3"
#include "AudioFileSourceICYStream.h"
#include "AudioGeneratorMP3a.h"   // Helix-MP3-Decoder (schneller als libmad)
#include "AudioOutputI2S.h"
#endif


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
#if RR_S3
// ESP32-S3 SuperMini (Stiftleisten, USB oben):
//   Bauteilseite, USB-C oben (Aufdruck des verwendeten Boards):
//   links:   5V  GND 3V3   1   2   3   4   5   6
//            |   |   |                     |   |
//          AMP VIN |  OLED VCC            LRC BCLK (MAX98357A)
//          GND: OLED + AMP (Y-Kabel)
//   rechts:  TX  RX  13  12  11  10   9   8   7
//                    |   |   |   |   |   |   |
//                   SCL SDA  K1  K2  K3  K4  DIN (MAX98357A)
//   Andere S3-SuperMini-Varianten haben eine andere Leistenreihenfolge: nach den Nummern stecken.
// GPIO 0 (BOOT), 3, 45, 46 (Strapping), 19/20 (USB) und 48 (RGB-LED) bleiben frei.
#define PIN_I2C_SDA    12
#define PIN_I2C_SCL    13
#else
#define PIN_I2C_SDA    3
#define PIN_I2C_SCL    4
#endif

#define PIN_I2S_LRC    5   // MAX98357A  LRC
#define PIN_I2S_BCLK   6   // MAX98357A  BCLK
#define PIN_I2S_DOUT   7   // MAX98357A  DIN

// --- Tasten -----------------------------------------------------------------
// KEYS_ANALOG 0: jede Taste an eigenem GPIO (gegen GND, interne Pull-ups)
// KEYS_ANALOG 1: alle Tasten über Widerstandsleiter an EINEM ADC-Pin
//               (manche OLED-Tastenmodule haben nur einen "KEY"/"AD"-Ausgang)
#define KEYS_ANALOG    0

// Reihenfolge der Funktionen: ^ (oben), v, # = OK, * = MENÜ (unten).
// Intern heißen ^/v K_LEFT/K_RIGHT (= hoch/runter in Listen).
// Am Radio gemessen (Taste von oben -> GPIO): 1. -> 20, 2. -> 10, 3. -> 0, 4. -> 1.
// Ist die Reihenfolge bei einem anderen Modul vertauscht, nur diese Zeile anpassen.
#if RR_S3
// K4 ist beim Modul die oberste Taste: K4 -> 8 (^), K3 -> 9 (v), K2 -> 10 (OK), K1 -> 11 (MENÜ)
const uint8_t KEY_PINS[4] = { 8, 9, 10, 11 };   // ^, v, OK, MENÜ
#else
const uint8_t KEY_PINS[4] = { 20, 10, 0, 1 };   // ^, v, OK, MENÜ
#endif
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
#define TEMP_STATION 1000                // Probehören: Sender, der nicht in der Liste steht
StationEntry tempSt;
bool         tempOn = false;

// =========================== WLAN / WEB =====================================
#define AP_SSID        "RetroRadio-Setup"
#define MDNS_NAME      "retroradio"
#define ADMIN_USER     "admin"

// =========================== EINSTELLUNGEN =================================
#define VOL_MAX          20
#define VOL_DEFAULT      8
#define MAX_GAIN         1.0f      // 1.0 = volle Aussteuerung (MAX98357A hat +9 dB)
// Stream-Puffer: so groß wie möglich (max. STREAM_BUF_MAX), es bleiben aber
// mindestens HEAP_RESERVE Bytes für WLAN und Web-Oberfläche frei.
// Bei 128 kbit/s sind 16 KB etwa 1 Sekunde Musik.
#define STREAM_BUF_MAX   (64 * 1024)
#define STREAM_BUF_MIN   (24 * 1024)
#define HEAP_RESERVE     (120 * 1024)  // danach brauchen MP3-Decoder, Ausgabepuffer und Stream ~75 KB, WLAN den Rest
#define PREFILL_PCT      50        // vor dem Start / nach Aussetzern bis hier füllen
// Ausgabepuffer zum Verstärker (DMA): 8 x 576 Abtastwerte ≈ 105 ms bei 44,1 kHz (18 KB).
// Die Bibliothek nimmt sonst nur 5 Puffer (≈ 65 ms).
#define I2S_DMA_BUFS     8
#define I2S_DMA_BYTES    2304
#define AUDIO_GAP_MS     100       // länger keine Daten an den Verstärker = hörbarer Aussetzer
#define PREFILL_MAX_MS   8000      // höchstens so lange auf den Füllstand warten
#define RETRY_MS         4000
#define STATION_DELAY_MS 700       // Wartezeit nach Senderwechsel per Taste
#define SAVE_DELAY_MS    3000      // Einstellungen verzögert speichern (Flash schonen)
#define WIFI_TIMEOUT_MS  15000

WebServer server(80);
DNSServer dns;
bool     portalActive = false;
bool     mdnsStarted  = false;
volatile bool otaRunning = false;
bool     otaAuthOk    = false;
bool     arduinoOtaOn = false;
#define  OTA_PORT     3232
uint32_t restartAt    = 0;
String   adminPass;
String   portalNetsJson = "[]";
bool     adminIsCustom = false;   // Admin-Passwort selbst festgelegt?
bool     wantPlay      = false;   // soll gerade Musik laufen?
uint32_t portalSince   = 0;

// ===========================================================================
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);
Preferences prefs;

// ---------------- gemeinsamer Zustand Audio-Task <-> UI --------------------
enum PlayState : uint8_t { PS_STOPPED, PS_CONNECTING, PS_PLAYING, PS_ERROR, PS_BUFFERING };
volatile uint8_t  bufPct  = 0;      // Füllstand des Stream-Puffers in %
volatile uint32_t bufSize = 0;      // tatsächliche Puffergröße in Bytes
volatile bool     audioReqPending = false;   // Senderwechsel/Stopp wartet
volatile PlayState playState = PS_STOPPED;
// Messwerte für die Anzeigen (füllt der Audio-Teil, egal welcher Chip)
volatile int32_t lvlPeak = 0;      // Spitzenpegel seit der letzten Abfrage, 0..32767
volatile uint32_t lvlSum = 0;      // Summe |Abtastwert| seit der letzten Abfrage (VU-Meter, Mittelwert)
volatile uint32_t lvlCnt = 0;
// Makro statt Funktion: eine Funktion hier oben würde die automatisch erzeugten Prototypen der
// Arduino-IDE vor die Typdefinitionen (Key, KeyEvent) setzen.
#define lvlAdd(a) do { uint32_t c_ = lvlCnt + 1, s_ = lvlSum + (uint32_t)(a);              \
                       if (c_ >= 65536) { c_ >>= 1; s_ >>= 1; }  /* nicht überlaufen */  \
                       lvlSum = s_; lvlCnt = c_; } while (0)
int8_t   scopeBuf[256];            // jeder 3. Abtastwert (Oszilloskop)
int16_t  fftRing[512];             // jeder 2. Abtastwert, Mono (eigene Frequenzanalyse, ~22 kHz)
volatile uint16_t fftPos = 0;
#define fftPush(v) do { fftRing[fftPos & 511] = (int16_t)(v); fftPos = (fftPos + 1) & 511; } while (0)
volatile uint8_t scopePos = 0;
uint8_t  specBar[16], specPk[16];  // Spektrum 0..255 (eigene FFT auf dem Anzeige-Kern, beide Chips)
volatile uint8_t  specN = 0;
volatile uint32_t specAt = 0;      // millis() der letzten Spektrum-Daten
const char *audioCodec = "MP3";    // aktueller Codec (S3: vom Decoder)
uint32_t    audioRate  = 0;        // Abtastrate in Hz

enum CmdType : uint8_t { CMD_PLAY, CMD_STOP, CMD_VOL, CMD_RELEASE, CMD_BEEP };   // RELEASE: Puffer freigeben (vor Updates), BEEP: Weckton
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
// Klang: Bass / Mitten / Höhen in dB (-10 ... +10)
#define EQ_MAX 10
int8_t   eqGain[3] = { 0, 0, 0 };
volatile bool eqDirty = true;      // Audio-Task berechnet die Filter neu
// An-/Auszeit (Uhrzeit per NTP, Zeitzone Deutschland)
#define TZ_INFO  "CET-1CEST,M3.5.0,M10.5.0/3"
uint8_t  schedMode = 0;             // 0 = aus, 1 = nur Display, 2 = Radio in Standby
uint16_t schedOn   = 7 * 60;        // Minuten nach Mitternacht
uint16_t schedOff  = 22 * 60;
int8_t   schedLast = -1;            // zuletzt erkannter Zustand: 0 = An-Zeit, 1 = Aus-Zeit
bool     dispSleep = false;         // Display laut Zeitplan aus
uint32_t dispWakeUntil = 0;         // per Taste kurz eingeschaltet
// Anzeige-Stil des Radio-Bildschirms
#define DISP_N 12
uint8_t  dispStyle = 0;             // 0 Klassisch, 1 VU-Meter, 2 Equalizer, 3 Oszilloskop, 4 Welle
const char *DISP_NAMES[DISP_N] = { "Klassisch", "VU-Meter", "Equalizer", "Oszilloskop", "Welle", "Klangfigur",
                                    "Magisches Auge", "Kassette", "Lautsprecher", "Sternenflug", "Wasserfall", "Kreis-Spektrum" };
bool     dispAuto = false;          // Anzeige wechselt von selbst (Eintrag "Automatisch")
bool standby    = false;
bool sbClock    = false;            // dunkle Uhr im Standby
uint32_t saveAt = 0;

// ---------------- Wecker ----------------------------------------------------
#define AL_FADE_MS    45000UL       // so lange wird die Musik lauter
#define AL_BEEP_MS    25000UL       // spielt der Sender so lange nicht -> Weckton
#define AL_SNOOZE_MIN 9
#define AL_MAX_MS     3600000UL     // danach geht das Radio wieder in Standby
enum AlState : uint8_t { AL_IDLE, AL_RING, AL_BEEP };
struct { bool on; uint16_t t; uint8_t days; uint8_t vol; } al = { false, 6 * 60 + 30, 0x1F, 8 };  // days: Bit 0 = Mo ... 6 = So, 0 = einmalig
String   alUrl;                     // Sender (URL, übersteht Umsortieren); leer = zuletzt gehörter
volatile AlState alState = AL_IDLE;
uint32_t alStart = 0, alOkAt = 0, alSnoozeAt = 0;
int      alPrevVol = VOL_DEFAULT, alSent = 0;
bool     alFade = false;
uint8_t  alRow = 0;                 // Zeile im Menü

// Standby übersteht Abstürze und Neustarts (nicht das Ausschalten): sonst spielt das Radio
// nach einem Absturz mitten in der Nacht los.
#define SB_MAGIC 0x53544259
RTC_NOINIT_ATTR uint32_t rtcStandby;

// ===========================================================================
//                       DIAGNOSE / FEHLERPROTOKOLL
// ===========================================================================
// Protokoll im RTC-Speicher: übersteht Abstürze, Watchdog- und Software-Neustarts
// (nicht das Ausschalten). Nach einem Absturz wird es zusätzlich nach
// /absturz.txt kopiert. Anzeigen: Web-Oberfläche -> Diagnose, Info-Seite 2 am
// Radio (^/v) oder Serieller Monitor (115200 Baud).
#define LOG_SIZE  4096
#define LOG_MAGIC 0x52524C31
struct RtcLog { uint32_t magic, head, len, boots; char buf[LOG_SIZE]; };
RTC_NOINIT_ATTR RtcLog rlog;
static portMUX_TYPE logMux = portMUX_INITIALIZER_UNLOCKED;

struct DiagStats {
  uint32_t underruns;     // Stream-Puffer leergelaufen (Netz zu langsam)
  uint32_t gaps;          // Verstärker bekam > AUDIO_GAP_MS keine Daten (CPU blockiert)
  uint32_t maxGapMs;      // längste Pause der letzten 5 s
  uint32_t decErr;        // MP3-Dekodierfehler
  uint32_t streamDrops;   // Stream abgerissen
  uint32_t httpErr;       // Sender nicht erreichbar
  uint32_t wifiDrops;     // WLAN getrennt
  uint32_t starts;        // Stream-Starts
  uint8_t  load;          // Audio-Last in % (letzte 5 s)
  uint16_t kbps;          // empfangene Datenrate (letzte 5 s)
  uint8_t  lastWifiReason;
};
DiagStats dg = {};
uint32_t lastMaxGap = 0;           // S3: längste Ausgabepause im letzten 5-s-Fenster
volatile uint32_t dgBytes   = 0;   // empfangene Bytes im aktuellen 5-s-Fenster
volatile uint32_t dgBeat    = 0;   // letzte Runde des Audio-Tasks
volatile uint32_t otaLastMs = 0;   // letzter Update-Fortschritt
volatile uint32_t otaBytes  = 0;
uint32_t otaNextLog = 0;
int      otaLastPct = -1;
String   bootReason;
String   coreSummary;              // Speicherabzug des letzten Absturzes (beim Start gelesen)
bool     lastBootCrash = false;
uint32_t crashCount = 0;
TaskHandle_t audioTaskH = nullptr;
uint8_t  infoPage = 0;

void dlog(const char *fmt, ...) {
  char line[200];
  uint32_t s = millis() / 1000;
  int n = snprintf(line, sizeof(line), "%02lu:%02lu:%02lu ", (unsigned long)(s / 3600),
                   (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(line + n, sizeof(line) - n - 2, fmt, ap);
  va_end(ap);
  n = strlen(line);
  while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) n--;
  line[n++] = '\n';
  line[n] = 0;
  Serial.print(line);
  portENTER_CRITICAL(&logMux);
  for (int i = 0; i < n; i++) { rlog.buf[rlog.head] = line[i]; rlog.head = (rlog.head + 1) % LOG_SIZE; }
  rlog.len = min<uint32_t>(rlog.len + n, LOG_SIZE);
  portEXIT_CRITICAL(&logMux);
}

String logText() {
  char *tmp = (char *)malloc(LOG_SIZE + 1);
  if (!tmp) return String("(zu wenig Speicher)\n");
  portENTER_CRITICAL(&logMux);
  uint32_t len = rlog.len, start = (rlog.head + LOG_SIZE - len) % LOG_SIZE;
  for (uint32_t i = 0; i < len; i++) tmp[i] = rlog.buf[(start + i) % LOG_SIZE];
  portEXIT_CRITICAL(&logMux);
  tmp[len] = 0;
  uint32_t skip = 0;
  if (len == LOG_SIZE) while (skip < len && tmp[skip++] != '\n') {}   // angeschnittene erste Zeile
  for (uint32_t i = skip; i < len; i++) if (!tmp[i]) tmp[i] = '?';
  String r(tmp + skip);
  free(tmp);
  return r;
}

void logClear() {
  portENTER_CRITICAL(&logMux);
  rlog.head = rlog.len = 0;
  portEXIT_CRITICAL(&logMux);
}

const char *resetReasonTxt(int r) {
  switch (r) {
    case ESP_RST_POWERON:   return "Einschalten";
    case ESP_RST_EXT:       return "Reset-Taste";
    case ESP_RST_SW:        return "Neustart durch Software";
    case ESP_RST_PANIC:     return "ABSTURZ (Programmfehler)";
    case ESP_RST_INT_WDT:   return "ABSTURZ (Interrupt-Watchdog)";
    case ESP_RST_TASK_WDT:  return "ABSTURZ (Task-Watchdog)";
    case ESP_RST_WDT:       return "ABSTURZ (Watchdog)";
    case ESP_RST_BROWNOUT:  return "SPANNUNGSEINBRUCH (Netzteil/Kabel zu schwach?)";
    case ESP_RST_DEEPSLEEP: return "Tiefschlaf";
    case 11:                return "Neustart ueber USB (Hochladen/Monitor)";
    case 12:                return "Neustart ueber JTAG";
    case 14:                return "SPANNUNGSSPITZE/-EINBRUCH (Netzteil?)";
    case 15:                return "ABSTURZ (CPU blockiert)";
    default:                return "unbekannt";
  }
}

// ganz am Anfang von setup()
void diagInit() {
  int r = (int)esp_reset_reason();
  bool valid = rlog.magic == LOG_MAGIC && rlog.head < LOG_SIZE && rlog.len <= LOG_SIZE;
  if (!valid || r == ESP_RST_POWERON) { memset(&rlog, 0, sizeof(rlog)); rlog.magic = LOG_MAGIC; }
  rlog.boots++;
  lastBootCrash = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT ||
                  r == ESP_RST_WDT || r == ESP_RST_BROWNOUT;
  bootReason = resetReasonTxt(r);
  bootReason += " (Code " + String(r) + ")";
  dlog("===== RetroRadio v" FW_VERSION " gestartet (Start Nr. %lu), Grund: %s =====",
       (unsigned long)rlog.boots, bootReason.c_str());
}

// nach prefs.begin() und LittleFS.begin(): Absturz dauerhaft festhalten
void diagAfterFs() {
  crashCount = prefs.getUInt("crashes", 0);
  readCoreDump();
  if (!lastBootCrash) return;
  prefs.putUInt("crashes", ++crashCount);
  prefs.putString("crashWhy", bootReason);
  File f = LittleFS.open("/absturz.txt", "w");
  if (f) {
    f.printf("RetroRadio v%s - Absturz, Grund: %s\n\n", FW_VERSION, bootReason.c_str());
    if (coreSummary.length()) { f.print(coreSummary); f.print("\n"); }
    f.print(logText());
    f.close();
  }
  if (coreSummary.length()) {
    int a = 0;
    while (a < (int)coreSummary.length()) {
      int e = coreSummary.indexOf('\n', a);
      if (e < 0) e = coreSummary.length();
      dlog("[Diag] %s", coreSummary.substring(a, e).c_str());
      a = e + 1;
    }
  }
  dlog("[Diag] Absturz-Protokoll gespeichert (%lu Abstuerze insgesamt)", (unsigned long)crashCount);
}

// Speicherabzug des letzten Absturzes (legt der ESP32 selbst im Flash ab)

static const char *mcauseTxt(uint32_t c) {
  switch (c & 0x1F) {
    case 0: return "Sprungziel falsch ausgerichtet";
    case 1: return "Befehl aus ungueltiger Adresse";
    case 2: return "ungueltiger Befehl";
    case 3: return "Haltepunkt/abort()";
    case 4: return "Lesezugriff falsch ausgerichtet";
    case 5: return "Lesezugriff auf ungueltige Adresse";
    case 6: return "Schreibzugriff falsch ausgerichtet";
    case 7: return "Schreibzugriff auf ungueltige Adresse";
    default: return "sonstige Ausnahme";
  }
}

void readCoreDump() {
  coreSummary = "";
#if HAVE_COREDUMP
  if (esp_core_dump_image_check() != ESP_OK) return;
  esp_core_dump_summary_t *sm = (esp_core_dump_summary_t *)calloc(1, sizeof(esp_core_dump_summary_t));
  if (!sm) return;
  if (esp_core_dump_get_summary(sm) == ESP_OK) {
    char b[200];
    snprintf(b, sizeof(b), "Speicherabzug:   Task \"%s\", PC 0x%08lx, Firmware %.8s\n", sm->exc_task,
             (unsigned long)sm->exc_pc, (const char *)sm->app_elf_sha256);
    coreSummary += b;
#if defined(__riscv)
    snprintf(b, sizeof(b), "                 %s (mcause %lu, Adresse 0x%08lx), RA 0x%08lx, SP 0x%08lx\n",
             mcauseTxt(sm->ex_info.mcause), (unsigned long)sm->ex_info.mcause, (unsigned long)sm->ex_info.mtval,
             (unsigned long)sm->ex_info.ra, (unsigned long)sm->ex_info.sp);
    coreSummary += b;
    // mögliche Rücksprungadressen aus dem Stapel (Programmcode liegt bei 0x42xxxxxx / 0x403xxxxx)
    String st = "                 Stapel:";
    int n = 0;
    for (uint32_t i = 0; i + 4 <= sm->exc_bt_info.dump_size && n < 12; i += 4) {
      uint32_t w;
      memcpy(&w, sm->exc_bt_info.stackdump + i, 4);
      if ((w >= 0x42000000 && w < 0x42800000) || (w >= 0x40380000 && w < 0x403E0000)) {
        snprintf(b, sizeof(b), " %08lx", (unsigned long)w);
        st += b; n++;
      }
    }
    coreSummary += st + "\n";
#else
    for (uint32_t i = 0; i < sm->exc_bt_info.depth && i < 12; i++) {
      snprintf(b, sizeof(b), " %08lx", (unsigned long)sm->exc_bt_info.bt[i]);
      coreSummary += b;
    }
    coreSummary += "\n";
#endif
  }
  free(sm);
#endif
}

void eraseCoreDump() {
#if HAVE_COREDUMP
  esp_core_dump_image_erase();
#endif
  coreSummary = "";
}

String uptimeTxt() {
  uint32_t s = millis() / 1000;
  char b[24];
  snprintf(b, sizeof(b), "%lud %02lu:%02lu:%02lu", (unsigned long)(s / 86400), (unsigned long)(s / 3600 % 24),
           (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
  return String(b);
}

static void addLine(String &t, const char *fmt, ...) {
  char b[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(b, sizeof(b), fmt, ap);
  va_end(ap);
  t += b;
  t += '\n';
}

// Zusammenfassung als Text (Web-Oberfläche, Download)
// ---- CPU-Auslastung je Task (FreeRTOS-Laufzeitstatistik), alle 5 s neu berechnet
#if (configUSE_TRACE_FACILITY == 1) && (configGENERATE_RUN_TIME_STATS == 1)
#define RR_CPUSTATS 1
#else
#define RR_CPUSTATS 0
#warning "RetroRadio: keine FreeRTOS-Laufzeitstatistik - CPU-Zeile in der Diagnose bleibt leer"
#endif
// fester Puffer statt String: der Audio-Task liest ihn, während die Hauptschleife ihn neu schreibt
char cpuLine[140] = RR_CPUSTATS ? "noch keine Messung" : "nicht verfuegbar (FreeRTOS-Statistik fehlt)";
static void cpuStatsUpdate() {
#if RR_CPUSTATS
  const int MAXT = 40;
  static TaskHandle_t ph[MAXT];
  static uint64_t     prt[MAXT];
  static int          pn = 0;
  static int64_t      pt = 0;
  UBaseType_t n = uxTaskGetNumberOfTasks();
  if (n > MAXT) n = MAXT;
  TaskStatus_t *st = (TaskStatus_t *)malloc(sizeof(TaskStatus_t) * MAXT);
  if (!st) return;
  configRUN_TIME_COUNTER_TYPE tot;
  n = uxTaskGetSystemState(st, MAXT, &tot);
  int64_t now = esp_timer_get_time();
  int64_t dt = now - pt;
  struct U { const char *nm; uint32_t pct; };
  U u[MAXT]; int un = 0;
  uint32_t idle[2] = { 0, 0 };
  if (pt && dt > 0) {
    for (UBaseType_t i = 0; i < n; i++) {
      uint64_t prev = 0; bool found = false;
      for (int k = 0; k < pn; k++) if (ph[k] == st[i].xHandle) { prev = prt[k]; found = true; break; }
      if (!found) continue;
      uint32_t pc = (uint32_t)(((uint64_t)st[i].ulRunTimeCounter - prev) * 100 / (uint64_t)dt);
      bool isIdle = false;
      for (int c = 0; c < portNUM_PROCESSORS; c++)
        if (st[i].xHandle == xTaskGetIdleTaskHandleForCore(c)) { idle[c] = pc; isIdle = true; }
      if (!isIdle && pc > 0) u[un++] = { st[i].pcTaskName, pc };
    }
    for (int a = 0; a < un; a++)                      // absteigend sortieren
      for (int b = a + 1; b < un; b++) if (u[b].pct > u[a].pct) { U x = u[a]; u[a] = u[b]; u[b] = x; }
    String l = "Kern0 " + String(100 - min(idle[0], (uint32_t)100)) + " %";
    if (portNUM_PROCESSORS > 1) l += ", Kern1 " + String(100 - min(idle[1], (uint32_t)100)) + " %";
    l += " |";
    for (int a = 0; a < un && a < 6; a++) { l += ' '; l += u[a].nm; l += ' '; l += String(u[a].pct); l += '%'; }
    strlcpy(cpuLine, l.c_str(), sizeof(cpuLine));
  }
  pn = 0;
  for (UBaseType_t i = 0; i < n && pn < MAXT; i++) { ph[pn] = st[i].xHandle; prt[pn] = st[i].ulRunTimeCounter; pn++; }
  pt = now;
  free(st);
#endif
}

String diagText() {
  String t;
  t.reserve(1200);
#define add(...) addLine(t, __VA_ARGS__)
  add("RetroRadio v%s (%s)   Laufzeit %s", FW_VERSION, RR_CHIP, uptimeTxt().c_str());
  add("Letzter Start:   %s", bootReason.c_str());
  {
    int m;
    bool ok = nowMinutes(m);
    add("Uhrzeit:         %s   Zeitplan: %s", ok ? hhmm(m).c_str() : "unbekannt (kein NTP)",
        schedMode == 0 ? "aus" : (String(schedMode == 1 ? "Display" : "Standby") + " " + hhmm(schedOff) + "-" + hhmm(schedOn)).c_str());
  }
  add("Abstuerze:       %lu%s%s", (unsigned long)crashCount, crashCount ? "  zuletzt: " : "",
      crashCount ? prefs.getString("crashWhy", "").c_str() : "");
  if (coreSummary.length()) t += coreSummary;
  add("Speicher:        frei %u KB, Minimum %u KB, groesster Block %u KB",
      ESP.getFreeHeap() / 1024, ESP.getMinFreeHeap() / 1024, ESP.getMaxAllocHeap() / 1024);
  add("WLAN:            %s, %d dBm, Kanal %d, Trennungen %lu", WiFi.SSID().c_str(), WiFi.RSSI(),
      WiFi.channel(), (unsigned long)dg.wifiDrops);
  if (dg.wifiDrops)
    add("                 letzter Trenngrund: %s (%u)",
        WiFi.disconnectReasonName((wifi_err_reason_t)dg.lastWifiReason), dg.lastWifiReason);
  add("Stream:          Empfang %u kbit/s, Puffer %u KB / %u %%, Starts %lu",
      dg.kbps, (unsigned)(bufSize / 1024), (unsigned)bufPct, (unsigned long)dg.starts);
#if RR_S3
  add("Format:          %s, %lu Hz   PSRAM frei %u KB von %u KB", audioCodec, (unsigned long)audioRate,
      ESP.getFreePsram() / 1024, ESP.getPsramSize() / 1024);
  add("Aussetzer:       Puffer leer %lu  (Netz zu langsam / Funk schwach)", (unsigned long)dg.underruns);
  add("                 Ausgabe blockiert %lu, laengste Pause zuletzt %lu ms  (CPU)",
      (unsigned long)dg.gaps, (unsigned long)lastMaxGap);
  add("Echtzeit:        %u %%  (unter 98 %% kommt der Decoder nicht hinterher)", dg.load);
  add("CPU:             %s", cpuLine);
  add("                 (PeriodicTask = Decoder, audio = Empfang, loopTask = Anzeige/Bedienung)");
  add("Fehler:          Sender nicht erreichbar %lu, Stream abgerissen %lu, Decoder %lu",
      (unsigned long)dg.httpErr, (unsigned long)dg.streamDrops, (unsigned long)dg.decErr);
#else
  add("Aussetzer:       Puffer leer %lu  (Netz zu langsam / Funk schwach)", (unsigned long)dg.underruns);
  add("                 Ausgabe blockiert %lu, laengste Pause zuletzt %lu ms  (CPU)",
      (unsigned long)dg.gaps, (unsigned long)dg.maxGapMs);
  add("Fehler:          Sender nicht erreichbar %lu, Stream abgerissen %lu, MP3-Fehler %lu",
      (unsigned long)dg.httpErr, (unsigned long)dg.streamDrops, (unsigned long)dg.decErr);
  add("Audio-Last:      %u %%  (ueber 85 %% wird es knapp)", dg.load);
#endif
  {
    const esp_partition_t *run = esp_ota_get_running_partition(), *nxt = esp_ota_get_next_update_partition(nullptr);
    if (nxt)
      add("Partitionen:     laeuft aus %s, Update-Ziel %s (%u KB) - ok", run ? run->label : "?", nxt->label,
          (unsigned)(nxt->size / 1024));
    else
      add("Partitionen:     KEIN Update-Bereich! Per USB mit Partition Scheme 'Minimal SPIFFS (... with OTA)' flashen");
  }
  {
    const esp_partition_t *bad = esp_ota_get_last_invalid_partition();
    esp_app_desc_t d;
    if (bad && esp_ota_get_partition_description(bad, &d) == ESP_OK)
      add("Update:          letztes Update startete nicht richtig und wurde zurueckgenommen");
  }
  if (al.on) add("Wecker:          %s, %s", hhmm(al.t).c_str(), alarmDays().c_str());
  add("Stack frei:      Audio %u B, Hauptschleife %u B",
      audioTaskH ? (unsigned)uxTaskGetStackHighWaterMark(audioTaskH) : 0u,
      (unsigned)uxTaskGetStackHighWaterMark(nullptr));
#undef add
  return t;
}

void diagSummary() {
  dlog("[CPU] %s", cpuLine);
  dlog("[Diag] Heap %uK (min %uK, Block %uK) | WLAN %d dBm | Rx %u kbit/s | Last %u%% | Puffer %u%% | leer %lu, blockiert %lu",
       ESP.getFreeHeap() / 1024, ESP.getMinFreeHeap() / 1024, ESP.getMaxAllocHeap() / 1024, WiFi.RSSI(),
       dg.kbps, dg.load, (unsigned)bufPct, (unsigned long)dg.underruns, (unsigned long)dg.gaps);
}


// ===========================================================================
//                               AUDIO-TASK
// ===========================================================================
#if !RR_S3   // ===================== ESP32-C3: ESP8266Audio =====================
// I2S-Ausgabe, die nebenbei den Spitzenpegel misst (für VU-Meter und Equalizer)
// und jeden 3. Abtastwert für das Oszilloskop aufhebt
// und den 3-Band-Klangregler rechnet (Bass-Kuhschwanz 200 Hz, Mitten-Glocke 1 kHz, Höhen-Kuhschwanz 4 kHz).
// Der ESP32-C3 hat keine Gleitkomma-Einheit: Filter in Festkomma (Koeffizienten Q28, Zustände Q8,
// 64-bit-Akkumulator). Gerechnet wird in Mono (der MAX98357A gibt ohnehin (L+R)/2 aus).
struct Biquad {
  int32_t b0 = 1 << 28, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  int32_t x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  inline int32_t run(int32_t x) {
    int64_t acc = (int64_t)b0 * x + (int64_t)b1 * x1 + (int64_t)b2 * x2 - (int64_t)a1 * y1 - (int64_t)a2 * y2;
    int32_t y = (int32_t)(acc >> 28);
    x2 = x1; x1 = x; y2 = y1; y1 = y;
    return y;
  }
  // type 0 = Tiefen-Kuhschwanz, 1 = Glocke, 2 = Höhen-Kuhschwanz (RBJ Audio-EQ-Cookbook)
  void design(int type, float f0, float db, float fs) {
    float A = powf(10.0f, db / 40.0f), w = 2.0f * PI * f0 / fs, c = cosf(w), sn = sinf(w);
    float B0, B1, B2, A0, A1, A2;
    if (type == 1) {
      float al = sn / (2.0f * 0.8f);
      B0 = 1 + al * A; B1 = -2 * c; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * c; A2 = 1 - al / A;
    } else {
      float al = sn / 2.0f * sqrtf(2.0f), sa = 2.0f * sqrtf(A) * al;
      if (type == 0) {
        B0 = A * ((A + 1) - (A - 1) * c + sa); B1 = 2 * A * ((A - 1) - (A + 1) * c); B2 = A * ((A + 1) - (A - 1) * c - sa);
        A0 = (A + 1) + (A - 1) * c + sa;       A1 = -2 * ((A - 1) + (A + 1) * c);    A2 = (A + 1) + (A - 1) * c - sa;
      } else {
        B0 = A * ((A + 1) + (A - 1) * c + sa); B1 = -2 * A * ((A - 1) + (A + 1) * c); B2 = A * ((A + 1) + (A - 1) * c - sa);
        A0 = (A + 1) - (A - 1) * c + sa;       A1 = 2 * ((A - 1) - (A + 1) * c);      A2 = (A + 1) - (A - 1) * c - sa;
      }
    }
    const float Q = 268435456.0f;   // 2^28
    b0 = (int32_t)lrintf(B0 / A0 * Q); b1 = (int32_t)lrintf(B1 / A0 * Q); b2 = (int32_t)lrintf(B2 / A0 * Q);
    a1 = (int32_t)lrintf(A1 / A0 * Q); a2 = (int32_t)lrintf(A2 / A0 * Q);
  }
};

class LevelI2S : public AudioOutputI2S {
  uint8_t  fdec = 0;                                     // jeden 2. Abtastwert in die FFT
public:
  uint8_t  dec = 0;
  int      rate = 44100;
  bool     eqOn = false;
  int32_t  pre = 256;               // Vorverstärkung Q8 (Reserve bei Anhebungen)
  Biquad   bq[3];
  bool     pending = false;         // verarbeiteter Wert wartet noch auf Platz im DMA-Puffer
  int16_t  out[2];

  bool SetRate(int hz) override { rate = hz; eqDirty = true; return AudioOutputI2S::SetRate(hz); }

  // Den I2S-Kanal beim Senderwechsel nicht LÖSCHEN, nur anhalten: Die Bibliothek gibt sonst bei
  // jedem Wechsel Kanal und ~18 KB DMA-Puffer frei und legt sie neu an. Bei knappem Speicher schlägt
  // das fehl und endet in einem assert (Speicherabzug 1.9.3: i2s_register_channel).
  // Ablauf sonst wie in der Bibliothek: Stopp = Kanal aus (Stille), Start = mit Nullen vorfüllen,
  // Takt auf die aktuelle Abtastrate stellen, Kanal ein.
  bool chExists = false;
  bool begin() override {
    if (!chExists) {
      bool ok = AudioOutputI2S::begin();
      chExists = ok;
      return ok;
    }
    if (i2sOn) return true;
    i2s_std_clk_config_t clk = I2S_STD_CLK_DEFAULT_CONFIG((uint32_t)hertz);
    i2s_channel_reconfig_std_clock(_tx_handle, &clk);
    int16_t a[2] = { 0, 0 };
    size_t w = 0;
    do { w = 0; i2s_channel_preload_data(_tx_handle, a, sizeof(a), &w); } while (w);
    i2sOn = (i2s_channel_enable(_tx_handle) == ESP_OK);
    return i2sOn;
  }
  bool stop() override {
    if (!i2sOn) return false;
    i2s_channel_disable(_tx_handle);
    i2sOn = false;
    pending = false;
    for (int i = 0; i < 3; i++) bq[i].x1 = bq[i].x2 = bq[i].y1 = bq[i].y2 = 0;
    return true;
  }
  // wirklich abbauen (nur vor einem Firmware-Update, damit das WLAN den Speicher bekommt)
  void shutdown() {
    if (!chExists) return;
    if (!i2sOn) i2s_channel_enable(_tx_handle);       // Bibliothek erwartet einen laufenden Kanal
    i2sOn = true;
    AudioOutputI2S::stop();
    chExists = false;
    pending = false;
  }

  void updateEq() {
    eqDirty = false;
    eqOn = eqGain[0] || eqGain[1] || eqGain[2];
    int mx = max(0, (int)max(eqGain[0], max(eqGain[1], eqGain[2])));
    pre = (int32_t)lrintf(256.0f * powf(10.0f, -mx * 0.5f / 20.0f));   // halbe Anhebung als Reserve
    const float F[3] = { 200.0f, 1000.0f, 4000.0f };
    for (int i = 0; i < 3; i++) {
      Biquad n;
      n.design(i, F[i], eqGain[i], (float)rate);
      n.x1 = bq[i].x1; n.x2 = bq[i].x2; n.y1 = bq[i].y1; n.y2 = bq[i].y2;   // ohne Knacken weiter
      bq[i] = n;
    }
  }

  bool ConsumeSample(int16_t s[2]) override {
    if (!pending) {                                      // jeden Abtastwert nur einmal filtern
      int32_t a = s[0] < 0 ? -(int32_t)s[0] : s[0];
      int32_t b = s[1] < 0 ? -(int32_t)s[1] : s[1];
      if (b > a) a = b;
      if (a > lvlPeak) lvlPeak = a;
      lvlAdd(a);
      if (fdec ^= 1) fftPush(((int32_t)s[0] + s[1]) >> 1);
      if (eqDirty) updateEq();
      if (eqOn) {
        int32_t m = (((int32_t)s[0] + s[1]) * pre) >> 1;     // Mono, Q8
        for (int i = 0; i < 3; i++) m = bq[i].run(m);
        m >>= 8;
        if (m > 32767) m = 32767; else if (m < -32768) m = -32768;
        out[0] = out[1] = (int16_t)m;
      } else {
        out[0] = s[0]; out[1] = s[1];
      }
      pending = true;
    }
    bool ok = AudioOutputI2S::ConsumeSample(out);
    if (ok) {
      pending = false;
      if (++dec >= 3) { dec = 0; scopeBuf[scopePos++] = (int8_t)((((int32_t)out[0] + out[1]) / 2) >> 8); }
    }
    return ok;
  }
};
static LevelI2S                  *aOut = nullptr;
static AudioGeneratorMP3a        *aMp3 = nullptr;
static AudioFileSourceICYStream  *aSrc = nullptr;
static uint8_t                   *aBufMem = nullptr;

// Ringpuffer zwischen Netzwerk-Stream und MP3-Decoder.
// - füllt bei jedem Durchlauf nicht-blockierend nach (fill)
// - puffert vor dem Start und nach einem Aussetzer bis PREFILL_PCT vor
class RingSource : public AudioFileSource {
public:
  RingSource(AudioFileSource *s, uint8_t *mem, uint32_t sz) : src(s), buf(mem), size(sz) {}
  bool     isOpen() override  { return src && src->isOpen(); }
  bool     close() override   { return src ? src->close() : true; }
  uint32_t getSize() override { return src ? src->getSize() : 0; }
  uint32_t getPos() override  { return pos; }
  bool     seek(int32_t, int) override { return false; }
  bool     loop() override    { if (!src->loop()) return false; fill(); return true; }

  // nicht-blockierend so viel nachladen, wie das Netzwerk gerade liefert
  void fill() {
    while (used < size) {
      uint32_t w = (rd + used) % size;
      uint32_t n = min(size - used, size - w);
      if (n > 4096) n = 4096;
      uint32_t got = src->readNonBlock(buf + w, n);
      if (!got) break;
      used += got;
      dgBytes += got;
    }
    bufPct = (uint8_t)((uint64_t)used * 100 / size);
  }

  // blockierend bis PREFILL_PCT füllen; bricht bei neuem Befehl oder Timeout ab
  bool prefill() {
    uint32_t target = (uint64_t)size * PREFILL_PCT / 100, t0 = millis();
    PlayState before = playState;
    playState = PS_BUFFERING;
    while (used < target && millis() - t0 < PREFILL_MAX_MS) {
      if (audioReqPending) break;                          // Senderwechsel/Stopp
      if (!src->isOpen()) break;
      uint32_t u = used;
      fill();
      if (used == u) vTaskDelay(pdMS_TO_TICKS(10));
    }
    playState = (before == PS_BUFFERING) ? PS_PLAYING : before;
    if (playState == PS_CONNECTING) playState = PS_PLAYING;
    return used > 0;
  }

  uint32_t read(void *data, uint32_t len) override {
    if (used < len) {                                       // Aussetzer -> nachpuffern
      fill();
      if (used < len) {
        dg.underruns++;
        dlog("[Audio] Puffer leer -> Aussetzer Nr. %lu (Empfang %u kbit/s, WLAN %d dBm)",
             (unsigned long)dg.underruns, dg.kbps, WiFi.RSSI());
        if (aOut) aOut->flush();     // Stille in die DMA-Puffer, sonst brummt der Verstärker
        prefill();
      }
    }
    uint32_t n = min(len, used), done = 0;
    uint8_t *out = (uint8_t *)data;
    while (done < n) {
      uint32_t chunk = min(n - done, size - rd);
      memcpy(out + done, buf + rd, chunk);
      rd = (rd + chunk) % size;
      done += chunk;
    }
    used -= n; pos += n;
    bufPct = (uint8_t)((uint64_t)used * 100 / size);
    return n;
  }
  uint32_t readNonBlock(void *data, uint32_t len) override { return read(data, min(len, used)); }

private:
  AudioFileSource *src;
  uint8_t *buf;
  uint32_t size, rd = 0, used = 0, pos = 0;
};
static RingSource                *aBuf = nullptr;

static float volToGain(int v) {
  float f = (float)v / VOL_MAX;
  return f * f * MAX_GAIN;          // quadratisch -> gehörrichtiger
}

#endif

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
  titleVersion = titleVersion + 1;
  xSemaphoreGive(titleMutex);
}

// URL zu einer Sendernummer (auch Probehören), läuft im Audio-Task
static bool stationUrl(int idx, char *url, size_t n) {
  xSemaphoreTake(stMutex, portMAX_DELAY);
  bool valid = idx == TEMP_STATION || (idx >= 0 && idx < (int)stations.size());
  if (valid) strlcpy(url, idx == TEMP_STATION ? tempSt.url.c_str() : stations[idx].url.c_str(), n);
  xSemaphoreGive(stMutex);
  return valid;
}

#if !RR_S3
static void mdCallback(void *, const char *type, bool, const char *str) {
  if (strcmp(type, "StreamTitle") == 0) setTitle(str);
}

static void srcStatusCB(void *, int code, const char *msg) {
  dlog("[Stream] %s (%d)", msg, code);
}
static void decStatusCB(void *, int code, const char *msg) {
  dg.decErr++;
  if (dg.decErr <= 5 || dg.decErr % 100 == 0) dlog("[Audio] %s (Fehler Nr. %lu)", msg, (unsigned long)dg.decErr);
}

static void closeStream() {
  if (aMp3 && aMp3->isRunning()) aMp3->stop();
  if (aBuf) { delete aBuf; aBuf = nullptr; }
  if (aSrc) { aSrc->close(); delete aSrc; aSrc = nullptr; }
}

static bool openStream(int idx) {
  closeStream();
  if (!aBufMem) { playState = PS_STOPPED; return false; }   // Puffer für Update freigegeben
  setTitle("");
  playState = PS_CONNECTING;
  if (WiFi.status() != WL_CONNECTED) { playState = PS_ERROR; return false; }

  static char url[256];
  bool valid = stationUrl(idx, url, sizeof(url));
  if (!valid) { playState = PS_ERROR; return false; }

  dlog("[Audio] Verbinde: %s\n", url);
  aSrc = new AudioFileSourceICYStream();
  aSrc->RegisterMetadataCB(mdCallback, nullptr);
  aSrc->RegisterStatusCB(srcStatusCB, nullptr);
  if (!aSrc->open(url)) {
    dg.httpErr++;
    dlog("[Audio] Sender nicht erreichbar (HTTP-Fehler), WLAN %d dBm", WiFi.RSSI());
    delete aSrc; aSrc = nullptr;
    playState = PS_ERROR;
    return false;
  }
  aBuf = new RingSource(aSrc, aBufMem, bufSize);
  aBuf->prefill();                                  // erst einige Sekunden vorpuffern
  if (audioReqPending) {                            // inzwischen anderer Sender / Stopp
    closeStream();
    playState = PS_STOPPED;
    return true;
  }
  if (!aMp3->begin(aBuf, aOut)) {
    dlog("[Audio] Decoder-Start fehlgeschlagen");
    closeStream();
    playState = PS_ERROR;
    return false;
  }
  playState = PS_PLAYING;
  dg.starts++;
  dlog("[Audio] laeuft, Puffer %u%%, freier Heap %u KB", (unsigned)bufPct, ESP.getFreeHeap() / 1024);
  return true;
}

static void audioTask(void *) {
  // Puffer so groß wie möglich anlegen, aber Reserve für WLAN/Web lassen
  for (uint32_t sz = STREAM_BUF_MAX; sz >= STREAM_BUF_MIN; sz -= 8 * 1024) {
    if (ESP.getMaxAllocHeap() < sz + 4096 || ESP.getFreeHeap() < sz + HEAP_RESERVE) continue;
    aBufMem = (uint8_t *)malloc(sz);
    if (aBufMem) { bufSize = sz; break; }
  }
  if (!aBufMem) { bufSize = 16 * 1024; aBufMem = (uint8_t *)malloc(bufSize); }
  dlog("[Audio] Stream-Puffer: %u KB (ca. %u s bei 128 kbit/s), freier Heap danach: %u\n",
                bufSize / 1024, bufSize / 16000, ESP.getFreeHeap());
  aOut = new LevelI2S();
  aOut->SetBuffers(I2S_DMA_BUFS, I2S_DMA_BYTES);
  aOut->SetPinout(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
  aOut->SetOutputModeMono(true);
  aOut->SetGain(volToGain(volume));
  aMp3 = new AudioGeneratorMP3a();
  aMp3->RegisterStatusCB(decStatusCB, nullptr);

  int      wantStation = -1;
  uint32_t retryAt = 0;
  uint32_t lastCallUs = 0, busyUs = 0, gapMaxWin = 0, winStart = millis(), lastGapLog = 0;
  bool     beep = false;                       // Weckton (Rechteck 1 kHz: drei Töne, Pause)
  uint32_t beepPos = 0;

  for (;;) {
    // Alle anstehenden Befehle abholen – nur der letzte Senderwunsch zählt
    AudioCmd c;
    int  playReq = -2;                         // -2 = nichts, -1 = stopp
    bool release = false, beepReq = false;
    TickType_t wait = aMp3->isRunning() || beep ? 0 : pdMS_TO_TICKS(50);
    while (xQueueReceive(audioQ, &c, wait) == pdTRUE) {
      wait = 0;
      if (c.type == CMD_VOL)  aOut->SetGain(volToGain(c.arg));
      if (c.type == CMD_PLAY) { playReq = c.arg; beepReq = false; }
      if (c.type == CMD_STOP) { playReq = -1; beepReq = false; }
      if (c.type == CMD_BEEP) { playReq = -1; beepReq = true; }
      if (c.type == CMD_RELEASE) release = true;
    }
    if (beep && (playReq != -2 || release)) { beep = false; aOut->stop(); }
    // Erst NACH dem Abholen zurücksetzen: sonst bricht das Vorpuffern den
    // gerade angeforderten Sender sofort wieder ab (Fehler in 1.6).
    // Liegt inzwischen schon ein neuer Wunsch in der Warteschlange, bleibt das Flag stehen.
    audioReqPending = uxQueueMessagesWaiting(audioQ) > 0;
    if (release) {                             // Firmware-Update: Speicher für WLAN freimachen
      wantStation = -1;
      closeStream();
      if (aOut) aOut->shutdown();
      playState = PS_STOPPED;
      if (aBufMem) { free(aBufMem); aBufMem = nullptr; }
      bufSize = 0; bufPct = 0;
      dlog("[Audio] Puffer freigegeben, freier Heap: %u\n", ESP.getFreeHeap());
    } else if (playReq == -1) {
      wantStation = -1;
      closeStream();
      playState = PS_STOPPED;
    } else if (playReq >= 0) {
      wantStation = playReq;
      if (!openStream(wantStation)) retryAt = millis() + RETRY_MS;
    }
    if (playReq != -2 || release) lastCallUs = 0;
    if (beepReq && !release) {
      aOut->SetRate(44100);
      beep = aOut->begin();
      beepPos = 0;
    }
    if (beep) {
      for (int i = 0; i < 1024; i++) {
        uint32_t t = beepPos % 44100;
        int16_t v = (t < 26460 && t % 8820 < 5292) ? ((t / 22) & 1 ? 9000 : -9000) : 0, smp[2] = { v, v };
        if (!aOut->ConsumeSample(smp)) break;
        beepPos++;
      }
      vTaskDelay(1);
    }

    if (aMp3->isRunning()) {
      uint32_t t0 = micros(), ur = dg.underruns;
      if (lastCallUs && playState == PS_PLAYING) {           // wie lange kam nichts beim Verstärker an?
        uint32_t gap = (t0 - lastCallUs) / 1000;
        if (gap > gapMaxWin) gapMaxWin = gap;
        if (gap >= AUDIO_GAP_MS) {
          dg.gaps++;
          if (millis() - lastGapLog > 10000) {
            lastGapLog = millis();
            dlog("[Audio] Ausgabe %lu ms blockiert -> Aussetzer (Nr. %lu)", (unsigned long)gap, (unsigned long)dg.gaps);
          }
        }
      }
      bool ok = aMp3->loop();
      uint32_t t1 = micros();
      if (dg.underruns == ur) busyUs += t1 - t0;            // Nachpuffern zählt nicht als Last
      lastCallUs = t1;
      if (!ok) {                               // Stream abgerissen
        dg.streamDrops++;
        dlog("[Audio] Stream unterbrochen (WLAN %d dBm)", WiFi.RSSI());
        closeStream();
        playState = PS_ERROR;
        retryAt = millis() + 1000;
        lastCallUs = 0;
      }
      vTaskDelay(1);                           // UI & WLAN Luft lassen
    } else {
      lastCallUs = 0;
    }

    // Messwerte alle 5 s
    uint32_t nowMs = millis();
    dgBeat = nowMs;
    if (nowMs - winStart >= 5000) {
      uint32_t el = nowMs - winStart;
      dg.load = (uint8_t)min<uint32_t>(100, busyUs / (el * 10));
      dg.kbps = (uint16_t)((uint64_t)dgBytes * 8 / el);
      dg.maxGapMs = gapMaxWin;
      dgBytes = 0; busyUs = 0; gapMaxWin = 0; winStart = nowMs;
    }
    // Update-Wächter: kommen 30 s lang keine Daten, neu starten statt ewig zu hängen
    if (otaRunning && otaLastMs && nowMs - otaLastMs > 30000) {
      dlog("[OTA] seit 30 s keine Daten (bei %lu KB) -> Neustart", (unsigned long)(otaBytes / 1024));
      delay(300);
      ESP.restart();
    }

    if (!aMp3->isRunning() && wantStation >= 0 && playState == PS_ERROR &&
               (int32_t)(millis() - retryAt) >= 0) {
      if (!openStream(wantStation)) retryAt = millis() + RETRY_MS;
      lastCallUs = 0;
    }
  }
}

#else  // ================= ESP32-S3: ESP32-audioI2S ================
// Die Bibliothek decodiert in einem eigenen Task (Puffer ~640 KB im PSRAM). Dieser Task hier nimmt
// nur die Befehle der Bedienung entgegen, ruft audio->loop() auf (liefert die Meldungen aus) und
// führt die Messwerte für Diagnose und Anzeigen.
static Audio     *audio = nullptr;
static uint32_t   s3Bitrate = 0;          // bit/s laut Stream bzw. Decoder
static uint32_t   s3ConnectAt = 0;        // Zeitpunkt des letzten Verbindungsaufbaus
static uint32_t   s3PlayAt = 0;           // seit wann gespielt wird (Echtzeit-Messung erst danach)

// Rohdaten vor Lautstärke und Klangregler (32-bit-Abtastwerte, L/R abwechselnd):
// Spitzenpegel und jeder 3. Wert fürs Oszilloskop. Läuft im Task der Bibliothek.
static volatile uint32_t s3Frames = 0;    // ausgegebene Stereo-Frames (Echtzeit-Kontrolle)
static volatile uint32_t s3LastOut = 0;   // micros() der letzten Ausgabe an den Verstärker
void audio_process_raw_samples(int32_t *buff, int16_t n) {
  static uint8_t dec = 0, fdec = 0;
  uint32_t now = micros();
  if (s3LastOut && playState == PS_PLAYING && bufPct > 3) {   // Lücke in der Ausgabe = hörbarer Aussetzer
    uint32_t gap = (now - s3LastOut) / 1000;
    if (gap > dg.maxGapMs) dg.maxGapMs = gap;
    if (gap > AUDIO_GAP_MS) dg.gaps++;
  }
  s3LastOut = now;
  s3Frames += n / 2;
  int32_t pk = lvlPeak;
  for (int i = 0; i + 1 < n; i += 2) {
    int32_t l = buff[i] >> 16, r = buff[i + 1] >> 16;
    int32_t a = l < 0 ? -l : l, b = r < 0 ? -r : r;
    if (b > a) a = b;
    if (a > pk) pk = a;
    lvlAdd(a);
    if (++dec >= 3) { dec = 0; scopeBuf[scopePos++] = (int8_t)(((l + r) / 2) >> 8); }
    if (fdec ^= 1) fftPush((l + r) >> 1);
  }
  lvlPeak = pk;
}

static bool s3LogWorthy(const char *m) {
  if (!m) return false;
  if (millis() - s3ConnectAt < 6000) return true;            // beim Verbinden alles mitschreiben
  return strstr(m, "rror") || strstr(m, "ail") || strstr(m, "imeout") || strstr(m, "efused") ||
         strstr(m, "not ") || strstr(m, "unknown") || strstr(m, "unsupported");
}

static void s3Info(Audio::msg_t m) {
  switch (m.e) {
    case Audio::evt_streamtitle:
      if (m.msg) setTitle(m.msg);
      break;
    case Audio::evt_bitrate:
      if (m.msg) s3Bitrate = strtoul(m.msg, nullptr, 10);
      break;
    case Audio::evt_eof:
      dlog("[Audio] Stream-Ende: %s", m.msg ? m.msg : "");
      break;
    case Audio::evt_spectrum: {
      size_t n = min((size_t)16, m.vec1.size());
      for (size_t i = 0; i < n; i++) specBar[i] = (uint8_t)m.vec1[i];
      for (size_t i = 0; i < n && i < m.vec2.size(); i++) specPk[i] = (uint8_t)m.vec2[i];
      specN = n;
      specAt = millis();
      break;
    }
    case Audio::evt_info:
    case Audio::evt_log:
      if (s3LogWorthy(m.msg)) {
        dlog("[Audio] %.150s", m.msg);
        if (strstr(m.msg, "rror") || strstr(m.msg, "ail")) dg.decErr++;
      }
      break;
    default:
      break;
  }
}

static void applyTone() {
  audio->settings.FREQ_LS_HZ   = 200;    // gleiche Eckfrequenzen wie beim C3
  audio->settings.FREQ_PEAK_HZ = 1000;
  audio->settings.FREQ_HS_HZ   = 4000;
  audio->setTone(eqGain[0], eqGain[1], eqGain[2]);
  audio->settings.IIR_FILTER = eqGain[0] || eqGain[1] || eqGain[2];   // flach = Filter aus, spart Rechenzeit
}

static bool s3Open(int idx) {
  static char url[256];
  bool valid = stationUrl(idx, url, sizeof(url));
  setTitle("");
  s3Bitrate = 0;
  specAt = 0;
  if (!valid) { playState = PS_ERROR; return false; }
  playState = PS_CONNECTING;
  if (WiFi.status() != WL_CONNECTED) { playState = PS_ERROR; return false; }
  dlog("[Audio] Verbinde: %s", url);
  s3ConnectAt = millis();
  if (!audio->connecttohost(url)) {
    dg.httpErr++;
    dlog("[Audio] Sender nicht erreichbar, WLAN %d dBm", WiFi.RSSI());
    playState = PS_ERROR;
    return false;
  }
  playState = PS_BUFFERING;
  dg.starts++;
  return true;
}

// Weckton als kleine WAV-Datei (1 s, 16 kHz, Mono): drei Töne, Pause
#define BEEP_FILE "/wecker.wav"
static void makeBeepFile() {
  const uint32_t N = 16000, bytes = N * 2;
  if (LittleFS.exists(BEEP_FILE)) {
    File e = LittleFS.open(BEEP_FILE, "r");
    bool ok = e && e.size() == bytes + 44;
    if (e) e.close();
    if (ok) return;
  }
  File f = LittleFS.open(BEEP_FILE, "w");
  if (!f) return;
  uint8_t h[44];
  auto u32 = [&](int o, uint32_t v) { for (int i = 0; i < 4; i++) h[o + i] = v >> (8 * i); };
  memcpy(h, "RIFF", 4);      u32(4, 36 + bytes);
  memcpy(h + 8, "WAVEfmt ", 8); u32(16, 16);
  u32(20, 1 | (1UL << 16));                         // PCM, 1 Kanal
  u32(24, N); u32(28, N * 2);
  u32(32, 2 | (16UL << 16));                        // 2 Bytes je Abtastwert, 16 Bit
  memcpy(h + 36, "data", 4); u32(40, bytes);
  f.write(h, 44);
  int16_t b[160];
  for (uint32_t i = 0; i < N; i += 160) {
    for (int k = 0; k < 160; k++) {
      uint32_t t = i + k;
      b[k] = (t < 9600 && t % 3200 < 1920) ? (int16_t)(11000 * sinf(2 * PI * 1000 * t / N)) : 0;
    }
    f.write((uint8_t *)b, sizeof(b));
  }
  f.close();
}

static void audioTask(void *) {
  makeBeepFile();
  if (!psramFound())
    dlog("[Audio] WARNUNG: kein PSRAM! Arduino IDE: Werkzeuge -> PSRAM -> \"QSPI PSRAM\" waehlen");
  audio = new Audio();
  Audio::audio_info_callback = s3Info;
  audio->setPinout(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DOUT);
  // Aufteilung: Kern 0 = WLAN + Decoder-Task der Bibliothek (Standard), Kern 1 = Bedienung/Anzeige
  // und dieser Task (Empfang, TLS). 2.0.2 hatte den Decoder auf Kern 1: dann bekam die Anzeige kaum
  // noch Rechenzeit. Dieser Task ruft audio->loop() bei vollem Puffer nur alle 10 ms auf.
  audio->setVolumeSteps(VOL_MAX);
  // Lautstärke wie beim C3: Amplitude ~ (Stufe/Max)^2, also 40*log10(t) dB.
  // Die Standardkurve der Bibliothek liegt bei Stufe 9 von 20 erst bei -37 dB (viel zu leise).
  audio->setVolumeCurve([](float t) { return t > 0.0f ? 40.0f * log10f(t) : -60.0f; });
  audio->setVolume(volume);
  audio->forceMono(true);                          // der MAX98357A gibt ohnehin (L+R)/2 aus
  audio->setConnectionTimeout(5000, 8000);
  applyTone();
  eqDirty = false;
  dlog("[Audio] ESP32-audioI2S %s, PSRAM %u KB frei", audio->getVersion(), ESP.getFreePsram() / 1024);

  int      want = -1;
  uint32_t retryAt = 0, winStart = millis(), emptySince = 0;
  bool     underrunLogged = false, beep = false;

  for (;;) {
    AudioCmd c;
    int  playReq = -2;
    bool release = false, beepReq = false;
    // Bei gut gefülltem Puffer nur alle 10 ms nachladen: jede Runde liest/entschlüsselt sonst
    // ein paar hundert Byte und verdrängt Daten des Decoders aus dem gemeinsamen Cache.
    // Beim Spielen höchstens alle 5 ms (Puffer unter 40 %) bzw. 10 ms nachladen. loop() liest alles,
    // was im Socket liegt; 2.0.3 lief bei Live-Streams (Puffer bleibt niedrig) 1000-mal pro Sekunde
    // und brauchte dafür ~30 % eines Kerns.
    TickType_t wait = !audio->isRunning() ? pdMS_TO_TICKS(20)
                    : playState != PS_PLAYING ? 0
                    : bufPct > 40 ? pdMS_TO_TICKS(10) : pdMS_TO_TICKS(5);
    while (xQueueReceive(audioQ, &c, wait) == pdTRUE) {
      wait = 0;
      if (c.type == CMD_VOL)  audio->setVolume(c.arg);
      if (c.type == CMD_PLAY) { playReq = c.arg; beepReq = false; }
      if (c.type == CMD_STOP) { playReq = -1; beepReq = false; }
      if (c.type == CMD_BEEP) { playReq = -1; beepReq = true; }
      if (c.type == CMD_RELEASE) release = true;
    }
    if (playReq != -2 || release) { beep = false; emptySince = 0; }
    audioReqPending = uxQueueMessagesWaiting(audioQ) > 0;
    if (eqDirty) { eqDirty = false; applyTone(); }
    audio->settings.SPECTRUM = false;                // Spektrum rechnet die Anzeige selbst (Kern 1), nicht der Decoder

    if (release) {                                   // Firmware-Update
      want = -1;
      audio->stopSong();
      playState = PS_STOPPED;
      bufSize = 0; bufPct = 0;
      dlog("[Audio] gestoppt fuer Update, freier Heap %u", ESP.getFreeHeap());
    } else if (playReq == -1) {
      want = -1;
      audio->stopSong();
      playState = PS_STOPPED;
    } else if (playReq >= 0) {
      want = playReq;
      audio->stopSong();
      if (!s3Open(want)) retryAt = millis() + RETRY_MS;
    }

    if (beepReq && !release) beep = true;
    if (beep && !audio->isRunning()) {               // Datei endlos wiederholen
      if (!audio->connecttoFS(LittleFS, BEEP_FILE)) { dlog("[Wecker] Weckton nicht abspielbar"); beep = false; }
    }

    audio->loop();
    bool run = audio->isRunning();
    if (run) {
      uint32_t sz = audio->getInBufferSize(), filled = audio->inBufferFilled();
      if (sz) { bufSize = sz; bufPct = (uint8_t)((uint64_t)filled * 100 / sz); }
      if (playState == PS_BUFFERING && (audio->getSampleRate() > 0 || s3Bitrate > 0)) {
        playState = PS_PLAYING;
        s3PlayAt = millis();
        audioCodec = audio->getCodecname();
        audioRate  = audio->getSampleRate();
        dlog("[Audio] laeuft: %s, %lu kbit/s, %lu Hz, Puffer %u KB, PSRAM frei %u KB", audio->getCodecname(),
             (unsigned long)((s3Bitrate ? s3Bitrate : audio->getBitRate()) / 1000), (unsigned long)audio->getSampleRate(),
             (unsigned)(sz / 1024), ESP.getFreePsram() / 1024);
      }
      if (playState == PS_PLAYING) {                 // Puffer leergelaufen?
        if (filled < 1024) {
          if (!emptySince) emptySince = millis();
          else if (millis() - emptySince > 500 && !underrunLogged) {
            underrunLogged = true;
            dg.underruns++;
            dlog("[Audio] Puffer leer -> Aussetzer Nr. %lu (WLAN %d dBm)", (unsigned long)dg.underruns, WiFi.RSSI());
          }
          if (emptySince && millis() - emptySince > 10000) {   // Verbindung steht, es kommt aber nichts mehr
            dlog("[Audio] seit 10 s keine Daten -> neu verbinden");
            emptySince = 0; underrunLogged = false;
            dg.streamDrops++;
            audio->stopSong();
            run = false;
            playState = PS_ERROR;
            retryAt = millis();
          }
        } else { emptySince = 0; underrunLogged = false; }
      }
    } else if (want >= 0 && (playState == PS_PLAYING || playState == PS_BUFFERING)) {
      dg.streamDrops++;
      dlog("[Audio] Stream beendet/unterbrochen (WLAN %d dBm)", WiFi.RSSI());
      playState = PS_ERROR;
      retryAt = millis() + 1000;
    }
    if (!run && want >= 0 && playState == PS_ERROR && (int32_t)(millis() - retryAt) >= 0) {
      if (!s3Open(want)) retryAt = millis() + RETRY_MS;
    }

    uint32_t nowMs = millis();
    dgBeat = nowMs;
    if (nowMs - winStart >= 5000) {
      winStart = nowMs;
      uint32_t br = s3Bitrate ? s3Bitrate : (run ? audio->getBitRate() : 0);
      dg.kbps = (uint16_t)(br / 1000);
      // Echtzeit-Kontrolle: ausgegebene Frames gegen die Abtastrate der letzten 5 s
      uint32_t fr = s3Frames; s3Frames = 0;
      uint32_t sr = run ? audio->getSampleRate() : 0;
      bool full = playState == PS_PLAYING && nowMs - s3PlayAt >= 5500;   // Fenster ganz im Spielbetrieb
      uint32_t rt = (sr && full) ? (uint32_t)((uint64_t)fr * 100 / (sr * 5ULL)) : 0;
      if (rt) dg.load = rt > 255 ? 255 : rt;
      if (run && playState == PS_PLAYING) {           // Format/Abtastrate aktuell halten
        audioCodec = audio->getCodecname();
        audioRate  = audio->getSampleRate();
      }
      if (rt && rt < 97 && bufPct > 10)
        dlog("[Audio] Decoder zu langsam: %lu %% Echtzeit, laengste Pause %lu ms, Anzeige %d | CPU %s",
             (unsigned long)rt, (unsigned long)dg.maxGapMs, dispStyle, cpuLine);
      lastMaxGap = dg.maxGapMs;
      dg.maxGapMs = 0;
    }
    if (otaRunning && otaLastMs && nowMs - otaLastMs > 30000) {
      dlog("[OTA] seit 30 s keine Daten (bei %lu KB) -> Neustart", (unsigned long)(otaBytes / 1024));
      delay(300);
      ESP.restart();
    }
    vTaskDelay(1);
  }
}

#endif

// Vor einem Firmware-Update: Stream stoppen und den Puffer freigeben, damit
// WLAN und Flash-Schreiben genug Speicher haben. Wartet höchstens 2 s.
static void releaseAudioForUpdate();

static void audioSend(CmdType t, int arg = 0) {
  AudioCmd c{ t, (int16_t)arg };
  if (t != CMD_VOL) audioReqPending = true;
  xQueueSend(audioQ, &c, 0);
}

static void releaseAudioForUpdate() {
  wantPlay = false;
  bool was = standby;
  standbyDisplay(false);                             // Fortschritt auch bei abgeschaltetem Display zeigen
  if (was) rtcStandby = SB_MAGIC;                    // nach dem Update still bleiben
  audioSend(CMD_RELEASE);
  uint32_t t0 = millis();
  while (bufSize != 0 && millis() - t0 < 2000) delay(10);
  dlog("[OTA] freier Heap vor dem Update: %u (größter Block %u)\n", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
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
                        SCR_WIFI_PASS, SCR_CONTRAST, SCR_SLEEP, SCR_INFO, SCR_PORTAL, SCR_DISP, SCR_EQ, SCR_ALARM };
uint8_t eqRow = 0;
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

const char *MENU_ITEMS[] = { "Senderliste", "WLAN per Handy", "WLAN per Tasten", "Anzeige", "Klang",
                             "Wecker", "Helligkeit", "Schlaf-Timer", "Info", "Standby" };
const int MENU_N = 10;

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
  char c[12]; snprintf(c, sizeof(c), "%d/%d", sel + 1, NUM_STATIONS);   // Sendernummer
  u8g2.drawStr(64 - u8g2.getStrWidth(c) / 2, 63, c);
}

static const char *statusLine() {
  if (pendingStation >= 0)             return "";
  if (playState == PS_CONNECTING)      return "Verbinde ...";
  if (playState == PS_BUFFERING)       { static char b[24]; snprintf(b, sizeof(b), "Puffere %u %%", bufPct); return b; }
  if (playState == PS_ERROR)           return WiFi.status() == WL_CONNECTED ? "Sender nicht erreichbar" : "Kein WLAN";
  if (playState == PS_STOPPED)         return "Gestoppt";
  return titleCopy;
}

static const char *curName() {
  if (tempOn && pendingStation < 0) return tempSt.name.c_str();
  int shown = pendingStation >= 0 ? pendingStation : curStation;
  return shown < NUM_STATIONS ? stations[shown].name.c_str() : "-";
}

// Text der Laufzeile: beim klassischen Stil nur der Titel (der Sendername steht groß darüber),
// bei den animierten Stilen "Sender · Titel", weil oben die Statuszeile mit Uhr steht.
static const char *rowText() {
  if (dispStyle == 0 || pendingStation >= 0 || playState != PS_PLAYING) return statusLine();
  static char b[220];
  if (titleCopy[0]) snprintf(b, sizeof(b), "%s \xC2\xB7 %s", curName(), titleCopy);
  else              strlcpy(b, curName(), sizeof(b));
  return b;
}

// Statuszeile für alle Anzeigen: Uhrzeit, Datum, Schlaf-Timer, WLAN-Stärke
static void drawStatusBar() {
  static const char *WD[7] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" };
  struct tm t;
  char tb[8] = "--:--", db[12] = "";
  if (getLocalTime(&t, 0) && t.tm_year >= 120) {
    snprintf(tb, sizeof(tb), "%02d:%02d", t.tm_hour, t.tm_min);
    snprintf(db, sizeof(db), "%s %02d.%02d.", WD[t.tm_wday % 7], t.tm_mday, t.tm_mon + 1);
  }
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(0, 8, tb);
  u8g2.setFont(u8g2_font_5x8_tf);
  u8g2.drawStr(36, 8, db);
  if (sleepAt) { u8g2.setFont(u8g2_font_4x6_tf); u8g2.drawStr(84, 7, "Zz"); }
  if (al.on) {                                         // kleine Glocke = Wecker gestellt
    u8g2.drawPixel(96, 1); u8g2.drawHLine(95, 2, 3); u8g2.drawBox(94, 3, 5, 3);
    u8g2.drawHLine(93, 6, 7); u8g2.drawPixel(96, 8);
  }
  if (WiFi.status() == WL_CONNECTED) {                 // Signal in dBm klein neben den Balken
    char r[6]; snprintf(r, sizeof(r), "%d", WiFi.RSSI());
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawStr(114 - u8g2.getStrWidth(r), 7, r);
  }
  drawWifiIcon(116, 9);
}

// Lauftext-Zeile (nutzt scrollX aus loop())
static void drawTitleRow(int yTop, int yBase) {
  u8g2.setFont(u8g2_font_6x10_tf);
  const char *line = rowText();
  int tw = u8g2.getUTF8Width(line);
  u8g2.setClipWindow(0, yTop, 127, yBase + 2);
  if (tw <= 128) u8g2.drawUTF8((128 - tw) / 2, yBase, line);
  else {
    u8g2.drawUTF8(-scrollX, yBase, line);
    u8g2.drawUTF8(-scrollX + tw + 24, yBase, line);
  }
  u8g2.setMaxClipWindow();
}

static void drawNameSmall(int y) {
  u8g2.setFont(u8g2_font_6x10_tf);
  const char *nm = curName();
  int w = u8g2.getUTF8Width(nm);
  if (w > 128) { u8g2.setFont(u8g2_font_5x8_tf); w = u8g2.getUTF8Width(nm); }
  u8g2.drawUTF8(max(0, (128 - w) / 2), y, nm);
}

// Lautstärke-Balken unten (für alle Stile), true = gezeichnet
static bool drawVolumeBar() {
  if (millis() >= volShownUntil) return false;
  u8g2.setDrawColor(0); u8g2.drawBox(0, 52, 128, 12); u8g2.setDrawColor(1);
  u8g2.drawFrame(6, 53, 116, 10);
  u8g2.drawBox(8, 55, 112 * volume / VOL_MAX, 6);
  return true;
}

// Pegel 0..1 aus dem Audio-Task, mit Rückfall wie bei einem Zeigerinstrument
static float audioLevel() {
  static float lvl = 0;
  int32_t p = lvlPeak;
  lvlPeak = 0;
  float x = playState == PS_PLAYING ? p / 32768.0f : 0;
  lvl = x > lvl ? x : lvl * 0.88f;
  return lvl;
}

// ---- Stil 1: analoges VU-Meter
// Schnelle Winkelfunktionen über eine Tabelle (1024 Stützstellen, für Grafik genau genug)
static float sinTab[1024];
static bool  sinTabOk = false;
static float fsin(float x) {
  if (!sinTabOk) { for (int i = 0; i < 1024; i++) sinTab[i] = sinf(i * 2 * PI / 1024); sinTabOk = true; }
  int i = (int)lrintf(x * (1024 / (2 * PI)));
  return sinTab[i & 1023];
}
static float fcos(float x) { return fsin(x + PI / 2); }

// Mittelwert-Pegel seit dem letzten Aufruf in dBFS (VU-Meter, Magisches Auge, Lautsprecher)
static float avgLevelDb() {
  audioLevel();                                    // Spitzenwert zurücksetzen
  uint32_t c = lvlCnt, sm = lvlSum;
  lvlSum = 0; lvlCnt = 0;
  float m = (playState == PS_PLAYING && c) ? (float)sm / c / 32768.0f : 0;
  return m > 0.00003f ? 20.0f * log10f(m) : -90;
}
// Spitzenpegel 0..1 (-36..0 dBFS)
static float peakLevel01() {
  float l = audioLevel();
  return l > 0.0001f ? constrain((20.0f * log10f(l) + 36.0f) / 36.0f, 0.0f, 1.0f) : 0;
}
// Schlag-Erkennung: Pegel deutlich über seinem gleitenden Mittel
struct Beat {
  float avg = 0.1f, amp = 0;
  uint32_t last = 0;
  bool step(float v, uint32_t gap) {
    avg += (v - avg) * 0.05f;
    amp += (v - amp) * 0.3f;
    uint32_t n = millis();
    if (playState == PS_PLAYING && v > avg * 1.15f + 0.04f && n - last > gap) { last = n; return true; }
    return false;
  }
};

// ---- Eigene Frequenzanalyse: 256-Punkt-FFT über die letzten ~12 ms (22 kHz, Hann-Fenster),
// 32 Bänder (unten je ein FFT-Bin à 86 Hz, oben logarithmisch bis 11 kHz). Läuft in der
// Anzeige-Schleife, also auf dem Kern ohne Decoder. Füllt spec32 sowie specBar/specPk (16 Bänder).
float spec32[32];
static void spectrumUpdate() {
  const int N = 256;
  static float re[N], im[N], win[N], cs[N / 2], sn[N / 2];
  static uint8_t brv[N];
  static int edge[33];
  static float pk[16];
  static uint8_t hold[16];
  static bool init = false;
  if (!init) {
    init = true;
    for (int i = 0; i < N; i++) {
      win[i] = 0.5f - 0.5f * cosf(2 * PI * i / (N - 1));
      uint8_t b = 0;
      for (int k = 0; k < 8; k++) if (i & (1 << k)) b |= 1 << (7 - k);
      brv[i] = b;
    }
    for (int i = 0; i < N / 2; i++) { cs[i] = cosf(2 * PI * i / N); sn[i] = -sinf(2 * PI * i / N); }
    edge[0] = 1;
    for (int k = 1; k <= 32; k++) edge[k] = max((int)lrintf(powf(128.0f, k / 32.0f)), edge[k - 1] + 1);
    for (int k = 0; k <= 32; k++) edge[k] = min(edge[k], 128 - (32 - k));
    edge[32] = 128;
  }
  bool playing = playState == PS_PLAYING;
  if (playing) {
    uint16_t end = fftPos;
    for (int i = 0; i < N; i++) { int j = brv[i]; re[j] = fftRing[(end - N + i) & 511] * win[i]; im[j] = 0; }
    for (int len = 2; len <= N; len <<= 1) {
      int half = len >> 1, step = N / len;
      for (int i = 0; i < N; i += len)
        for (int k = 0; k < half; k++) {
          float wr = cs[k * step], wi = sn[k * step];
          int a = i + k, b = a + half;
          float tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
          re[b] = re[a] - tr; im[b] = im[a] - ti;
          re[a] += tr;        im[a] += ti;
        }
    }
  }
  for (int k = 0; k < 32; k++) {
    float v = 0;
    if (playing) {
      float p = 0;
      for (int b = edge[k]; b < edge[k + 1]; b++) p += re[b] * re[b] + im[b] * im[b];
      // Vollaussteuerung (Sinus 0 dBFS) ~126 dB; Anzeige 50 dB tief, Höhen etwas angehoben
      float db = 10.0f * log10f(p + 1.0f) + k * 0.35f;
      v = constrain((db - 72.0f) / 50.0f, 0.0f, 1.0f);
    }
    spec32[k] = v > spec32[k] ? v : max(v, spec32[k] - 0.07f);
  }
  for (int i = 0; i < 16; i++) {
    float v = max(spec32[2 * i], spec32[2 * i + 1]);
    if (v >= pk[i]) { pk[i] = v; hold[i] = 8; }
    else if (hold[i]) hold[i]--;
    else pk[i] = max(0.0f, pk[i] - 0.03f);
    specBar[i] = (uint8_t)(v * 255);
    specPk[i] = (uint8_t)(pk[i] * 255);
  }
  specN = 16;
  specAt = millis();
}

static void drawVU() {
  drawStatusBar();
  static float needle = 0;
  // Wie ein echtes VU-Meter: Mittelwert statt Spitze. Spitzen von Radiomusik liegen fast immer
  // knapp unter 0 dBFS (Zeiger klebt oben), der Mittelwert schwankt mit der Musik.
  float db = avgLevelDb() + 8.0f;                                  // 0 VU = Mittelwert -8 dBFS
  float target = constrain((db + 30.0f) / 33.0f, 0.0f, 1.0f);     // -30 dB .. +3 dB
  needle += (target - needle) * (target > needle ? 0.6f : 0.3f);   // flink, aber ohne Zittern
  const int cx = 64, cy = 92, r = 78;
  u8g2.drawFrame(0, 11, 128, 53);
  // Skala: 11 Striche von -30 dB bis +3 dB (3,3 dB je Strich), roter Bereich ab 0 dB dicker
  static const char *LBL[11] = { "-30", 0, 0, "-20", 0, 0, "-10", 0, 0, "0", "+3" };
  u8g2.setFont(u8g2_font_4x6_tf);
  for (int i = 0; i <= 10; i++) {
    float a = (-48 + i * 9.6f) * PI / 180, sa = sinf(a), ca = cosf(a);
    int len = LBL[i] ? 6 : 3;
    for (int w = 0; w < (i >= 9 ? 3 : 1); w++)
      u8g2.drawLine(cx + (r - len) * sa + w, cy - (r - len) * ca, cx + r * sa + w, cy - r * ca);
    if (LBL[i]) {
      int lx = cx + (r - 13) * sa, ly = cy - (r - 13) * ca;
      u8g2.drawStr(lx - u8g2.getStrWidth(LBL[i]) / 2, ly + 3, LBL[i]);
    }
  }
  u8g2.setClipWindow(2, 54, 52, 62);                 // Sendername klein unten links
  u8g2.drawUTF8(3, 61, curName());
  u8g2.setMaxClipWindow();
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(57, 54, "VU");
  float a = (-48 + needle * 96) * PI / 180;
  u8g2.drawLine(cx, 63, cx + (r - 2) * sinf(a), cy - (r - 2) * cosf(a));
  u8g2.drawLine(cx + 1, 63, cx + 1 + (r - 2) * sinf(a), cy - (r - 2) * cosf(a));
  u8g2.drawDisc(cx, 63, 4);
  drawVolumeBar();
}

// ---- Stil 2: Equalizer-Balken (folgen dem Pegel, jede Frequenzgruppe tanzt etwas anders)
static void drawEQ() {
  drawStatusBar();
  if (specN && millis() - specAt < 600) {            // echtes Spektrum (ESP32-S3)
    int n = specN, w = 128 / n;
    for (int i = 0; i < n; i++) {
      int x = (128 - n * w) / 2 + i * w, hh = specBar[i] * 38 / 255, py = 50 - specPk[i] * 38 / 255;
      for (int y = 50; y > 50 - hh; y -= 3) u8g2.drawBox(x, y - 1, w - 2, 2);
      u8g2.drawHLine(x, py - 1, w - 2);
    }
    if (!drawVolumeBar()) drawTitleRow(52, 62);
    return;
  }
  const int N = 16;
  static float h[N], pk[N];
  static uint8_t pkHold[N];
  float l = audioLevel();
  float base = l > 0.0001f ? constrain((20.0f * log10f(l) + 36.0f) / 36.0f, 0.0f, 1.0f) : 0;
  for (int i = 0; i < N; i++) {
    float shape = 1.0f - fabsf(i - 4.5f) / 16.0f;                     // Bass etwas kräftiger
    float v = base * shape * (0.55f + (esp_random() % 1000) / 2200.0f);
    h[i] = v > h[i] ? v : h[i] * 0.8f;
    if (h[i] >= pk[i]) { pk[i] = h[i]; pkHold[i] = 6; }
    else if (pkHold[i]) pkHold[i]--;
    else pk[i] = max(0.0f, pk[i] - 0.04f);
    int x = 2 + i * 8, hh = (int)(h[i] * 38), py = 50 - (int)(pk[i] * 38);
    for (int y = 50; y > 50 - hh; y -= 3) u8g2.drawBox(x, y - 1, 6, 2);   // Segmente
    u8g2.drawHLine(x, py - 1, 6);
  }
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}

// ---- Stil 3: Oszilloskop (echte Wellenform, Triggerung auf steigenden Nulldurchgang)
static void drawScope() {
  drawStatusBar();
  const int Y0 = 13, HH = 38, CY = Y0 + HH / 2;
  u8g2.drawFrame(0, Y0 - 2, 128, HH + 4);
  for (int x = 8; x < 128; x += 16) u8g2.drawPixel(x, CY);          // Mittellinie gepunktet
  static int8_t buf[256];
  uint8_t end = scopePos;
  for (int i = 0; i < 256; i++) buf[i] = playState == PS_PLAYING ? scopeBuf[(uint8_t)(end + i)] : 0;
  int start = 0;
  for (int i = 1; i < 120; i++) if (buf[i - 1] < 0 && buf[i] >= 0) { start = i; break; }
  int mx = 1;
  for (int i = 0; i < 126; i++) mx = max(mx, abs((int)buf[start + i]));
  static float gain = 1;
  float g = constrain(100.0f / mx, 1.0f, 6.0f);                      // leise Stellen etwas verstärken
  gain += (g - gain) * 0.2f;
  int py = CY;
  for (int x = 0; x < 126; x++) {
    int y = CY - (int)(buf[start + x] * gain * (HH / 2 - 1) / 128);
    y = constrain(y, Y0, Y0 + HH - 1);
    if (x) u8g2.drawLine(x, py, x + 1, y);
    py = y;
  }
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}

// ---- Stil 4: Welle (drei Sinuskurven, Höhe und Tempo folgen dem Pegel)
static void drawWave() {
  drawStatusBar();
  static float ph1 = 0, ph2 = 0, ph3 = 0, amp = 0;
  float l = audioLevel();
  float v = l > 0.0001f ? constrain((20.0f * log10f(l) + 36.0f) / 36.0f, 0.0f, 1.0f) : 0;
  amp += (v - amp) * 0.35f;
  ph1 += 0.25f + amp * 0.5f; ph2 -= 0.17f + amp * 0.3f; ph3 += 0.09f + amp * 0.2f;
  const int CY = 31, A = 18;
  for (int k = 0; k < 3; k++) {
    float f = k == 0 ? 0.075f : (k == 1 ? 0.12f : 0.045f);
    float ph = k == 0 ? ph1 : (k == 1 ? ph2 : ph3);
    float a = A * amp * (k == 0 ? 1.0f : (k == 1 ? 0.6f : 0.8f)) + 1.0f;
    int py = CY;
    for (int x = 0; x < 128; x += 2) {
      float env = sinf(PI * x / 127.0f);                               // zu den Rändern flacher
      int y = CY - (int)(a * env * sinf(x * f + ph));
      if (x) { if (k == 1) { if ((x / 2) % 2) u8g2.drawLine(x - 2, py, x, y); } else u8g2.drawLine(x - 2, py, x, y); }
      py = y;
    }
  }
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}


// ---- Stil 5: Klangfigur. Wie Staub (Eisenfeilspäne, Sand) auf einer schwingenden Platte:
// ~320 Körnchen werden umso stärker gerüttelt, je heftiger die Platte an ihrer Stelle schwingt,
// und sammeln sich deshalb auf den Knotenlinien der stehenden Welle (Chladni-Figur).
// Bei einem kräftigen Schlag der Musik (frühestens nach 5 s, spätestens nach 10 s) wechselt die Form.
static void drawFigure() {
  drawStatusBar();
  const int N = 320, X0 = 1, X1 = 126, Y0 = 12, Y1 = 50;
  static float px[N], py[N];
  static bool init = false;
  static uint32_t rs = 0x9E3779B9u, lastMode = 0;
  static float avg = 0.1f, amp = 0;
  static uint8_t mode = 0;
  // nur Formen, die auf 128 x 38 Punkten klar erkennbar bleiben (höhere Moden werden zu dicht)
  static const uint8_t MODES[][2] = { {1,2}, {2,3}, {1,4}, {3,4}, {1,3}, {1,5}, {2,4}, {2,5} };
  const int NM = sizeof(MODES) / 2;
  auto rnd = [&]() { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xFFFF) / 65535.0f; };
  if (!init) {
    init = true;
    for (int i = 0; i < N; i++) { px[i] = X0 + rnd() * (X1 - X0); py[i] = Y0 + rnd() * (Y1 - Y0); }
  }
  uint32_t now = millis();
  float l = audioLevel();
  float v = l > 0.0001f ? constrain((20.0f * log10f(l) + 36.0f) / 36.0f, 0.0f, 1.0f) : 0;
  avg += (v - avg) * 0.05f;
  amp += (v - amp) * 0.3f;
  bool playing = playState == PS_PLAYING;
  if (playing && ((v > avg * 1.15f + 0.04f && now - lastMode > 5000) || now - lastMode > 10000)) {
    mode = (mode + 1 + esp_random() % (NM - 1)) % NM;   // neue Figur, nie dieselbe
    lastMode = now;
  }
  const float n = MODES[mode][0] * PI, m = MODES[mode][1] * PI;
  const float shake = playing ? 0.4f + amp * 3.2f : 0.0f;
  for (int i = 0; i < N; i++) {
    {
      float u = (px[i] - X0) / (X1 - X0), w = (py[i] - Y0) / (float)(Y1 - Y0);
      // Tabellen statt cosf/sinf: der C3 hat keine Gleitkomma-Einheit (320 Körnchen x 8 Winkel je Bild)
      float cnu = fcos(n * u), cmu = fcos(m * u), cnw = fcos(n * w), cmw = fcos(m * w);
      float f = cnu * cmw - cmu * cnw;                 // Auslenkung der Platte an dieser Stelle
      // Gradient in Pixeln; ein halber Newton-Schritt Richtung Knotenlinie (dort ist es ruhig)
      float gx = (-n * fsin(n * u) * cmw + m * fsin(m * u) * cnw) / (X1 - X0);
      float gy = (-m * cnu * fsin(m * w) + n * cmu * fsin(n * w)) / (float)(Y1 - Y0);
      float g2 = gx * gx + gy * gy + 1e-4f;
      float sx = -0.5f * f * gx / g2, sy = -0.5f * f * gy / g2;
      float lim = 3.0f, len = sqrtf(sx * sx + sy * sy);
      if (len > lim) { sx *= lim / len; sy *= lim / len; }
      if (playing) { px[i] += sx; py[i] += sy; }
      // Rütteln: lauter = Körnchen springen weiter von den Linien weg
      float j = playing ? 0.35f + amp * amp * 1.0f + fabsf(f) * shake * 0.5f : 0.0f;
      px[i] += (rnd() - 0.5f) * 2.0f * j * 1.5f;
      py[i] += (rnd() - 0.5f) * 2.0f * j * 0.6f;
      if (px[i] < X0) px[i] = 2 * X0 - px[i]; else if (px[i] > X1) px[i] = 2 * X1 - px[i];
      if (py[i] < Y0) py[i] = 2 * Y0 - py[i]; else if (py[i] > Y1) py[i] = 2 * Y1 - py[i];
    }
    u8g2.drawPixel((int)px[i], (int)py[i]);
  }
  u8g2.drawFrame(0, Y0 - 1, 128, Y1 - Y0 + 3);        // Rand der Platte
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}

// ---- Stil 6: Magisches Auge. Die grün leuchtende Abstimmanzeige alter Röhrenradios: der dunkle
// Schattenfächer schließt sich, je kräftiger das Signal (hier: der Mittelwert der Musik).
static void drawEye() {
  drawStatusBar();
  const int cx = 64, cy = 31, R = 18;
  static float open = 0;
  float db = avgLevelDb();                              // erst lesen: constrain() ist ein Makro
  float target = constrain((db + 30.0f) / 26.0f, 0.0f, 1.0f);
  open += (target - open) * (target > open ? 0.55f : 0.2f);
  u8g2.drawCircle(cx, cy, R + 2);                       // Fassung
  u8g2.drawDisc(cx, cy, R);                             // Leuchtschirm
  u8g2.setDrawColor(0);
  float ha = (3.0f + 80.0f * (1.0f - open)) * PI / 180; // halber Schattenwinkel oben und unten
  for (int side = 0; side < 2; side++) {
    float base = side ? PI : 0;
    for (float a = -ha; a < ha; a += 0.1f) {
      float b = min(a + 0.1f, ha);
      u8g2.drawTriangle(cx, cy,
        cx + (int)lrintf((R + 1) * sinf(base + a)), cy - (int)lrintf((R + 1) * cosf(base + a)),
        cx + (int)lrintf((R + 1) * sinf(base + b)), cy - (int)lrintf((R + 1) * cosf(base + b)));
    }
  }
  for (int a = 0; a < 360; a += 30) {                   // feine Segmente im Leuchtschirm
    float r = a * PI / 180;
    u8g2.drawLine(cx + (int)(8 * cosf(r)), cy + (int)(8 * sinf(r)), cx + (int)(R * cosf(r)), cy + (int)(R * sinf(r)));
  }
  u8g2.drawDisc(cx, cy, 6);                             // Abdeckkappe in der Mitte
  u8g2.setDrawColor(1);
  u8g2.drawCircle(cx, cy, 6);
  u8g2.setFont(u8g2_font_4x6_tf);                       // Beschriftung wie auf einer Röhrenradio-Front
  u8g2.drawStr(4, 28, "ABSTIMM-");
  u8g2.drawStr(4, 35, "ANZEIGE");
  u8g2.drawStr(96, 28, "EM 84");
  char pc[8]; snprintf(pc, sizeof(pc), "%3d %%", (int)(open * 100));
  u8g2.drawStr(96, 35, pc);
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}

// ---- Stil 7: Kassette. Spulen drehen sich, das Band wandert in 10 Minuten von links nach rechts
// (danach "Seite B"), Zählwerk läuft, Pegelstreifen auf dem Etikett.
static void drawCassette() {
  drawStatusBar();
  static float ang = 0; static uint32_t lastMs = 0, t0 = 0;
  uint32_t now = millis();
  float dt = lastMs ? constrain((now - lastMs) / 1000.0f, 0.0f, 0.3f) : 0; lastMs = now;
  bool playing = playState == PS_PLAYING;
  if (!t0) t0 = now;
  float prog = ((now - t0) % 600000UL) / 600000.0f;     // 10 min je Seite
  float rl = 12 - 6 * prog, rr = 6 + 6 * prog;          // Bandwickel links/rechts
  const int lx = 40, rx = 88, cy = 29;
  if (playing) ang += dt * 5.0f;                        // Drehwinkel (Wickel innen schneller)
  u8g2.drawRFrame(8, 11, 112, 41, 4);                   // Gehäuse
  u8g2.drawLine(30, 51, 35, 45); u8g2.drawLine(35, 45, 93, 45); u8g2.drawLine(93, 45, 98, 51);
  u8g2.drawDisc(46, 48, 1); u8g2.drawDisc(82, 48, 1);   // Führungslöcher
  u8g2.drawCircle(12, 15, 1); u8g2.drawCircle(115, 15, 1); u8g2.drawCircle(12, 47, 1); u8g2.drawCircle(115, 47, 1);
  u8g2.drawRFrame(13, 13, 102, 30, 2);                  // Etikett
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.setClipWindow(15, 13, 72, 21);
  u8g2.drawUTF8(16, 19, curName());
  u8g2.setMaxClipWindow();
  float v = peakLevel01();                              // Pegelstreifen oben rechts
  int pw = (int)(v * 36);
  u8g2.drawFrame(75, 15, 38, 4);
  if (pw > 0) u8g2.drawBox(76, 16, pw, 2);
  u8g2.drawStr(16, 41, ((now - t0) / 600000UL) % 2 ? "B" : "A");   // Seite
  char cnt[6]; snprintf(cnt, sizeof(cnt), "%03u", (unsigned)(((now - t0) / 1000) % 1000));
  u8g2.drawStr(100, 41, cnt);
  // Sichtfenster mit den Wickeln
  const int wx0 = 24, wx1 = 104, wy0 = 22, wy1 = 37;
  u8g2.drawFrame(wx0 - 1, wy0 - 1, wx1 - wx0 + 2, wy1 - wy0 + 2);
  u8g2.setClipWindow(wx0, wy0, wx1, wy1);
  const int cxs[2] = { lx, rx }; const float rs[2] = { rl, rr };
  for (int k = 0; k < 2; k++) {
    int x = cxs[k];
    u8g2.drawDisc(x, cy, (int)rs[k]);                    // Bandwickel
    u8g2.setDrawColor(0); u8g2.drawDisc(x, cy, 4); u8g2.setDrawColor(1);
    u8g2.drawCircle(x, cy, 4);                           // Spulenkern
    float a0 = ang * (8.0f / rs[k]) + k;                 // kleiner Wickel dreht schneller
    for (int z = 0; z < 6; z++) {                        // Mitnehmerzähne
      float a = a0 + z * PI / 3;
      u8g2.drawLine(x + (int)lrintf(2 * cosf(a)), cy + (int)lrintf(2 * sinf(a)),
                    x + (int)lrintf(4 * cosf(a)), cy + (int)lrintf(4 * sinf(a)));
    }
  }
  u8g2.setMaxClipWindow();
  if (!drawVolumeBar()) drawTitleRow(53, 62);
}

// ---- Stil 8: Lautsprecher. Die Membran pumpt mit dem Pegel nach vorn, bei Schlägen laufen
// Schallwellen als Ringe nach außen.
static void drawSpeaker() {
  drawStatusBar();
  const int cx = 64, cy = 31;
  static Beat bt;
  static float pump = 0;
  static float ringR[6]; static int nRing = 0;
  static uint32_t lastMs = 0;
  uint32_t now = millis();
  float dt = lastMs ? constrain((now - lastMs) / 1000.0f, 0.0f, 0.3f) : 0; lastMs = now;
  float db = avgLevelDb();                              // erst lesen: constrain() ist ein Makro
  float target = constrain((db + 28.0f) / 22.0f, 0.0f, 1.0f);
  pump += (target - pump) * (target > pump ? 0.7f : 0.35f);
  if (bt.step(peakLevel01(), 250) && nRing < 6) ringR[nRing++] = 20;
  u8g2.setClipWindow(0, 11, 127, 51);
  for (int i = 0; i < nRing; ) {                          // Schallwellen (in die Breite gezogen)
    ringR[i] += dt * 55.0f;
    if (ringR[i] > 90) { ringR[i] = ringR[--nRing]; continue; }
    int r = (int)ringR[i];
    u8g2.drawEllipse(cx, cy, r * 3 / 2, r, U8G2_DRAW_ALL);
    if (ringR[i] < 45) u8g2.drawEllipse(cx, cy, r * 3 / 2 + 2, r + 1, U8G2_DRAW_ALL);
    i++;
  }
  u8g2.setMaxClipWindow();
  u8g2.setDrawColor(0); u8g2.drawDisc(cx, cy, 21); u8g2.setDrawColor(1);
  u8g2.drawCircle(cx, cy, 21);                           // Korb
  u8g2.drawCircle(cx, cy, 19);                           // Sicke
  for (int k = 0; k < 4; k++) {                          // Schrauben
    float a = PI / 4 + k * PI / 2;
    u8g2.drawPixel(cx + (int)(20 * cosf(a)), cy + (int)(20 * sinf(a)));
  }
  int p = (int)lrintf(pump * 3);                         // Membran kommt näher = wird größer
  u8g2.drawCircle(cx, cy, 15 + p / 2);
  u8g2.drawCircle(cx, cy, 11 + p);
  u8g2.drawDisc(cx, cy, 5 + p);                          // Staubschutzkappe
  u8g2.setDrawColor(0); u8g2.drawPixel(cx - 2, cy - 2); u8g2.drawPixel(cx - 1, cy - 2); u8g2.setDrawColor(1);
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}

// ---- Stil 9: Sternenflug. Sterne kommen aus der Tiefe auf einen zu; Tempo nach Pegel,
// bei Schlägen ein Warp-Stoß mit langen Lichtstreifen.
static void drawStars() {
  drawStatusBar();
  struct Star { float x, y, z; };
  const int N = 70, cx = 64, cy = 31;
  static Star st[N];
  static bool init = false;
  static Beat bt;
  static float warp = 0;
  static uint32_t lastMs = 0;
  auto fresh = [](Star &s, bool far) {
    s.x = ((int)(esp_random() % 2001) - 1000) / 1000.0f;
    s.y = ((int)(esp_random() % 2001) - 1000) / 1000.0f;
    s.z = far ? 1.0f : 0.05f + (esp_random() % 950) / 1000.0f;
  };
  if (!init) { init = true; for (int i = 0; i < N; i++) fresh(st[i], false); }
  uint32_t now = millis();
  float dt = lastMs ? constrain((now - lastMs) / 1000.0f, 0.0f, 0.3f) : 0; lastMs = now;
  float v = peakLevel01();
  if (bt.step(v, 400)) warp = 1.0f;
  warp *= 0.85f;
  float speed = playState == PS_PLAYING ? 0.12f + bt.amp * 0.6f + warp * 1.6f : 0.04f;
  u8g2.setClipWindow(0, 11, 127, 51);
  for (int i = 0; i < N; i++) {
    float pz = st[i].z;
    st[i].z -= speed * dt;
    if (st[i].z <= 0.03f) { fresh(st[i], true); continue; }
    int x = cx + (int)(st[i].x / st[i].z * 30), y = cy + (int)(st[i].y / st[i].z * 14);
    if (x < -10 || x > 138 || y < 0 || y > 62) { fresh(st[i], true); continue; }
    int px = cx + (int)(st[i].x / pz * 30), py = cy + (int)(st[i].y / pz * 14);
    bool in = px >= 0 && px < 128 && py >= 11 && py <= 51 && x >= 0 && x < 128 && y >= 11 && y <= 51;
    if (speed > 0.45f && in) u8g2.drawLine(px, py, x, y); // Lichtstreifen (nur ganz im Bild: keine negativen Koordinaten)
    else if (st[i].z < 0.25f) u8g2.drawBox(x, y, 2, 2);   // nahe Sterne größer
    else u8g2.drawPixel(x, y);
  }
  u8g2.setMaxClipWindow();
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}

// ---- Stil 10: Wasserfall. Das Spektrum läuft von oben nach unten durch (oben = jetzt, unten
// ~3 s alt); Helligkeit als gerastertes Muster. Bass links, Höhen rechts.
static void drawWaterfall() {
  drawStatusBar();
  const int H = 40, Y0 = 11;
  static uint8_t hist[H][32];
  static uint8_t head = 0;
  static const uint8_t BAYER[4][4] = { {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5} };
  head = (head + 1) % H;
  for (int k = 0; k < 32; k++) hist[head][k] = (uint8_t)(spec32[k] * 16.9f);
  for (int r = 0; r < H; r++) {
    const uint8_t *row = hist[(head + H - r) % H];
    int y = Y0 + r;
    for (int x = 0; x < 128; x++) if (row[x >> 2] > BAYER[y & 3][x & 3]) u8g2.drawPixel(x, y);
  }
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}

// ---- Stil 11: Kreis-Spektrum. 32 Strahlen um ein Oval, gespiegelt (Bass oben, Höhen unten),
// mit Spitzenpunkten; in der Mitte die Uhrzeit.
static void drawCircleSpec() {
  drawStatusBar();
  const int cx = 64, cy = 31;
  const float rx = 22, ry = 10;
  u8g2.setClipWindow(0, 11, 127, 51);
  for (int k = 0; k < 32; k++) {
    int band = k < 16 ? k : 31 - k;                      // links und rechts gespiegelt
    float a = -PI / 2 + (k + 0.5f) * 2 * PI / 32;
    float ca = cosf(a), sa = sinf(a);
    float l = specBar[band] / 255.0f, p = specPk[band] / 255.0f;
    int x0 = cx + (int)lrintf(ca * (rx + 2)), y0 = cy + (int)lrintf(sa * (ry + 1));
    int x1 = cx + (int)lrintf(ca * (rx + 2 + l * 38)), y1 = cy + (int)lrintf(sa * (ry + 1 + l * 9));
    u8g2.drawLine(x0, y0, x1, y1);
    if (fabsf(ca) > 0.3f) u8g2.drawLine(x0, y0 + 1, x1, y1 + 1);   // seitliche Strahlen kräftiger
    u8g2.drawPixel(cx + (int)lrintf(ca * (rx + 4 + p * 38)), cy + (int)lrintf(sa * (ry + 2 + p * 9)));
  }
  u8g2.setMaxClipWindow();
  u8g2.drawEllipse(cx, cy, (int)rx, (int)ry, U8G2_DRAW_ALL);
  struct tm t; char tb[8] = "--:--";
  if (getLocalTime(&t, 0) && t.tm_year >= 120) snprintf(tb, sizeof(tb), "%02d:%02d", t.tm_hour, t.tm_min);
  u8g2.setFont(u8g2_font_6x10_tf);
  u8g2.drawStr(cx - u8g2.getStrWidth(tb) / 2, cy + 4, tb);
  if (!drawVolumeBar()) drawTitleRow(52, 62);
}

static void drawClassic();
static void drawRadio() {
  if (pendingStation >= 0 || dispStyle == 0) { drawClassic(); return; }   // beim Senderwechsel immer die Skala
  if (dispStyle == 2 || dispStyle == 10 || dispStyle == 11) spectrumUpdate();
  switch (dispStyle) {
    case 1: drawVU(); break;
    case 2: drawEQ(); break;
    case 3: drawScope(); break;
    case 4: drawWave(); break;
    case 5: drawFigure(); break;
    case 6: drawEye(); break;
    case 7: drawCassette(); break;
    case 8: drawSpeaker(); break;
    case 9: drawStars(); break;
    case 10: drawWaterfall(); break;
    default: drawCircleSpec(); break;
  }
}

static void setDispStyle(int s) {
  s = constrain(s, 0, DISP_N);
  dispAuto = s == DISP_N;                          // letzter Eintrag: Automatisch
  if (dispAuto) nextAutoStyle(); else dispStyle = s;
  prefs.putUChar("dSty", s);
  dirty = true;
}

// zufällige andere animierte Anzeige (alle 2 min, schont nebenbei das OLED)
static void nextAutoStyle() {
  int n = 1 + esp_random() % (DISP_N - 2);         // 1 ... DISP_N-2, die aktuelle überspringen
  dispStyle = n >= dispStyle && dispStyle > 0 ? n + 1 : n;
}

static void drawClassic() {
  int shown = pendingStation >= 0 ? pendingStation : curStation;
  drawStatusBar();

  // Sendername groß, zentriert
  u8g2.setFont(u8g2_font_helvB10_tf);
  const char *nm = curName();
  int w = u8g2.getUTF8Width(nm);
  if (w > 128) { u8g2.setFont(u8g2_font_7x13B_tf); w = u8g2.getUTF8Width(nm); }
  u8g2.drawUTF8(max(0, (128 - w) / 2), 26, nm);

  // Zeile 2: Titel (Lauftext) bzw. Status
  drawTitleRow(30, 39);

  // Lautstärke-Overlay oder Skala
  if (millis() < volShownUntil) {
    u8g2.drawFrame(6, 47, 116, 10);
    u8g2.drawBox(8, 49, 112 * volume / VOL_MAX, 6);
    u8g2.setFont(u8g2_font_4x6_tf);
    u8g2.drawUTF8(6, 63, "Lautst\xC3\xA4rke");
  } else drawDial(shown);
}

static void setEq(int band, int db, bool save) {
  eqGain[band] = constrain(db, -EQ_MAX, EQ_MAX);
  eqDirty = true;
  dirty = true;
  if (save) prefs.putBytes("eq", eqGain, 3);
}
static void saveEq() { prefs.putBytes("eq", eqGain, 3); }

static void drawEqScreen() {
  drawHeader("Klang");
  static const char *LBL[3] = { "Bass", "Mitten", "H\xC3\xB6hen" };
  u8g2.setFont(u8g2_font_6x10_tf);
  for (int i = 0; i < 3; i++) {
    int y = 23 + i * 13;
    if (i == eqRow) u8g2.drawStr(0, y, ">");
    u8g2.drawUTF8(7, y, LBL[i]);
    const int bx = 47, bw = 56, cx = bx + bw / 2;
    u8g2.drawFrame(bx, y - 7, bw, 8);
    u8g2.drawVLine(cx, y - 9, 12);
    int w = eqGain[i] * (bw / 2 - 2) / EQ_MAX;
    if (w > 0) u8g2.drawBox(cx, y - 5, w, 4); else if (w < 0) u8g2.drawBox(cx + w, y - 5, -w, 4);
    char b[6];
    snprintf(b, sizeof(b), "%+d", eqGain[i]);
    u8g2.drawStr(128 - 2 - u8g2.getStrWidth(b), y, b);
  }
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.drawStr(0, 63, "^v dB   OK Zeile   * fertig");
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
static const char *dispItem(int i)    { return i < DISP_N ? DISP_NAMES[i] : "Automatisch"; }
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

static void drawDiag() {
  drawHeader("Diagnose");
  u8g2.setFont(u8g2_font_5x7_tf);
  char b[40];
  uint32_t m = millis() / 60000;
  snprintf(b, sizeof(b), "Lauf %luh%02lu  Abstuerze %lu", (unsigned long)(m / 60), (unsigned long)(m % 60),
           (unsigned long)crashCount);                                                   u8g2.drawStr(0, 20, b);
  snprintf(b, sizeof(b), "Start: %.24s", bootReason.c_str());                           u8g2.drawStr(0, 28, b);
  snprintf(b, sizeof(b), "Heap %uK min %uK", ESP.getFreeHeap() / 1024, ESP.getMinFreeHeap() / 1024);
                                                                                         u8g2.drawStr(0, 36, b);
  snprintf(b, sizeof(b), "Rx %ukb/s Last %u%% %ddBm", dg.kbps, dg.load, WiFi.RSSI());   u8g2.drawStr(0, 44, b);
  snprintf(b, sizeof(b), "Leer %lu Blockiert %lu", (unsigned long)dg.underruns, (unsigned long)dg.gaps);
                                                                                         u8g2.drawStr(0, 52, b);
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.drawStr(0, 63, "^ v: Seite    # / *: zurueck");
}

static void drawInfo() {
  if (infoPage) { drawDiag(); return; }
  drawHeader("Info");
  u8g2.setFont(u8g2_font_5x7_tf);
  char b[48];
  snprintf(b, sizeof(b), "WLAN: %s", WiFi.SSID().c_str());                 u8g2.drawStr(0, 20, b);
  snprintf(b, sizeof(b), "Web:  %s", WiFi.localIP().toString().c_str());   u8g2.drawStr(0, 29, b);
  u8g2.drawStr(0, 38, "      " MDNS_NAME ".local");
  snprintf(b, sizeof(b), "Login admin / %s", adminIsCustom ? "(eigenes PW)" : adminPass.c_str());
  u8g2.drawStr(0, 47, b);
  snprintf(b, sizeof(b), "%ddBm Puf %uK %u%% v" FW_VERSION, WiFi.RSSI(), (unsigned)(bufSize / 1024), (unsigned)bufPct);
  u8g2.drawStr(0, 56, b);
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

// ---------------- Wecker: Texte und Bildschirme ----------------
static const uint8_t AL_PRESET[4] = { 0x7F, 0x1F, 0x60, 0 };
static String alarmDays() {
  static const char *D[7] = { "Mo", "Di", "Mi", "Do", "Fr", "Sa", "So" };
  if (al.days == 0x7F) return "t\xC3\xA4glich";
  if (al.days == 0x1F) return "Mo-Fr";
  if (al.days == 0x60) return "Sa+So";
  if (al.days == 0)    return "einmalig";
  String t;
  for (int i = 0; i < 7; i++) if (al.days >> i & 1) { if (t.length()) t += ' '; t += D[i]; }
  return t;
}

static void drawAlarmBar() {                          // unterste Zeile, solange der Wecker läuft
  u8g2.drawBox(0, 52, 128, 12);
  u8g2.setDrawColor(0);
  u8g2.setFont(u8g2_font_5x8_tf);
  u8g2.drawUTF8(3, 61, "OK +9 min");
  u8g2.drawUTF8(72, 61, "Men\xC3\xBC: aus");
  u8g2.setDrawColor(1);
}

static void drawAlarmScreen() {
  drawHeader("Wecker");
  char b[16];
  snprintf(b, sizeof(b), "%02d:%02d", al.t / 60, al.t % 60);
  u8g2.setFont(u8g2_font_logisoso20_tn);
  int w = u8g2.getStrWidth(b), x = 4;
  u8g2.drawStr(x, 37, b);
  if (alRow == 1) u8g2.drawBox(x, 40, w * 2 / 5, 2);                    // Stunden
  if (alRow == 2) u8g2.drawBox(x + w * 3 / 5, 40, w * 2 / 5, 2);        // Minuten
  u8g2.setFont(u8g2_font_6x10_tf);
  const char *o = al.on ? "Ein" : "Aus";
  if (alRow == 0) { u8g2.drawBox(84, 18, 28, 13); u8g2.setDrawColor(0); }
  u8g2.drawStr(89, 28, o);
  u8g2.setDrawColor(1);
  String d = alarmDays();
  if (d.length() > 20) u8g2.setFont(u8g2_font_4x6_tf);
  int dw = u8g2.getUTF8Width(d.c_str());
  if (alRow == 3) { u8g2.drawBox(2, 44, min(dw + 6, 126), 12); u8g2.setDrawColor(0); }
  u8g2.drawUTF8(5, 53, d.c_str());
  u8g2.setDrawColor(1);
  u8g2.setFont(u8g2_font_4x6_tf);
  u8g2.drawStr(0, 63, "^v \xE4ndern   OK weiter   * fertig");
}

// Dunkle Uhr im Standby. Wandert jede Minute ein Stück, damit nichts ins OLED einbrennt.
static void drawStandbyClock() {
  struct tm t;
  u8g2.clearBuffer();
  if (getLocalTime(&t, 0) && t.tm_year >= 120) {
    char b[8];
    snprintf(b, sizeof(b), "%02d:%02d", t.tm_hour, t.tm_min);
    u8g2.setFont(u8g2_font_logisoso24_tn);
    int w = u8g2.getStrWidth(b);
    int x = (t.tm_min * 13) % max(1, 128 - w), y = 25 + (t.tm_min * 7) % 14;
    u8g2.drawStr(x, y, b);
    u8g2.setFont(u8g2_font_5x8_tf);
    String l;
    if (alSnoozeAt) l = "Schlummern";
    else if (al.on) l = "Wecker " + hhmm(al.t);
    if (l.length()) u8g2.drawStr(min(x, 128 - 5 * (int)l.length()), y + 12, l.c_str());
  }
  u8g2.sendBuffer();
}

// Display passend zum Zustand schalten (einzige Stelle, die "standby" ändert)
static void standbyDisplay(bool on) {
  standby = on;
  rtcStandby = on ? SB_MAGIC : 0;
  if (!on) { u8g2.setContrast(contrast); u8g2.setPowerSave(0); }
  else if (sbClock && !dispSleep) { drawStandbyClock(); u8g2.setContrast(1); u8g2.setPowerSave(0); }
  else u8g2.setPowerSave(1);
}

static void render() {
  if (standby) return;
  if (dispSleep && !dispWakeUntil) return;
  u8g2.clearBuffer();
  switch (screen) {
    case SCR_RADIO:     drawRadio(); if (alState) drawAlarmBar(); break;
    case SCR_MENU:      drawList("Men\xC3\xBC", MENU_N, menuItem, -1); break;
    case SCR_STATIONS:  drawList("Sender", NUM_STATIONS, stationItem, curStation); break;
    case SCR_WIFI_SCAN: drawList("WLAN w\xC3\xA4hlen", numNets + 1, netItem, -1); break;
    case SCR_WIFI_PASS: drawPassword(); break;
    case SCR_CONTRAST:  drawContrast(); break;
    case SCR_SLEEP:     drawList("Schlaf-Timer", 5, sleepItem, -1); break;
    case SCR_DISP:      drawList("Anzeige", DISP_N + 1, dispItem, dispAuto ? DISP_N : dispStyle); break;
    case SCR_EQ:        drawEqScreen(); break;
    case SCR_ALARM:     drawAlarmScreen(); break;
    case SCR_INFO:      drawInfo(); break;
    case SCR_PORTAL:    drawPortal(); break;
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
  tempOn = false;
  titleCopy[0] = 0;
  wantPlay = true;
  audioSend(CMD_PLAY, curStation);
  scheduleSave();
}

// Probehören: beliebige URL, ohne sie in die Liste aufzunehmen
static bool playUrl(String url, String name) {
  url.trim(); name.trim();
  if (!urlOk(url)) return false;
  xSemaphoreTake(stMutex, portMAX_DELAY);
  tempSt.url = url;
  tempSt.name = name.length() ? name.substring(0, 40) : String("Probeh\xC3\xB6ren");
  xSemaphoreGive(stMutex);
  pendingStation = -1;
  tempOn = true;
  titleCopy[0] = 0;
  wantPlay = true;
  audioSend(CMD_PLAY, TEMP_STATION);
  return true;
}

static void setVolume(int v) {
  alFade = false;
  volume = constrain(v, 0, VOL_MAX);
  audioSend(CMD_VOL, volume);
  volShownUntil = millis() + 1500;
  scheduleSave();
}

static void enterStandby(bool on) {
  if (alState) { alState = AL_IDLE; volume = alPrevVol; scheduleSave(); }   // Wecker ist damit erledigt
  alFade = false;
  if (on) {
    audioSend(CMD_STOP);
    audioSend(CMD_VOL, volume);                          // nach Ausblenden/Wecker wieder normal
    wantPlay = false;
    sleepAt = 0; sleepSel = 0;
    u8g2.setContrast(contrast);
    message(alSnoozeAt ? "Schlummern" : "Gute Nacht", alSnoozeAt ? "9 Minuten" : "");
    delay(700);
    standbyDisplay(true);
  } else {
    alSnoozeAt = 0;
    standbyDisplay(false);
    if (dispSleep) dispWakeUntil = millis() + 30000;      // Zeitplan: Display nur kurz an
    screen = SCR_RADIO;
    audioSend(CMD_VOL, volume);
    playStation(curStation);
  }
  dirty = true;
}

// ---------------- Wecker ----------------
static void saveAlarm() {
  prefs.putBool("alOn", al.on);
  prefs.putUShort("alT", al.t);
  prefs.putUChar("alD", al.days);
  prefs.putUChar("alV", al.vol);
  prefs.putString("alU", alUrl);
}

static void alarmRing() {
  if (alState) return;
  dlog("[Wecker] klingelt");
  alSnoozeAt = 0;
  sleepAt = 0; sleepSel = 0;
  if (standby) standbyDisplay(false);
  if (dispSleep) { u8g2.setPowerSave(0); dispWakeUntil = millis() + AL_MAX_MS; }
  alPrevVol = volume;
  volume = al.vol;
  alState = AL_RING;
  alStart = alOkAt = millis();
  alFade = true; alSent = 1;
  audioSend(CMD_VOL, 1);
  if (!portalActive) screen = SCR_RADIO;
  int idx = curStation;
  if (alUrl.length())
    for (int i = 0; i < NUM_STATIONS; i++) if (stations[i].url == alUrl) { idx = i; break; }
  playStation(idx);
  dirty = true;
}

static void alarmSnooze() {
  dlog("[Wecker] schlummern");
  alSnoozeAt = millis() + AL_SNOOZE_MIN * 60000UL;
  if (!alSnoozeAt) alSnoozeAt = 1;
  enterStandby(true);
}

// jede Runde aus loop(): Weckzeit prüfen, lauter werden, Ersatzton, Ende nach 1 h
static void alarmTick() {
  uint32_t now = millis();
  if (alSnoozeAt && (int32_t)(now - alSnoozeAt) >= 0) { alarmRing(); return; }
  static uint32_t lastChk = 0;
  static int fired = -1;
  if (al.on && screen != SCR_ALARM && now - lastChk >= 1000) {   // nicht beim Einstellen losgehen
    lastChk = now;
    struct tm t;
    if (getLocalTime(&t, 0) && t.tm_year >= 120 && t.tm_hour * 60 + t.tm_min == al.t) {
      int key = t.tm_yday * 1440 + al.t;
      bool day = al.days == 0 || (al.days >> ((t.tm_wday + 6) % 7) & 1);
      if (day && key != fired) {
        fired = key;
        if (al.days == 0) { al.on = false; saveAlarm(); }        // einmalig
        alarmRing();
        return;
      }
    }
  }
  if (!alState) return;
  if (alFade) {
    uint32_t el = now - alStart;
    int v = alarmFadeLevel(el, volume);
    if (v != alSent) { alSent = v; audioSend(CMD_VOL, v); }
    if (el >= AL_FADE_MS) alFade = false;
  }
  if (playState == PS_PLAYING) alOkAt = now;
  if (alState == AL_RING && now - alOkAt > AL_BEEP_MS) {
    dlog("[Wecker] Sender spielt nicht -> Weckton");
    alState = AL_BEEP;
    alFade = false;
    wantPlay = false;
    volume = max(volume, VOL_MAX / 2);
    audioSend(CMD_VOL, volume);
    audioSend(CMD_BEEP);
    dirty = true;
  }
  if (now - alStart > AL_MAX_MS) { dlog("[Wecker] nach 60 min beendet"); enterStandby(true); }
}

static int alarmFadeLevel(uint32_t el, int target) {     // 1 ... target in AL_FADE_MS
  if (el >= AL_FADE_MS) return target;
  return max(1, (int)((uint64_t)target * el / AL_FADE_MS));
}

// Schlaf-Timer: in den letzten 30 s ausblenden
static void sleepFade(uint32_t now) {
  static int sent = -1;
  int32_t rem = (int32_t)(sleepAt - now);
  if (sleepAt && !standby && rem < 30000) {
    int v = max(0, (int)(volume * max<int32_t>(rem, 0) / 30000));
    if (v != sent) { sent = v; audioSend(CMD_VOL, v); }
  } else if (sent >= 0) {
    sent = -1;
    if (!alState) audioSend(CMD_VOL, volume);             // Timer abgebrochen
  }
}

// ---------------- An-/Auszeit ----------------
static bool nowMinutes(int &m) {
  struct tm t;
  if (!getLocalTime(&t, 0) || t.tm_year < 120) return false;   // noch keine Uhrzeit
  m = t.tm_hour * 60 + t.tm_min;
  return true;
}

static String hhmm(int m) {
  char b[6];
  snprintf(b, sizeof(b), "%02d:%02d", m / 60, m % 60);
  return String(b);
}

static bool inOffWindow(int m) {
  if (schedOn == schedOff) return false;
  return schedOff < schedOn ? (m >= schedOff && m < schedOn) : (m >= schedOff || m < schedOn);
}

static void setDispSleep(bool on) {
  dispSleep = on;
  dispWakeUntil = 0;
  if (standby) standbyDisplay(true); else u8g2.setPowerSave(on ? 1 : 0);
  dirty = true;
}

// alle paar Sekunden: nur bei einem Wechsel An-/Aus-Zeit etwas tun,
// damit man das Radio zwischendurch von Hand ein- und ausschalten kann
static void checkSchedule() {
  int m;
  if (!nowMinutes(m)) return;
  int8_t st = inOffWindow(m) ? 1 : 0;
  if (schedMode == 0) { if (dispSleep) setDispSleep(false); schedLast = st; return; }
  if (st == schedLast) return;
  bool first = schedLast < 0;
  schedLast = st;
  if (schedMode == 1) {
    dlog("[Zeit] %s: Display %s", hhmm(m).c_str(), st ? "aus" : "an");
    setDispSleep(st == 1);
  } else {
    if (dispSleep) setDispSleep(false);
    if (st == 1 && !standby) { dlog("[Zeit] %s: Auszeit -> Standby", hhmm(m).c_str()); enterStandby(true); }
    else if (st == 0 && standby && !first) { dlog("[Zeit] %s: Anzeit -> Radio an", hhmm(m).c_str()); enterStandby(false); }
  }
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
static bool urlOk(const String &u) {
#if RR_S3
  bool ok = u.startsWith("http://") || u.startsWith("https://");
#else
  bool ok = u.startsWith("http://");
#endif
  return ok && u.length() <= 250;
}

// skip != nullptr: unbrauchbare Zeilen überspringen und zählen, statt alles abzulehnen
static bool parseStations(const String &txt, std::vector<StationEntry> &out, String &err, int *skip = nullptr) {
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
      if (line.length()) {
        if (!skip) { err = "Format falsch: " + line; return false; }
        (*skip)++;
      }
      continue;
    }
    StationEntry e;
    e.name = line.substring(0, tab);
    e.url  = line.substring(tab + 1);
    e.name.trim(); e.url.trim();
    if (!e.name.length()) e.name = "Sender " + String((int)out.size() + 1);
    if (e.name.length() > 40) e.name = e.name.substring(0, 40);
    if (skip && (!urlOk(e.url) || (int)out.size() >= MAX_STATIONS)) { (*skip)++; continue; }
#if RR_S3
    if (!e.url.startsWith("http://") && !e.url.startsWith("https://")) { err = e.name + ": URL muss mit http:// oder https:// beginnen"; return false; }
#else
    if (!e.url.startsWith("http://")) { err = e.name + ": URL muss mit http:// beginnen"; return false; }
#endif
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

// Stromausfall-sicher: erst vollständig in eine neue Datei schreiben, dann tauschen.
// Beim Laden zählt die erste brauchbare von stations.txt, .bak, .neu.
static bool saveStations() {
  String t = stationsToText();
  File f = LittleFS.open("/stations.neu", "w");
  if (!f) return false;
  size_t w = f.print(t);
  f.close();
  if (w != t.length()) { LittleFS.remove("/stations.neu"); return false; }
  LittleFS.remove("/stations.bak");
  LittleFS.rename("/stations.txt", "/stations.bak");       // fehlt beim ersten Start
  return LittleFS.rename("/stations.neu", "/stations.txt");
}

static void loadStations() {
  std::vector<StationEntry> v;
  String err;
  bool fromFile = false;
  static const char *F[3] = { "/stations.txt", "/stations.bak", "/stations.neu" };
  for (int i = 0; i < 3 && !v.size(); i++) {
    if (!LittleFS.exists(F[i])) continue;
    File f = LittleFS.open(F[i], "r");
    String t = f.readString();
    f.close();
    int skip = 0;
    if (!parseStations(t, v, err, &skip)) { dlog("[Sender] %s unbrauchbar: %s", F[i], err.c_str()); v.clear(); continue; }
    if (skip) dlog("[Sender] %s: %d unbrauchbare Zeilen uebersprungen", F[i], skip);
    if (i) dlog("[Sender] Liste aus %s wiederhergestellt", F[i]);
    fromFile = i == 0;
  }
  if (v.empty())
    for (int i = 0; i < NUM_DEFAULT_STATIONS; i++)
      v.push_back({ String(DEFAULT_STATIONS[i].name), String(DEFAULT_STATIONS[i].url) });
  xSemaphoreTake(stMutex, portMAX_DELAY);
  stations.swap(v);
  xSemaphoreGive(stMutex);
  if (!fromFile) saveStations();
  dlog("[Sender] %d Sender geladen\n", NUM_STATIONS);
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
    otaBytes = 0; otaLastMs = millis();
    releaseAudioForUpdate();
    dlog("[OTA] Update aus der Arduino-IDE startet");
    otaProgressScreen("WLAN-Update", 0);
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    static int last = -1;
    int pct = total ? (int)((uint64_t)done * 100 / total) : 0;
    otaBytes = done; otaLastMs = millis();
    if (pct / 10 != last / 10)
      dlog("[OTA] %d %%, Heap %u KB (Block %u KB)", pct, ESP.getFreeHeap() / 1024, ESP.getMaxAllocHeap() / 1024);
    if (pct / 5 != last / 5) { last = pct; otaProgressScreen("WLAN-Update", pct); }
  });
  ArduinoOTA.onEnd([]() {
    dlog("[OTA] fertig, Neustart");
    otaProgressScreen("Update fertig", 100);
  });
  ArduinoOTA.onError([](ota_error_t err) {
    const char *msg = err == OTA_AUTH_ERROR    ? "Passwort falsch" :
                      err == OTA_BEGIN_ERROR   ? "Partition zu klein?" :
                      err == OTA_CONNECT_ERROR ? "Keine Verbindung" :
                      err == OTA_RECEIVE_ERROR ? "Empfangsfehler" : "Abschluss-Fehler";
    dlog("[OTA] Fehler: %s\n", msg);
    message("Update-Fehler", msg);
    delay(2500);
    otaRunning = false;
    dirty = true;
    if (bufSize == 0) ESP.restart();                 // Puffer war schon freigegeben
  });
  ArduinoOTA.begin();
  arduinoOtaOn = true;
  dlog("[OTA] bereit: Netzwerk-Port \"%s\" in der Arduino-IDE\n", MDNS_NAME);
}

static void startMdns() {
  if (mdnsStarted || WiFi.status() != WL_CONNECTED) return;
  if (MDNS.begin(MDNS_NAME)) {
    MDNS.addService("http", "tcp", 80);
    MDNS.enableArduino(OTA_PORT, true);          // zeigt das Radio als Netzwerk-Port in der Arduino-IDE
    mdnsStarted = true;
    dlog("[Web] http://" MDNS_NAME ".local");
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
  dlog("[Setup] Hotspot %s aktiv, http://%s\n", AP_SSID, WiFi.softAPIP().toString().c_str());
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

// Anfragen, die eine fremde Webseite im Hintergrund auslöst (CSRF), abweisen: Browser schicken bei
// POST die Herkunft mit. Programme ohne Browser (curl, Home Assistant) senden sie nicht.
static bool originOk() {
  String o = server.header("Origin");
  if (!o.length()) return true;
  int p = o.indexOf("://");
  return p > 0 && o.substring(p + 3).equalsIgnoreCase(server.hostHeader());
}

static void sendGz(const char *type, const uint8_t *data, size_t n) {
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, type, (PGM_P)data, n);
}

static bool checkAuth() {
  if (server.method() == HTTP_POST && !originOk()) { server.send(403, TXT, "Fremde Herkunft abgelehnt"); return false; }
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
  server.sendHeader("Cache-Control", "no-cache");
  if (portalActive) { sendGz("text/html; charset=utf-8", SETUP_GZ, sizeof(SETUP_GZ)); return; }
  if (!checkAuth()) return;
  sendGz("text/html; charset=utf-8", MAIN_GZ, sizeof(MAIN_GZ));
}

static void handleCss() { sendGz("text/css", STYLE_GZ, sizeof(STYLE_GZ)); }

static void handleNeed() {                         // Einrichtungsseite: Admin-Passwort noch nötig?
  if (!portalActive) { server.send(404, TXT, ""); return; }
  server.send(200, TXT, adminIsCustom ? "0" : "1");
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
  sendGz("text/html; charset=utf-8", SAVED_GZ, sizeof(SAVED_GZ));
  message("Gespeichert", "Neustart ...");
  restartAt = millis() + 2500;
}

static void handleStatus() {
  if (!checkAuth()) return;
  xSemaphoreTake(titleMutex, portMAX_DELAY);
  String t = streamTitle;
  xSemaphoreGive(titleMutex);
  int idx = curStation;
  String nm = tempOn ? tempSt.name : idx < NUM_STATIONS ? stations[idx].name : String("");
  if (tempOn) idx = -1;
  String j = "{\"idx\":" + String(idx);
  j += ",\"name\":\""  + jsonEsc(nm) + "\"";
  j += ",\"title\":\"" + jsonEsc(t) + "\"";
  j += ",\"state\":"   + String((int)playState);
  j += ",\"play\":"    + String(wantPlay ? "true" : "false");
  j += ",\"standby\":" + String(standby ? "true" : "false");
  j += ",\"vol\":"     + String(volume);
  j += ",\"bright\":"  + String(contrast);
  {
    int m;
    j += ",\"disp\":" + String(dispAuto ? DISP_N : dispStyle);
    j += ",\"ring\":" + String((int)alState) + ",\"sbc\":" + String(sbClock ? 1 : 0);
    j += ",\"al\":{\"on\":" + String(al.on ? 1 : 0) + ",\"t\":\"" + hhmm(al.t) + "\",\"d\":" + String(al.days) +
         ",\"v\":" + String(al.vol) + ",\"u\":\"" + jsonEsc(alUrl) + "\"}";
    j += ",\"eq\":[" + String(eqGain[0]) + "," + String(eqGain[1]) + "," + String(eqGain[2]) + "]";
    j += ",\"sch\":" + String(schedMode) + ",\"son\":\"" + hhmm(schedOn) + "\",\"soff\":\"" + hhmm(schedOff) + "\"";
    j += ",\"time\":\"" + (nowMinutes(m) ? hhmm(m) : String("")) + "\"";
  }
  j += ",\"sleep\":"   + String(SLEEP_OPTS[sleepSel]);
  j += ",\"ssid\":\""  + jsonEsc(WiFi.SSID()) + "\"";
  j += ",\"rssi\":"    + String(WiFi.RSSI());
  j += ",\"ip\":\""    + WiFi.localIP().toString() + "\"";
  j += ",\"heap\":"    + String(ESP.getFreeHeap());
  j += ",\"chip\":\"" RR_CHIP "\"";
#if RR_S3
  j += ",\"fmt\":\"MP3, AAC/AAC+, FLAC, WAV &uuml;ber http:// und https://, auch Playlisten (.m3u, .pls, .m3u8)\"";
#else
  j += ",\"fmt\":\"Nur MP3-Streams &uuml;ber <b>http://</b> (kein https, kein AAC)\"";
#endif
  j += ",\"buf\":"     + String((int)bufPct);
  j += ",\"bufkb\":"   + String((int)(bufSize / 1024));
  j += ",\"ver\":\"" FW_VERSION "\"}";
  server.send(200, "application/json", j);
}

// Bedienung im Web: Radio wecken, laufenden Wecker beenden
static void wakeIfStandby() {
  alSnoozeAt = 0;
  if (alState) { alState = AL_IDLE; alFade = false; volume = alPrevVol; scheduleSave(); }
  if (standby) { standbyDisplay(false); screen = SCR_RADIO; }
  audioSend(CMD_VOL, volume);
}

static uint16_t parseHm(const String &v, uint16_t def) {
  int h = v.substring(0, 2).toInt(), mi = v.substring(3, 5).toInt();
  return (v.length() >= 5 && v[2] == ':' && h >= 0 && h < 24 && mi >= 0 && mi < 60) ? h * 60 + mi : def;
}

static void saveSched() {
  prefs.putUChar("schMode", schedMode);
  prefs.putUShort("schOn", schedOn);
  prefs.putUShort("schOff", schedOff);
  if (schedMode != 1 && dispSleep) setDispSleep(false);
  schedLast = -1;                                    // sofort neu auswerten
  checkSchedule();
}

static void handleCmd() {
  if (!checkAuth()) return;
  String c = server.arg("c");
  if (c == "play") {
    wakeIfStandby();
    playStation(server.hasArg("i") ? server.arg("i").toInt() : curStation);
  } else if (c == "url") {
    if (!urlOk(server.arg("u"))) { server.send(400, TXT, "Diese URL kann das Radio nicht abspielen"); return; }
    wakeIfStandby();
    playUrl(server.arg("u"), server.arg("n"));
  } else if (c == "alarm") {
    al.on   = server.arg("on").toInt() != 0;
    al.t    = parseHm(server.arg("t"), al.t);
    al.days = server.arg("d").toInt() & 0x7F;
    al.vol  = constrain(server.arg("v").toInt(), 1, VOL_MAX);
    alUrl   = server.arg("u").substring(0, 250);
    saveAlarm();
    int m;
    String t = al.on ? "Wecker " + hhmm(al.t) + " Uhr, " + alarmDays() + ". Gespeichert." : String("Wecker ausgeschaltet.");
    if (al.on && !nowMinutes(m)) t += " Achtung: Uhrzeit noch nicht verf\xC3\xBC" "gbar (Internet?).";
    dirty = true;
    server.send(200, TXT, t);
    return;
  } else if (c == "altest") {
    alarmRing();
  } else if (c == "sbclock") {
    sbClock = server.arg("on").toInt() != 0;
    prefs.putBool("sbClk", sbClock);
    if (standby) standbyDisplay(true);
  } else if (c == "stop") {
    if (alState) wakeIfStandby();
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
    if (!standby) u8g2.setContrast(contrast);
    scheduleSave();
  } else if (c == "eq") {
    const char *K[3] = { "b", "m", "t" };
    for (int i = 0; i < 3; i++) if (server.hasArg(K[i])) setEq(i, server.arg(K[i]).toInt(), false);
    saveEq();
  } else if (c == "disp") {
    setDispStyle(server.arg("s").toInt());
  } else if (c == "sched") {
    schedMode = constrain(server.arg("m").toInt(), 0, 2);
    schedOn   = parseHm(server.arg("on"), schedOn);
    schedOff  = parseHm(server.arg("off"), schedOff);
    saveSched();
    int m;
    String t = schedMode == 0 ? String("Zeitplan ausgeschaltet.")
             : String(schedMode == 1 ? "Display" : "Radio") + " aus " + hhmm(schedOff) + " bis " + hhmm(schedOn) + " Uhr. Gespeichert.";
    if (schedMode && !nowMinutes(m)) t += " Achtung: Uhrzeit noch nicht verf\xC3\xBC" "gbar (Internet?).";
    server.send(200, TXT, t);
    return;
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

// neue Liste übernehmen; der laufende Sender bleibt ausgewählt, auch wenn er verschoben wurde
static bool applyStations(std::vector<StationEntry> &v) {
  String oldUrl = curStation < NUM_STATIONS ? stations[curStation].url : String("");
  xSemaphoreTake(stMutex, portMAX_DELAY);
  stations.swap(v);
  xSemaphoreGive(stMutex);
  bool ok = saveStations();
  pendingStation = -1;
  if (screen == SCR_STATIONS) { screen = SCR_MENU; listSel = menuSel; }
  int idx = -1;
  for (int i = 0; i < NUM_STATIONS && idx < 0; i++) if (stations[i].url == oldUrl) idx = i;
  if (idx >= 0) curStation = idx;
  else {
    if (curStation >= NUM_STATIONS) curStation = 0;
    if (wantPlay && !tempOn) playStation(curStation);
  }
  scheduleSave();
  dirty = true;
  return ok;
}

static void handleStationsPost() {
  if (!checkAuth()) return;
  std::vector<StationEntry> v;
  String err;
  if (!parseStations(server.arg("plain"), v, err)) { server.send(400, TXT, err); return; }
  bool ok = applyStations(v);
  server.send(ok ? 200 : 500, TXT, ok ? "Gespeichert: " + String(NUM_STATIONS) + " Sender"
                                      : String("Fehler beim Speichern im Flash"));
}

// ---------------- Sicherung: Einstellungen und Sender als Textdatei ----------------
#define BACKUP_HEAD "RetroRadio-Sicherung 1"
static void handleBackupGet() {
  if (!checkAuth()) return;
  String t = BACKUP_HEAD "\n# Firmware " FW_VERSION ", ohne WLAN- und Admin-Passwort\n";
  auto kv = [&](const char *k, const String &v) { t += k; t += '='; t += v; t += '\n'; };
  kv("lautstaerke", String(volume));
  kv("helligkeit", String(contrast));
  kv("anzeige", String(dispAuto ? DISP_N : dispStyle));
  kv("bass", String(eqGain[0])); kv("mitten", String(eqGain[1])); kv("hoehen", String(eqGain[2]));
  kv("zeitplan", String(schedMode)); kv("an", hhmm(schedOn)); kv("aus", hhmm(schedOff));
  kv("standbyuhr", String(sbClock ? 1 : 0));
  kv("wecker", String(al.on ? 1 : 0)); kv("weckzeit", hhmm(al.t)); kv("wecktage", String(al.days));
  kv("wecklautstaerke", String(al.vol)); kv("wecksender", alUrl);
  t += "[Sender]\n" + stationsToText();
  server.sendHeader("Content-Disposition", "attachment; filename=\"RetroRadio_Sicherung.txt\"");
  server.send(200, TXT, t);
}

static void handleBackupPost() {
  if (!checkAuth()) return;
  String t = server.arg("plain");
  t.replace("\r", "");
  int p = t.indexOf("[Sender]\n");
  if (!t.startsWith("RetroRadio-Sicherung") || p < 0) { server.send(400, TXT, "Das ist keine RetroRadio-Sicherung."); return; }
  std::vector<StationEntry> v;
  String err;
  int skip = 0;
  if (!parseStations(t.substring(p + 9), v, err, &skip)) { server.send(400, TXT, err); return; }
  int a = 0;
  while (a < p) {
    int e = t.indexOf('\n', a), q = t.indexOf('=', a);
    if (e < 0 || e > p) e = p;
    if (q > a && q < e) {
      String k = t.substring(a, q), x = t.substring(q + 1, e);
      int n = x.toInt();
      if      (k == "lautstaerke") volume = constrain(n, 0, VOL_MAX);
      else if (k == "helligkeit")  contrast = constrain(n, 0, 255);
      else if (k == "anzeige")     setDispStyle(n);
      else if (k == "bass")        setEq(0, n, false);
      else if (k == "mitten")      setEq(1, n, false);
      else if (k == "hoehen")      setEq(2, n, false);
      else if (k == "zeitplan")    schedMode = constrain(n, 0, 2);
      else if (k == "an")          schedOn = parseHm(x, schedOn);
      else if (k == "aus")         schedOff = parseHm(x, schedOff);
      else if (k == "standbyuhr")  sbClock = n != 0;
      else if (k == "wecker")      al.on = n != 0;
      else if (k == "weckzeit")    al.t = parseHm(x, al.t);
      else if (k == "wecktage")    al.days = n & 0x7F;
      else if (k == "wecklautstaerke") al.vol = constrain(n, 1, VOL_MAX);
      else if (k == "wecksender")  alUrl = x.substring(0, 250);
    }
    a = e + 1;
  }
  saveEq(); saveAlarm(); saveSched();
  prefs.putBool("sbClk", sbClock);
  audioSend(CMD_VOL, volume);
  if (!standby) u8g2.setContrast(contrast);
  bool ok = applyStations(v);
  dlog("[Sicherung] wiederhergestellt: %d Sender, %d uebersprungen", NUM_STATIONS, skip);
  String r = ok ? "Wiederhergestellt: " + String(NUM_STATIONS) + " Sender und alle Einstellungen." : String("Fehler beim Speichern im Flash");
  if (skip) r += " " + String(skip) + " Sender kann dieses Radio nicht abspielen, sie fehlen.";
  server.send(ok ? 200 : 500, TXT, r);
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
    otaAuthOk = !portalActive && originOk() && server.authenticate(ADMIN_USER, adminPass.c_str());
    if (!otaAuthOk) return;
    otaRunning = true;
    message("Firmware-Update", "bitte warten ...");
    releaseAudioForUpdate();
    otaBytes = 0; otaLastMs = millis(); otaNextLog = 128 * 1024; otaLastPct = -1;
    dlog("[OTA] Web-Update: %s, %d KB", up.filename.c_str(), server.clientContentLength() / 1024);
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) dlog("[OTA] Start fehlgeschlagen: %s", Update.errorString());
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (!otaAuthOk) return;
    bool hadErr = Update.hasError();
    if (Update.write(up.buf, up.currentSize) != up.currentSize && !hadErr)
      dlog("[OTA] Schreibfehler bei %lu KB: %s", (unsigned long)(otaBytes / 1024), Update.errorString());
    otaBytes += up.currentSize;
    otaLastMs = millis();
    if (otaBytes >= otaNextLog) {
      otaNextLog += 128 * 1024;
      dlog("[OTA] %lu KB empfangen, Heap %u KB (Block %u KB)", (unsigned long)(otaBytes / 1024),
           ESP.getFreeHeap() / 1024, ESP.getMaxAllocHeap() / 1024);
    }
    int total = server.clientContentLength();
    int pct = total > 0 ? (int)((uint64_t)otaBytes * 100 / total) : 0;
    if (pct / 5 != otaLastPct / 5) { otaLastPct = pct; otaProgressScreen("Web-Update", pct); }
  } else if (up.status == UPLOAD_FILE_END) {
    if (otaAuthOk) {
      if (Update.end(true)) dlog("[OTA] fertig, %u Bytes", up.totalSize);
      else dlog("[OTA] Abschluss fehlgeschlagen: %s", Update.errorString());
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (otaAuthOk) Update.abort();
    if (otaAuthOk) dlog("[OTA] Upload abgebrochen bei %lu KB", (unsigned long)(otaBytes / 1024));
    otaRunning = false;
    if (otaAuthOk) {                                 // Puffer ist freigegeben -> neu starten
      message("Upload abgebrochen", "Neustart ...");
      restartAt = millis() + 2000;
    }
  }
}

static String updateErrText() {
  switch (Update.getError()) {
    case UPDATE_ERROR_OK:
      return Update.isFinished() ? String("") : String("Datei unvollst\xC3\xA4ndig \xC3\xBC" "bertragen.");
    case UPDATE_ERROR_NO_PARTITION:
      return "Kein Update-Bereich im Flash. Einmal per USB hochladen mit Partition Scheme "
             "\xE2\x80\x9EMinimal SPIFFS (\xE2\x80\xA6 with OTA)\xE2\x80\x9C, nicht \xE2\x80\x9EHuge APP\xE2\x80\x9C.";
    case UPDATE_ERROR_SPACE:
    case UPDATE_ERROR_SIZE:
      return "Datei zu gro\xC3\x9F. Bitte die \xE2\x80\xA6_update.bin nehmen, nicht \xE2\x80\xA6_erstinstallation.bin.";
    case UPDATE_ERROR_MAGIC_BYTE:
      return "Keine ESP32-Firmware (falsche Datei?). Bitte RetroRadio_\xE2\x80\xA6_update.bin w\xC3\xA4hlen.";
    case UPDATE_ERROR_ACTIVATE:
      return "Firmware ung\xC3\xBCltig oder f\xC3\xBCr einen anderen Chip (dieses Radio: " RR_CHIP ").";
    case UPDATE_ERROR_STREAM:
    case UPDATE_ERROR_ABORT:
      return "\xC3\x9C" "bertragung abgebrochen (WLAN?).";
    case UPDATE_ERROR_WRITE:
    case UPDATE_ERROR_ERASE:
    case UPDATE_ERROR_READ:
      return "Fehler beim Schreiben in den Flash-Speicher.";
    default:
      return String("Fehler: ") + Update.errorString();
  }
}

static void handleUpdateDone() {
  if (!otaAuthOk) {
    server.requestAuthentication(BASIC_AUTH, "RetroRadio", "Login erforderlich");
    return;
  }
  bool ok = !Update.hasError() && Update.isFinished();
  String why = ok ? String("") : updateErrText();
  if (!ok) dlog("[OTA] fehlgeschlagen: %s (Code %u)", Update.errorString(), (unsigned)Update.getError());
  server.send(ok ? 200 : 500, TXT, ok ? String("Update erfolgreich. Das Radio startet neu.")
                                      : "Update fehlgeschlagen: " + why + " Das Radio startet neu.");
  otaRunning = false;
  if (ok) { message("Update fertig", "Neustart ..."); restartAt = millis() + 1500; }
  else    { message("Update-Fehler", "Neustart ..."); restartAt = millis() + 3000; }
}

static void handleDiag() {
  if (!checkAuth()) return;
  server.send(200, TXT, diagText());
}

static void handleLog() {
  if (!checkAuth()) return;
  String t;
  if (server.hasArg("crash")) {
    File f = LittleFS.open("/absturz.txt", "r");
    t = f ? f.readString() : String("Kein Absturz-Protokoll vorhanden.\n");
    if (f) f.close();
  } else {
    t = diagText() + "\n--- Protokoll (neueste Zeilen unten) ---\n" + logText();
  }
  if (server.hasArg("dl"))
    server.sendHeader("Content-Disposition", "attachment; filename=\"retroradio_protokoll.txt\"");
  server.send(200, TXT, t);
}

static void handleDiagReset() {
  if (!checkAuth()) return;
  logClear();
  prefs.putUInt("crashes", 0);
  prefs.remove("crashWhy");
  crashCount = 0;
  LittleFS.remove("/absturz.txt");
  eraseCoreDump();
  dg = DiagStats{};
  dlog("[Diag] Protokoll und Zaehler geloescht");
  server.send(200, TXT, "Protokoll und Z\xC3\xA4hler gel\xC3\xB6scht.");
}

static void handleNotFound() {
  if (portalActive) {                              // Captive Portal: alles auf die Setup-Seite
    server.sendHeader("Location", "http://192.168.4.1/", true);
    server.send(302, TXT, "");
    return;
  }
  server.send(404, TXT, "Nicht gefunden");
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
  server.on("/api/diag",     HTTP_GET,  handleDiag);
  server.on("/api/log",      HTTP_GET,  handleLog);
  server.on("/api/diag/reset", HTTP_POST, handleDiagReset);
  server.on("/need",         HTTP_GET,  handleNeed);
  server.on("/api/backup",   HTTP_GET,  handleBackupGet);
  server.on("/api/backup",   HTTP_POST, handleBackupPost);
  server.onNotFound(handleNotFound);
  static const char *HDR[] = { "Origin" };
  server.collectHeaders(HDR, 1);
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
  if (alState && (e.key == K_OK || e.key == K_MENU)) {   // Wecker läuft: OK = schlummern, Menü = aus
    if (e.key == K_OK) alarmSnooze(); else { dlog("[Wecker] aus"); enterStandby(true); }
    return;
  }
  if (standby) {                                     // jede Taste weckt
    if (e.ev != EV_REPEAT) enterStandby(false);
    return;
  }
  if (dispSleep) {                                   // Zeitplan: Display aus -> erste Taste schaltet es kurz ein
    bool wasOff = !dispWakeUntil;
    dispWakeUntil = millis() + 30000;
    if (wasOff) { u8g2.setPowerSave(0); dirty = true; return; }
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
          case 3: screen = SCR_DISP; listSel = dispAuto ? DISP_N : dispStyle; listTop = 0; break;
          case 4: screen = SCR_EQ; eqRow = 0; break;
          case 5: screen = SCR_ALARM; alRow = 0; break;
          case 6: screen = SCR_CONTRAST; break;
          case 7: screen = SCR_SLEEP; listSel = sleepSel; listTop = 0; break;
          case 8: screen = SCR_INFO; infoPage = 0; break;
          case 9: screen = SCR_RADIO; enterStandby(true); break;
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

    // --------------------------------------------------------------- WECKER
    case SCR_ALARM: {
      int d = !step ? 0 : e.key == K_LEFT ? 1 : e.key == K_RIGHT ? -1 : 0;
      if (d) switch (alRow) {
        case 0: al.on = !al.on; break;
        case 1: al.t = (al.t + 1440 + d * 60) % 1440; break;
        case 2: al.t = al.t / 60 * 60 + (al.t % 60 + 60 + d) % 60; break;
        case 3: {                                    // täglich, Mo-Fr, Sa+So, einmalig (einzelne Tage im Web)
          int i = 0;
          while (i < 4 && AL_PRESET[i] != al.days) i++;
          al.days = AL_PRESET[i == 4 ? 0 : (i + 4 - d) % 4];
          break;
        }
      }
      if (e.key == K_OK && e.ev == EV_SHORT) alRow = (alRow + 1) % 4;
      if (e.key == K_MENU) { saveAlarm(); screen = SCR_MENU; listSel = menuSel; }
      break;
    }

    // ---------------------------------------------------------------- KLANG
    case SCR_EQ:
      if (e.key == K_LEFT  && step) setEq(eqRow, eqGain[eqRow] + 1, false);
      if (e.key == K_RIGHT && step) setEq(eqRow, eqGain[eqRow] - 1, false);
      if (e.key == K_OK && e.ev == EV_SHORT) eqRow = (eqRow + 1) % 3;
      if (e.key == K_OK && e.ev == EV_LONG) { for (int i = 0; i < 3; i++) setEq(i, 0, false); }
      if (e.key == K_MENU) { saveEq(); screen = SCR_MENU; listSel = menuSel; }
      break;

    case SCR_DISP:
      if (e.key == K_LEFT  && step) listSel = (listSel + DISP_N) % (DISP_N + 1);
      if (e.key == K_RIGHT && step) listSel = (listSel + 1) % (DISP_N + 1);
      if (e.key == K_OK && e.ev == EV_SHORT) { setDispStyle(listSel); screen = SCR_RADIO; }
      if (e.key == K_MENU) { screen = SCR_MENU; listSel = menuSel; }
      break;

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
      if ((e.key == K_LEFT || e.key == K_RIGHT) && e.ev == EV_SHORT) infoPage ^= 1;
      if (e.key == K_OK || e.key == K_MENU) { screen = SCR_MENU; listSel = menuSel; }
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
// Rückfall bei kaputten Updates: Eine neue Firmware gilt erst als gut, wenn sie 20 s gelaufen ist.
// Stürzt sie vorher ab, startet der Bootloader wieder die alte.
extern "C" bool verifyRollbackLater() { return true; }
static void confirmFirmware() {
  static bool done = false;
  if (done) return;
  done = true;
  // nur, wenn die laufende Fassung noch auf Bestätigung wartet - sonst würde nach einem
  // frischen Update die noch nie gestartete neue Fassung als gut markiert
  esp_ota_img_states_t st;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    dlog("[OTA] neue Firmware laeuft, Update bestaetigt");
  }
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);        // ohne offenen Seriellen Monitor nie warten (sonst Aussetzer)
#endif
  delay(300);
  diagInit();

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
  if (!LittleFS.begin(true)) dlog("[FS] LittleFS nicht verf\xC3\xBCgbar (Partitionsschema?)");
  diagAfterFs();
  if (!esp_ota_get_next_update_partition(nullptr))
    dlog("[Diag] WARNUNG: kein Update-Bereich - Web-Update unmoeglich. Partition Scheme 'Minimal SPIFFS (... with OTA)' waehlen");
  loadStations();
  initAdminPass();
  curStation = constrain(prefs.getInt("station", 0), 0, NUM_STATIONS - 1);
  volume     = constrain(prefs.getInt("volume", VOL_DEFAULT), 0, VOL_MAX);
  contrast   = constrain(prefs.getInt("contrast", 200), 0, 255);
  schedMode  = min<uint8_t>(prefs.getUChar("schMode", 0), 2);
  dispStyle  = min<uint8_t>(prefs.getUChar("dSty", 0), DISP_N);
  if (dispStyle == DISP_N) { dispAuto = true; dispStyle = 1; }
  sbClock    = prefs.getBool("sbClk", false);
  al.on      = prefs.getBool("alOn", false);
  al.t       = min<uint16_t>(prefs.getUShort("alT", 6 * 60 + 30), 1439);
  al.days    = prefs.getUChar("alD", 0x1F) & 0x7F;
  al.vol     = constrain((int)prefs.getUChar("alV", 8), 1, VOL_MAX);
  alUrl      = prefs.getString("alU", "");
  if (prefs.getBytesLength("eq") == 3) prefs.getBytes("eq", eqGain, 3);
  for (int i = 0; i < 3; i++) eqGain[i] = constrain(eqGain[i], -EQ_MAX, EQ_MAX);
  eqDirty = true;
  schedOn    = min<uint16_t>(prefs.getUShort("schOn", 7 * 60), 1439);
  schedOff   = min<uint16_t>(prefs.getUShort("schOff", 22 * 60), 1439);
  // Zeitserver als IP-Adresse: so braucht SNTP keine Namensauflösung. Gleichzeitige DNS-Abfragen von
  // SNTP und Stream-Verbindung führten beim Start zu einem assert in lwIP (Speicherabzug 1.10.1).
  // 162.159.200.123 / .1 = time.cloudflare.com, 216.239.35.0 = time.google.com (Anycast)
  configTzTime(TZ_INFO, "162.159.200.123", "216.239.35.0", "162.159.200.1");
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
  WiFi.onEvent([](arduino_event_id_t ev, arduino_event_info_t info) {
    static uint8_t lastReason = 0;
    static uint32_t lastT = 0;
    if (ev == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
      uint8_t r = info.wifi_sta_disconnected.reason;
      dg.wifiDrops++;
      dg.lastWifiReason = r;
      if (r != lastReason || millis() - lastT > 30000) {        // Wiederholungen nicht jedes Mal protokollieren
        dlog("[WLAN] getrennt: %s (%u)", WiFi.disconnectReasonName((wifi_err_reason_t)r), r);
        lastReason = r; lastT = millis();
      }
    } else if (ev == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
      dlog("[WLAN] verbunden mit %s, IP %s, %d dBm, Kanal %d", WiFi.SSID().c_str(),
           WiFi.localIP().toString().c_str(), WiFi.RSSI(), WiFi.channel());
      lastReason = 0;
    }
  });

  String ssid = prefs.getString("ssid", "");
  bool ok = false;
  if (ssid.length()) ok = connectWifi(ssid, prefs.getString("pass", ""), true);

#if RR_S3
  xTaskCreatePinnedToCore(audioTask, "audio", 16384, nullptr, 2, &audioTaskH, 1);   // TLS braucht Stack; Kern 1, Decoder auf Kern 0
#else
  xTaskCreate(audioTask, "audio", 12288, nullptr, 3, &audioTaskH);
#endif

  setupWeb();
  bool bootStandby = rtcStandby == SB_MAGIC && esp_reset_reason() != ESP_RST_POWERON;
  if (ok && bootStandby) {                         // war vor dem Neustart in Standby: still bleiben
    startMdns(); screen = SCR_RADIO; standbyDisplay(true);
  } else if (ok) { startMdns(); screen = SCR_RADIO; playStation(curStation); }
  else    { message("Kein WLAN", "Bitte einrichten"); delay(1500); startPortal(); }
  dirty = true;
}

void loop() {
  uint32_t now = millis();
  static uint32_t lastCpu = 0;
  if (now - lastCpu >= 5000) { lastCpu = now; cpuStatsUpdate(); }

  server.handleClient();
  if (arduinoOtaOn && !portalActive) ArduinoOTA.handle();   // blockiert nur während eines IDE-Updates
  if (portalActive) dns.processNextRequest();
  static uint32_t loopStart = now;
  if (now - loopStart > 20000) confirmFirmware();
  if (restartAt && (int32_t)(now - restartAt) >= 0) { confirmFirmware(); delay(100); ESP.restart(); }
  if (otaRunning) { delay(1); return; }            // während des Updates nichts anderes tun

  // Diagnose: Zusammenfassung alle 5 min, Warnungen sofort
  static uint32_t lastSum = 0, lastHeapWarn = 0, lastHangWarn = 0;
  if (now - lastSum >= 300000UL || (lastSum == 0 && now > 60000)) { lastSum = now; diagSummary(); }
  if (ESP.getFreeHeap() < 20000 && now - lastHeapWarn > 60000) {
    lastHeapWarn = now;
    dlog("[Diag] WARNUNG: nur noch %u KB Speicher frei (Block %u KB)", ESP.getFreeHeap() / 1024,
         ESP.getMaxAllocHeap() / 1024);
  }
  int32_t sinceBeat = (int32_t)(now - dgBeat);
  if (sinceBeat > 15000 && now - lastHangWarn > 60000) {
    lastHangWarn = now;
    dlog("[Diag] WARNUNG: Audio-Task reagiert seit %ld s nicht", (long)(sinceBeat / 1000));
  }
  if (sinceBeat > 90000 && wantPlay) {              // hängt endgültig: neu starten, spielt danach weiter
    dlog("[Diag] Audio-Task haengt -> Neustart");
    delay(200);
    ESP.restart();
  }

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

  // An-/Auszeit
  static uint32_t lastSched = 0;
  if (now - lastSched > 5000) { lastSched = now; checkSchedule(); }
  if (dispWakeUntil && (int32_t)(now - dispWakeUntil) >= 0) {
    dispWakeUntil = 0;
    if (dispSleep && !standby) u8g2.setPowerSave(1);
  }

  alarmTick();
  sleepFade(now);
  static uint32_t lastAuto = 0;
  if (dispAuto && now - lastAuto > 120000) { lastAuto = now; nextAutoStyle(); dirty = true; }
  static uint32_t lastClk = 0;
  if (standby && sbClock && !dispSleep && now - lastClk > 1000) {   // Uhr: nur bei neuer Minute zeichnen
    lastClk = now;
    static int shownMin = -1;
    int m = -1;
    nowMinutes(m);
    if (m != shownMin) { shownMin = m; drawStandbyClock(); }
  }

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
    int tw = u8g2.getUTF8Width(rowText());
    if (tw > 128 && playState == PS_PLAYING && pendingStation < 0) {
      scrollX += 2;
      if (scrollX >= tw + 24) { scrollX = 0; scrollT = now + 1500; }
      else scrollT = now + 80;
      dirty = true;
    }
  }

  // periodisch neu zeichnen (Status, WLAN-Balken, Cursor, Overlay-Ende)
  static uint32_t lastDraw = 0;
  uint32_t period = screen == SCR_WIFI_PASS ? 200 : (playState == PS_BUFFERING ? 300 : 1000);
  if (screen == SCR_RADIO && dispStyle >= 1 && pendingStation < 0) period = 70;   // Animationen ~14 Bilder/s
  if (now - lastDraw > period) dirty = true;
  static PlayState lastPs = PS_STOPPED;
  if (playState != lastPs) { lastPs = playState; dirty = true; }

  if (dirty && !standby) { dirty = false; lastDraw = now; render(); }

  delay(5);
}
