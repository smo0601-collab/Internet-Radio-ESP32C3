// Prüft Wecker-, Zeitplan- und Listen-Logik auf dem PC. Der Code wird per run.sh direkt aus dem
// Sketch herausgeschnitten, getestet wird also das Original.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>
using std::max; using std::min;
struct String : std::string {
  using std::string::string; String() {} String(const std::string &s) : std::string(s) {}
  explicit String(int v) : std::string(std::to_string(v)) {}
  bool startsWith(const char *p) const { return rfind(p, 0) == 0; }
  int indexOf(char c, int f) const { auto p = find(c, f); return p == npos ? -1 : (int)p; }
  int indexOf(char c) const { return indexOf(c, 0); }
  String substring(int a) const { return substr(min((size_t)a, size())); }
  String substring(int a, int b) const { a = min(a, (int)size()); b = min(b, (int)size()); return b > a ? String(substr(a, b - a)) : String(); }
  void replace(const char *a, const char *b) { size_t p; while ((p = find(a)) != npos) std::string::replace(p, strlen(a), b); }
  void trim() { while (size() && isspace((uint8_t)back())) pop_back(); while (size() && isspace((uint8_t)front())) erase(0, 1); }
  int toInt() const { return atoi(c_str()); }
};
#define constrain(x, a, b) ((x) < (a) ? (a) : ((x) > (b) ? (b) : (x)))
static uint32_t ms = 1000; static uint32_t millis() { return ms; }
static struct tm clk;
static bool clkOk = true;
static bool getLocalTime(struct tm *t, int) { *t = clk; return clkOk; }
static void dlog(const char *, ...) {}
struct { void putBool(const char *, bool) {} void putUShort(const char *, int) {} void putUChar(const char *, int) {} void putString(const char *, const String &) {} } prefs;
struct { void setPowerSave(int) {} void setContrast(int) {} } u8g2;
#define VOL_DEFAULT 8
#define VOL_MAX 20
#define MAX_STATIONS 50
struct StationEntry { String name, url; };
static std::vector<StationEntry> stations = { {"A", "http://a"}, {"B", "http://b"}, {"C", "http://c"} };
#define NUM_STATIONS ((int)stations.size())
enum PlayState : uint8_t { PS_STOPPED, PS_CONNECTING, PS_PLAYING, PS_ERROR, PS_BUFFERING } playState = PS_STOPPED;
enum CmdType : uint8_t { CMD_PLAY, CMD_STOP, CMD_VOL, CMD_RELEASE, CMD_BEEP };
enum Screen : uint8_t { SCR_RADIO, SCR_ALARM } screen = SCR_RADIO;
static int volume = 5, curStation = 0, sleepSel = 0, contrast = 200, lastVol = -1, played = -1, beeps = 0;
static bool standby = false, dispSleep = false, dispAuto = false, dirty = false, wantPlay = false, portalActive = false;
static uint32_t sleepAt = 0, dispWakeUntil = 0;
static void audioSend(CmdType t, int a = 0) { if (t == CMD_VOL) lastVol = a; if (t == CMD_BEEP) beeps++; if (t == CMD_PLAY) played = a; if (t == CMD_STOP) played = -1; }
static void scheduleSave() {}
static void standbyDisplay(bool on) { standby = on; }
static void message(const char *, const char *) {}
static void delay(int) {}
static void playStation(int i) { curStation = i; wantPlay = true; playState = PS_CONNECTING; audioSend(CMD_PLAY, i); }
static uint16_t schedOn = 7 * 60, schedOff = 22 * 60;
static int alarmFadeLevel(uint32_t, int);
#include "sketch_teile.inc"

static void at(int wday, int yday, int h, int m) { clk = {}; clk.tm_year = 126; clk.tm_wday = wday; clk.tm_yday = yday; clk.tm_hour = h; clk.tm_min = m; }
static void run(uint32_t dt, int steps = 1) { for (int i = 0; i < steps; i++) { ms += dt; alarmTick(); sleepFade(ms); } }

int main() {
  // Wecker Mo-Fr 06:30, Sender per URL, aus dem Standby
  al.on = true; al.t = 390; al.days = 0x1F; al.vol = 12; alUrl = "http://c"; standby = true;
  at(0, 10, 6, 30); run(2000); assert(!alState);                       // Sonntag: nein
  at(1, 11, 6, 29); run(2000); assert(!alState);
  at(1, 11, 6, 30); screen = SCR_ALARM; run(2000); assert(!alState);   // beim Einstellen: nein
  screen = SCR_RADIO; run(2000);
  assert(alState == AL_RING && !standby && curStation == 2 && lastVol == 1 && volume == 12);
  playState = PS_PLAYING; run(1000, 22); assert(lastVol > 3 && lastVol < 9);
  run(1000, 30); assert(lastVol == 12 && !alFade && beeps == 0);
  alarmSnooze(); assert(standby && !alState && volume == 5 && lastVol == 5 && played == -1);
  run(1000, 100); assert(!alState);                                    // klingelt in derselben Minute nicht erneut
  at(1, 11, 6, 39); run(1000, 445); assert(alState == AL_RING && !standby);
  // Sender spielt nicht -> Weckton
  playState = PS_ERROR; run(1000, 26); assert(alState == AL_BEEP && beeps == 1 && lastVol >= 10);
  enterStandby(true); assert(!alState && standby && volume == 5 && !alSnoozeAt);
  run(1000, 700); assert(!alState);
  // einmalig, Ende nach 60 min
  al.days = 0; at(6, 20, 6, 30); run(2000); assert(alState && !al.on);
  playState = PS_PLAYING; run(10000, 361); assert(!alState && standby);
  // ohne Uhrzeit kein Alarm
  al.on = true; al.days = 0x7F; clkOk = false; at(2, 30, 6, 30); run(2000, 3); assert(!alState); clkOk = true;
  // millis()-Überlauf beim Schlummern
  ms = 0xFFFFFFFFu - 60000; run(2000); assert(alState); alarmSnooze(); at(2, 30, 6, 40);
  run(1000, 500); assert(!alState); run(1000, 60); assert(alState); enterStandby(true);
  // Schlaf-Timer blendet aus und stellt die Lautstärke wieder her
  enterStandby(false); al.on = false; volume = 10; lastVol = 10; sleepAt = ms + 60000;
  run(1000, 25); assert(lastVol == 10); run(1000, 20); assert(lastVol < 6);
  sleepAt = 0; run(1000); assert(lastVol == 10);
  // Aus-Zeit über Mitternacht
  assert(inOffWindow(23 * 60) && inOffWindow(60) && !inOffWindow(12 * 60) && !inOffWindow(7 * 60));
  assert(parseHm("06:05", 9) == 365 && parseHm("24:00", 9) == 9 && parseHm("", 9) == 9 && parseHm("6:5", 9) == 9);
  // Senderliste
  std::vector<StationEntry> v; String err; int skip = 0;
  assert(parseStations("X\thttp://x\r\nY\thttp://y\n", v, err) && v.size() == 2 && v[0].url == "http://x");
  assert(!parseStations("X\thttp://x\nkaputt\n", v, err));
  assert(parseStations("X\thttp://x\nkaputt\nF\tftp://f\nY\thttp://y", v, err, &skip) && v.size() == 2 && skip == 2);
  assert(!parseStations("", v, err, &skip));
  puts("Logik-Tests: ok");
}
