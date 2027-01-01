/* ================================================================
   CadDial - Bediengeraet fuer SolidCraft, ArtCraft und andere CAD-
   Programme mit dem Elecrow CrowPanel 1.46"
   Meldet sich per USB-Kabel oder Bluetooth als Maus + Tastatur an.

   Bedienung
     Drehring          Funktion des Modus (Zoom, Drehen, Bild, Seite ...)
     Knopf kurz        naechster Modus
     Knopf lang        Programm, Einstellungen, Ausschalten (drehen, druecken)
     Modus Bewegen     Finger in der Mitte = Mauszeiger, Tippen = Linksklick, Ring = Kippen
     Mitte antippen    oben naechster Modus, unten naechste Tastenseite
     Wischen (Mitte)   Ansicht bewegen, nur wenn in den Einstellungen an
     Tippen (Mitte)    naechste Tastenseite
     Tippen (Rand)     Taste ausloesen
     3x tippen (Mitte) Claude-Anzeige an und aus, geht auch mit dem Knopf

   Arduino IDE: ESP32-Paket 3.3.8, Bibliotheken LovyanGFX (1.3.2)
   und Adafruit NeoPixel (1.16.0)
     Board              ESP32S3 Dev Module
     USB Mode           USB-OTG (TinyUSB)
     USB CDC On Boot    Enabled
     Flash Size         16MB
     Partition Scheme   16M Flash (3MB APP/9.9MB FATFS)
     PSRAM              OPI PSRAM
   ================================================================ */
#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <tusb.h>
#include <USB.h>
#include <USBHIDMouse.h>
#include <USBHIDKeyboard.h>
#include <Adafruit_NeoPixel.h>
#include <LovyanGFX.hpp>

#if ARDUINO_USB_MODE
#error "Bitte Werkzeuge > USB Mode > USB-OTG (TinyUSB) einstellen."
#endif

#include "panel.h"
#include "profile.h"
#include "drag.h"
#include "settings.h"
#include "ui.h"
#include "claude.h"
#include "projekte.h"
#include "pc.h"
#include "ble.h"

// ---------- Einstellungen ----------
// Tempo, Drehrichtung, Helligkeit und Bildlage stehen im Menue am Geraet (settings.h).
#define VERSION "1.15.1"
static constexpr int KNOB_STEP  = 24;    // Mausweg pro Raste bei Tempo 5
static constexpr int SWIPE_GAIN = 2;     // Mausweg pro Pixel bei Tempo 5
static constexpr int SCROLL_PX  = 22;    // Wischweg pro Radschritt beim Rollen
static constexpr uint32_t DIM_MS = 5UL * 60 * 1000;   // Display nach 5 min dimmen

// ---------- Pins des CrowPanel 1.46" ----------
enum { P_ENC_A = 45, P_ENC_B = 42, P_KEY = 41, P_LED = 48, P_LED_N = 8, P_BL = 46,
       P_PWR1 = 1, P_PWR2 = 2, P_PWRLED = 40, P_RINGPWR = 17,
       P_TP_SDA = 6, P_TP_SCL = 7, P_TP_INT = 5, P_TP_RST = 13 };

class Lcd : public lgfx::LGFX_Device {
  PanelCrow146 panel;
  lgfx::Bus_SPI bus;
 public:
  Lcd() {
    auto b = bus.config();
    b.spi_host = SPI2_HOST;
    b.freq_write = 80000000;
    b.freq_read = 20000000;
    b.spi_3wire = true;
    b.pin_sclk = 10; b.pin_mosi = 11; b.pin_miso = -1; b.pin_dc = 3;
    bus.config(b);
    panel.setBus(&bus);
    auto p = panel.config();
    p.pin_cs = 9; p.pin_rst = 14;
    p.memory_width = p.panel_width = 360;
    p.memory_height = p.panel_height = 360;
    p.invert = false; p.rgb_order = true; p.readable = false;
    panel.config(p);
    setPanel(&panel);
  }
};

// USB startet schon vor setup(), der Geraetename muss daher vorher feststehen.
static struct UsbName { UsbName() { USB.productName("CadDial"); } } usbName;
USBHIDMouse mouse;
USBHIDKeyboard keyboard;
struct UsbHid {                         // schickt alles ueber USB oder ueber Bluetooth
  bool mac = false;
  bool ble = false;                     // true = gerade ueber Bluetooth
  const uint8_t* map = KeyboardLayout_de_DE;
  void keyDown(uint8_t k) { if (ble) bleKeyDown(k, map); else keyboard.press(k); }
  void keyUp(uint8_t k)   { if (ble) bleKeyUp(k, map);   else keyboard.release(k); }
  void btnSend(uint8_t set, uint8_t clear) {
    if (ble) bleButtons(set, clear);
    else if (set) mouse.press(set);
    else mouse.release(clear);
  }
  void wheel(int steps, int side) { if (ble) bleWheel(steps, side); else mouse.move(0, 0, steps, side); }
  void modDown(uint8_t m) {
#ifdef TEST_AUS
    return;                             // die Testfassung drueckt keine Tasten
#endif
    if (m & C) keyDown(KEY_LEFT_CTRL);
    if (m & S) keyDown(KEY_LEFT_SHIFT);
    if (m & A) keyDown(KEY_LEFT_ALT);
  }
  void modUp(uint8_t m) {
#ifdef TEST_AUS
    return;
#endif
    if (m & A) keyUp(KEY_LEFT_ALT);
    if (m & S) keyUp(KEY_LEFT_SHIFT);
    if (m & C) keyUp(KEY_LEFT_CTRL);
  }
  void tap(uint8_t m, uint8_t k) {
#ifdef TEST_AUS
    Serial.printf("CadDial Taste %d %d\n", m, k); return;
#endif
    bool cmd = mac && (m & C);          // am Mac heisst es Cmd + Z statt Strg + Z
    if (cmd) { m &= ~C; keyDown(KEY_LEFT_GUI); }
    if (m) modDown(m);
    if (m || cmd) delay(12);
    keyDown(k); delay(18); keyUp(k);
    if (m || cmd) delay(8);
    if (m) modUp(m);
    if (cmd) keyUp(KEY_LEFT_GUI);
  }
#ifdef TEST_AUS                         // die Testfassung fasst die echte Maus nicht an
  void btnDown(uint8_t b) { btn |= b; }
  void btnUp(uint8_t b)   { btn &= ~b; }
#else
  void btnDown(uint8_t b) { btnSend(b, 0); }
  void btnUp(uint8_t b)   { btnSend(0, b); }
#endif
  int sumX = 0, sumY = 0, btn = 0;       // nur zum Pruefen: Weg mit gedrueckter Taste
  uint32_t moved = 0;                   // nur zum Pruefen
  void move(int x, int y) {
    moved += abs(x) + abs(y);
#ifdef TEST_AUS
    if (btn) { sumX += x; sumY += y; }
#else
    if (ble) bleMove(x, y); else mouse.move(x, y, 0);
#endif
  }
  void wait(int ms)       { delay(ms); }
  uint32_t clicks = 0;                  // nur zum Pruefen
  void click() {
    clicks++;
#ifndef TEST_AUS
    btnDown(MOUSE_LEFT); delay(20); btnUp(MOUSE_LEFT);
#endif
  }
} hid;

static Lcd lcd;
static LGFX_Sprite canvas(&lcd);
static Adafruit_NeoPixel ring(P_LED_N, P_LED, NEO_GRB + NEO_KHZ800);
static Preferences prefs;
static Drag<UsbHid> drag(hid);

static int mode = 0, page = 0, profile = 0, menuSel = 0, pressedKey = -1;
static uint8_t wheelMod = 0;            // beim Rollen gehaltene Zusatztasten
static uint32_t wheelTime = 0;
static enum Screen { MAIN, MENU, SETUP, CLAUDE, PC } screen = MAIN;
static Claude claude;                   // letzte Meldung von Claude Code
static Settings cfg;
static int setSel = 0, pending = -1;    // pending: vom PC gemeldetes Programm
static bool setEdit = false, touching = false, tapBlocked = false, keyDown = false, redraw = true, dimmed = false;
static uint32_t lastUse = 0;

// ---------- Drehring ----------
static volatile int encCount = 0;
static volatile uint8_t encLast = 0;
static void IRAM_ATTR encIsr() {
  static const DRAM_ATTR int8_t T[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  uint8_t now = (digitalRead(P_ENC_A) << 1) | digitalRead(P_ENC_B);
  encCount = encCount + T[(encLast << 2) | now];
  encLast = now;
}
static int encSteps() {                 // ganze Rasten seit dem letzten Aufruf
  noInterrupts();
  int s = encCount / 4;
  encCount = encCount - s * 4;
  interrupts();
  return cfg.dir ? -s : s;
}

// ---------- Touch (CST816T) ----------
#ifdef TEST_AUS
static int simX, simY, simDx;           // nachgemachter Finger: TIPP x y dx
static uint32_t simAt = 0;
#endif
static bool touchRead(int& x, int& y) {
#ifdef TEST_AUS
  if (simAt) {
    uint32_t t = millis() - simAt;
    if (t > 200) return false;
    x = simX + simDx * (int)t / 200; y = simY;
    return true;
  }
#endif
  Wire.beginTransmission(0x15);
  Wire.write(0x02);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(0x15, 5) != 5) return false;
  uint8_t d[5];
  for (auto& v : d) v = Wire.read();
  if ((d[0] & 0x0F) == 0) return false;
  int rx = constrain(((d[1] & 0x0F) << 8) | d[2], 0, 359);
  int ry = constrain(((d[3] & 0x0F) << 8) | d[4], 0, 359);
  switch (cfg.bild) {
    case 1:  x = ry;       y = 359 - rx; break;
    case 2:  x = 359 - rx; y = 359 - ry; break;
    case 3:  x = 359 - ry; y = rx;       break;
    default: x = rx;       y = ry;
  }
  return true;
}
static void touchInit() {
  pinMode(P_TP_INT, INPUT_PULLUP);
  pinMode(P_TP_RST, OUTPUT);
  digitalWrite(P_TP_RST, LOW);  delay(10);
  digitalWrite(P_TP_RST, HIGH); delay(60);
  Wire.begin(P_TP_SDA, P_TP_SCL, 400000);
  Wire.beginTransmission(0x15);         // Schlafmodus des Touch-Chips abschalten
  Wire.write(0xFE); Wire.write(0x01);
  Wire.endTransmission();
}

// ---------- Nur im Programm ----------
// Das Hilfsprogramm meldet, was am PC vorne ist. Passt es nicht zum gewaehlten Programm, ruht das
// Hauptbild, damit im Browser oder auf dem Desktop nichts verstellt wird. Ohne Hilfsprogramm
// (keine Meldung seit 10 s) oder wenn es das Fenster nicht erkennen kann, wirkt alles wie immer.
static int front = -2;                  // Programm, das vorne ist. -1 = keins von uns, -2 = unbekannt
static uint32_t pcSeen = 0;             // letzte Zeile vom PC
#ifdef TEST_AUS
static bool offen = false;
#endif
static bool paused() {
#ifdef TEST_AUS
  if (offen) return false;
#endif
  return cfg.nur && front != -2 && front != profile && pcSeen && millis() - pcSeen < 10000;
}

// ---------- Hilfen ----------
static void showRing() {
  ring.setBrightness(setRing(cfg));
  // Im Hauptbild die Farbe vom Logo des Programms, im Menue schon die vom markierten
  int p = screen == MAIN ? profile : screen == MENU ? menuSel - M_APPS : -1;
  for (int i = 0; i < P_LED_N; i++)
    ring.setPixelColor(i, screen == CLAUDE ? claudeRing(claudeNow(claude, millis()), i, millis())
                        : screen == PC     ? pcRing(pcStand, millis())
                        : p < 0            ? 0x303030
                        : screen == MAIN && paused() ? profileRing(PROFILES[p], i) >> 3 & 0x1F1F1F      // Pause: nur noch schwach
                                                     : profileRing(PROFILES[p], i));
  ring.show();
}
static void used() {
  lastUse = millis();
  if (dimmed) { dimmed = false; ledcWrite(P_BL, setBacklight(cfg)); showRing(); }
}
static void wheelRelease() {
  if (wheelMod) { hid.modUp(wheelMod); wheelMod = 0; }
}
static void letGo() { drag.release(); wheelRelease(); }

static void wheel(uint8_t mod, int steps, int side, uint32_t now) {
  drag.release();
  if (mod != wheelMod) {
    wheelRelease();
    if (mod) { hid.modDown(mod); delay(10); wheelMod = mod; }
  }
#ifndef TEST_AUS
  hid.wheel(constrain(steps, -40, 40), constrain(side, -10, 10));
#endif
  wheelTime = now;
}
static void sendAction(const Action& a) {
  letGo();
  if (paused() || (!a.text && !a.key)) return;               // Feld ohne Belegung
  if (a.text) {                         // Befehl eintippen, vorher laufenden abbrechen
    hid.tap(0, KEY_ESC); delay(30);
    for (const char* c = a.text; *c; c++) { hid.tap(0, *c); delay(8); }
    hid.tap(0, KEY_RETURN);
  } else {
    hid.tap(a.mod, a.key);
  }
}

// ---------- Was sich jedes Programm merkt ----------
static struct { uint8_t mode, page, tempo; } memo[PROFILE_COUNT];   // Modus und Seite bis zum Ausschalten
struct NvsKey {                         // "t_SolidCraft" = Tempo, "k_SolidCraft" = eigene Tasten (hoechstens 15 Zeichen)
  char s[16];
  NvsKey(char kind, int p) { snprintf(s, sizeof(s), "%c_%s", kind, PROFILES[p].name); }
};

// ---------- Worauf sich CadDial am Computer einstellt ----------
static const uint8_t* const LAYOUT_MAP[LAYOUT_COUNT] = {     // Reihenfolge wie LAYOUTS
  KeyboardLayout_de_DE, KeyboardLayout_en_US, KeyboardLayout_es_ES, KeyboardLayout_fr_CH, KeyboardLayout_fr_FR, KeyboardLayout_it_IT,
  KeyboardLayout_pt_PT, KeyboardLayout_sv_SE, KeyboardLayout_da_DK, KeyboardLayout_hu_HU, KeyboardLayout_pt_BR,
};
static int toldMac = 0, toldLayout = 1; // vom Hilfsprogramm gemeldet, gilt bei "auto". Ohne Meldung: PC, Deutsch
static int layoutNow() { return cfg.tast ? cfg.tast : toldLayout; }
static void applySystem() {
  hid.mac = cfg.rechner ? cfg.rechner == 2 : toldMac;
  hid.map = LAYOUT_MAP[layoutNow() - 1];
  keyboard.begin(hid.map);
}
static bool btSafe = true;              // false = Bluetooth ist beim letzten Start abgestuerzt
static const char* setupFoot() {
  static char s[32];
  if (setSel == S_TEMPO)                      snprintf(s, sizeof(s), "nur %s", PROFILES[profile].name);
  else if (setSel >= S_BEWEG && setSel <= S_SCHIEB) return "Empfindlichkeit";
  else if (setSel == S_WISCH) return "bewegt die Ansicht";
  else if (setSel == S_RECH && !cfg.rechner)  snprintf(s, sizeof(s), "jetzt %s", hid.mac ? "Mac" : "PC");
  else if (setSel == S_TAST && !cfg.tast)     snprintf(s, sizeof(s), "jetzt %s", LAYOUTS[layoutNow() - 1].name);
  else if (setSel == S_BT) return !cfg.bt ? "nur USB" : !btSafe ? "Fehler: aus und an" : bleState() == BLE_READY ? (hid.ble ? "verbunden" : "verbunden, USB aktiv") : "bereit zum Koppeln";
  else return "Knopf = OK";
  return s;
}

static void loadSettings() {
  for (auto& r : SET_ROWS) cfg.*r.val = setLimit(prefs.getInt(r.key, cfg.*r.val), r.lo, r.hi);
  for (int i = 0; i < PROFILE_COUNT; i++) {
    memo[i].tempo = setLimit(prefs.getInt(NvsKey('t', i).s, cfg.tempo), 1, 10);
    NvsKey k('k', i);
    size_t n = prefs.isKey(k.s) ? prefs.getBytesLength(k.s) : 0;
    if (!n) continue;
    std::vector<uint8_t> b(n);
    prefs.getBytes(k.s, b.data(), n);
    ownUnpack(i, b.data(), n);
  }
}
static void saveSettings() {            // schreibt nur, was sich geaendert hat
  for (auto& r : SET_ROWS)
    if (r.val != &Settings::tempo && prefs.getInt(r.key, -1) != cfg.*r.val) prefs.putInt(r.key, cfg.*r.val);
  if (memo[profile].tempo != cfg.tempo) {
    memo[profile].tempo = cfg.tempo;
    prefs.putInt(NvsKey('t', profile).s, cfg.tempo);
  }
}
static bool saveKeys(int p) {
  NvsKey k('k', p);
  if (own[p].empty()) return !prefs.isKey(k.s) || prefs.remove(k.s);
  auto b = ownPack(p);
  return prefs.putBytes(k.s, b.data(), b.size()) == b.size();
}
static void powerOff();
static void setProfile(int i) {
  if (i != profile) {
    memo[profile].mode = mode; memo[profile].page = page;
    profile = i;
    mode = memo[i].mode; page = memo[i].page;
  }
  cfg.tempo = memo[i].tempo;
  redraw = true;
}

// ---------- Lichtring blinkt, wenn Claude wartet oder fertig ist ----------
static char hint = 0;                   // Q = wartet, F = fertig, 0 = nichts
static int hintCount = 0;
static uint32_t hintAt = 0;
static void hintStart(char code) { hint = code; hintCount = 0; hintAt = millis(); }
static void hintTick(uint32_t now) {
  static int shown = -1;                // zuletzt gezeigter Schritt, -1 = Ring wie immer
  int step = -1;
  if (hint && (screen == CLAUDE || !cfg.hint || (hint == 'Q' && claudeNow(claude, now) != 'Q'))) hint = 0;
  if (hint) {
    uint32_t t = now - hintAt;
    if (t < 1500) step = t / 250;       // dreimal an und aus
    else if (hint == 'F' || hintCount >= 5) hint = 0;
    else if (t > 10000) { hintAt = now; hintCount++; step = 0; }     // wartet er weiter: noch fuenfmal erinnern
  }
  if (step == shown) return;
  shown = step;
  if (step < 0 && !dimmed) { showRing(); return; }
  ring.setBrightness(setRing(cfg));
  ring.fill(step >= 0 && step % 2 == 0 ? ringColor(claudeColor(hint)) : 0);
  ring.show();
}

// ---------- Tasten-Editor am PC ----------
// Befehle und Antworten mit Tabulator getrennt, jede Antwort endet mit OK, ENDE oder FEHLER.
static Stream* io = &Serial;             // dorthin gehen die Antworten: USB-Kabel oder Bluetooth
static bool handleEditor(char* line) {
  char* f[8] = {line};
  int n = 1;
  for (char* c = line; *c && n < 8; c++) if (*c == '\t') { *c = 0; f[n++] = c + 1; }
  auto num = [&](int i) { return i < n && *f[i] ? atoi(f[i]) : -1; };
  if (!strcmp(f[0], "PROGRAMME")) {
    for (auto& p : PROFILES)
      io->printf("P\t%s\t%06X\t%d\t%u\n", p.name, (unsigned)p.rgb, p.pages, (unsigned)own[&p - PROFILES].size());
    io->printf("ENDE\n");
    return true;
  }
  if (!strcmp(f[0], "VORN")) {          // VORN <Programm, - = keins davon, ? = nicht erkennbar>
    if (n != 2 || !*f[1]) { io->printf("FEHLER\tAngaben ungueltig\n"); return true; }
    front = !strcmp(f[1], "?") ? -2 : profileByName(f[1]);
    io->printf("OK\n");
    return true;
  }
  if (!strcmp(f[0], "SYSTEM")) {        // SYSTEM <pc|mac> <Tastatur, - = unbekannt>
    int m = n != 3 ? -1 : !strcmp(f[1], "mac") ? 1 : !strcmp(f[1], "pc") ? 0 : -1;
    if (m < 0) { io->printf("FEHLER\tAngaben ungueltig\n"); return true; }
    int k = layoutByCode(f[2]);
    if (m != toldMac) { toldMac = m; prefs.putInt("smac", m); }
    if (k && k != toldLayout) { toldLayout = k; prefs.putInt("skb", k); }
    applySystem();
    if (screen == SETUP) redraw = true;
    io->printf("OK\n");
    return true;
  }
  if (!strcmp(f[0], "PC?") || !strcmp(f[0], "PC")) {         // Antwort: OK und ob die Anzeige zu sehen ist
    if (!f[0][2]) {
      int v[3];
      for (int i = 0; i < 3; i++) v[i] = i + 1 < n && !strcmp(f[i + 1], "-1") ? -1 : num(i + 1) < 0 ? 999 : num(i + 1);
      const char* t[3] = {f[5], f[6], f[7]};
      uint32_t old = pcRing(pcStand, millis());
      if (n != 8 || !pcStand.setze(v, f[4], t, millis())) { io->printf("FEHLER\tAngaben ungueltig\n"); return true; }
      if (screen == PC) {
        used();                         // bleibt hell, solange der PC laeuft
        redraw = true;
        if (pcRing(pcStand, millis()) != old) showRing();
      }
    }
    io->printf("OK\t%d\n", screen == PC);
    return true;
  }
  if (!strcmp(f[0], "PROJEKTE") || !strcmp(f[0], "PROJEKT")) {
    bool ok = f[0][7] ? n == 3 && projekte.beginn(num(1), f[2]) : n == 5 && projekte.zeile(num(1), f[2], f[3], f[4]);
    if (projekte.offen && projekte.erwartet < 0) redraw = true;
    io->printf(ok ? "OK\n" : "FEHLER\tAngaben ungueltig\n");
    return true;
  }
  bool list = !strcmp(f[0], "TASTEN"), set = !strcmp(f[0], "SETZE"), back = !strcmp(f[0], "ZURUECK"), show = !strcmp(f[0], "ZEIGE");
  if (!list && !set && !back && !show) return false;
  int p = n > 1 ? profileByName(f[1]) : -1;
  if (p < 0) { io->printf("FEHLER\tProgramm unbekannt\n"); return true; }
  const Profile& pr = PROFILES[p];
  if (list) {
    for (int s = 0; s < pr.pages; s++) {
      io->printf("S\t%d\t%s\n", s, pr.page[s].name);
      for (int i = 0; i < 6; i++) {
        Action a = keyAt(p, s, i);
        io->printf("T\t%d\t%d\t%d\t%d\t%d\t%s\t%s\n", s, i, ownFind(p, s, i) ? 1 : 0, a.mod, a.key, a.label, a.text ? a.text : "");
      }
    }
    io->printf("ENDE\n");
    return true;
  }
  if (show) {                           // Seite am Geraet zeigen, waehrend sie bearbeitet wird
    int s = num(2);
    if (s < 0 || s >= pr.pages || screen == SETUP || touching || drag.active()) { io->printf("FEHLER\tgerade nicht moeglich\n"); return true; }
    letGo();
    screen = MAIN;
    pending = -1;
    setProfile(p);
    page = s;
    used();
    showRing();
    io->printf("OK\n");
    return true;
  }
  auto old = own[p];
  bool ok = true;
  if (set) ok = n == 8 && ownSet(p, num(2), num(3), num(4), num(5), f[6], f[7]);
  else if (n == 2) ownClear(p);
  else if (n == 4) ownClear(p, num(2) < 0 ? 99 : num(2), num(3));
  else ok = false;
  if (!ok) io->printf("FEHLER\tAngaben ungueltig\n");
  else if (!saveKeys(p)) { own[p] = old; io->printf("FEHLER\tSpeicher voll\n"); }
  else io->printf("OK\n");
  redraw = true;
  return true;
}

// ---------- Mehrmals schnell tippen oder druecken ----------
// 3-mal: Claude-Anzeige an und aus. 5-mal: PC-Anzeige an und aus.
// Die ersten beiden Male wirken noch wie sonst (naechste Seite, naechster Modus).
// Darum wird der Stand von vorher gemerkt und beim dritten Mal zurueckgeholt.
static struct { int profile, mode, page, screen; uint32_t last; } before;
static Burst byKnob, byFinger;          // Knopf und Finger zaehlen getrennt
static uint32_t threeAt = 0;            // dreimal erkannt: kurz warten, ob noch zwei folgen
static uint32_t pcSince = 0;            // PC-Anzeige offen seit

static void showScreen(int want) {
  letGo();
  projekte.offen = false;
  if (want == PC && screen != PC) pcSince = millis();
  screen = (Screen)want;
  showRing();
  redraw = true;
}
// true = dieses Tippen gehoert zu einer Folge und soll sonst nichts bewirken
static bool burst(Burst& b, uint32_t now) {
  static uint32_t done = 0;
  if (now - before.last > Burst::GAP) before = {profile, mode, page, screen, now};
  before.last = now;
  int n = b.hit(now);
  if (done && now - done < 500) return true;                 // Finger und Knopf haben beide gezaehlt
  if (n < 3) return false;
  letGo();
  if (before.profile == profile) { mode = before.mode; page = before.page; }
  redraw = true;
  if (n < 5) { threeAt = now ? now : 1; return true; }
  threeAt = 0;
  byKnob.n = byFinger.n = 0;
  done = now ? now : 1;
  showScreen(before.screen == PC ? MAIN : PC);
  return true;
}
static void burstTick(uint32_t now) {
  if (!threeAt || now - threeAt < 350) return;
  threeAt = 0;
  showScreen(before.screen == CLAUDE ? MAIN : CLAUDE);
}

#ifdef TEST_AUS
static uint32_t slowest = 0;
#endif

// ---------- Meldungen vom PC (caddial-auto): "APP SolidCraft" ----------
static bool usbHost();
#ifdef TEST_AUS
static bool nurBt = false;              // tut so, als haenge kein Computer am Kabel
static unsigned usbWeg = 0;             // USB ist bis dahin wirklich abgemeldet
#endif
struct LineIn {                          // sammelt Zeichen, bis eine Zeile fertig ist
  char line[128];
  size_t len = 0;
  bool add(char c) {
    if (c != '\n') {
      if (len < sizeof(line)) line[len] = c;
      len++;                            // zu lange Zeilen zaehlen weiter und fallen unten raus
      return false;
    }
    bool ok = len < sizeof(line);
    if (ok) line[len] = 0;
    len = 0;
    return ok;
  }
};
#ifdef TEST_AUS
static void handleButton(uint32_t now);
#endif
static void handleLine(char* line) {
  pcSeen = millis() ? millis() : 1;
  if (!strncmp(line, "APP ", 4) && cfg.autom)
    for (int i = 0; i < PROFILE_COUNT; i++) if (!strcmp(line + 4, PROFILES[i].name)) pending = i;
  if (!strncmp(line, "CLAUDE ", 7)) {
    char old = claudeNow(claude, millis());
    if (claudeParse(line, claude, millis())) {
      if (screen == CLAUDE) {
        if (claude.code != old) {
          used();
          if (claude.code == 'Q') projekte.offen = false;  // Claude braucht dich
        }
        if (!projekte.offen) redraw = true;
      } else if (claude.code != old && cfg.hint) {
        if (claude.code == 'Q') hintStart('Q');
        if (claude.code == 'F' && (claudeWorks(old) || old == 'Q') && claude.sek >= 15) hintStart('F');   // nicht bei jeder kurzen Antwort
      }
    }
  }
#ifdef TEST_AUS
  if (!strcmp(line, "3X")) { static Burst t; for (int i = 0; i < 3; i++) burst(t, millis()); io->printf("CadDial Anzeige %d Modus %d Seite %d\n", screen, mode, page); }
  if (!strcmp(line, "5X")) { for (int i = 0; i < 5; i++) burst(byKnob, millis()); io->printf("CadDial Anzeige %d\n", screen); }
  if (!strcmp(line, "RAM")) io->printf("CadDial frei %u kleinster %u\n", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap());
  if (sscanf(line, "TIPP %d %d %d", &simX, &simY, &simDx) == 3) simAt = millis();
  if (!strcmp(line, "STAND")) { io->printf("CadDial Anzeige %d Modus %d Seite %d Maus %u Klicks %u Wischen %d offen %d vorne %d Pause %d Zug %d,%d Taste %d\n", screen, mode, page, (unsigned)hid.moved, (unsigned)hid.clicks, cfg.wisch, offen, front, paused(), hid.sumX, hid.sumY, hid.btn); simAt = 0; }
  if (!strncmp(line, "RAST ", 5)) encCount = encCount + 4 * atoi(line + 5);
  if (!strncmp(line, "PROG ", 5)) { pending = -1; setProfile(profileByName(line + 5)); }
  if (!strcmp(line, "OFFEN")) offen = true;
  if (!strcmp(line, "NURBT")) nurBt = true;
  if (sscanf(line, "USBWEG %u", &usbWeg) == 1) { usbWeg = millis() + usbWeg * 1000; io->println("CadDial USB ab"); io->flush(); delay(200); tud_disconnect(); }
  if (!strcmp(line, "NUMBT"))  { bleKeyDown(KEY_NUM_LOCK, hid.map); delay(30); bleKeyUp(KEY_NUM_LOCK, hid.map); io->printf("CadDial Num ueber Bluetooth, gesendet %u fehlt %u\n", (unsigned)bleSent(), (unsigned)bleFailed()); }
  if (!strcmp(line, "CRASH")) abort();
  if (!strcmp(line, "TIEF")) {          // zieht die Leitung vom Knopf so auf 0 V wie ein Druck
    io->printf("CadDial Knopf unten\n"); io->flush(); delay(50);
    gpio_set_level((gpio_num_t)P_KEY, 0); gpio_set_direction((gpio_num_t)P_KEY, GPIO_MODE_INPUT_OUTPUT_OD); delay(120);
    bool l = digitalRead(P_KEY) == LOW; handleButton(millis()); delay(30); handleButton(millis()); delay(500);
    gpio_set_level((gpio_num_t)P_KEY, 1); gpio_set_direction((gpio_num_t)P_KEY, GPIO_MODE_INPUT); delay(30); handleButton(millis()); delay(30); handleButton(millis());
    io->printf("CadDial Knopf wieder oben %d\n", l);
  }
  if (!strcmp(line, "WERTE")) io->printf("CadDial Start %d Claude %c %u Schritte %d %s | PC %d %d %d vor %u ms, %s, %s, %s\n", (int)esp_reset_reason(), claudeNow(claude, millis()), (unsigned)claude.sek, claude.schritte, claude.text,
    pcStand.wert[0], pcStand.wert[1], pcStand.wert[2], (unsigned)(pcStand.um ? millis() - pcStand.um : 0), pcStand.text[0], pcStand.text[1], pcStand.text[2]);
  if (!strcmp(line, "LISTE")) io->printf("CadDial Projekte %u\n", (unsigned)projekte.da.size());
  if (!strcmp(line, "NUMUSB")) { keyboard.press(KEY_NUM_LOCK); delay(30); keyboard.release(KEY_NUM_LOCK); io->println("CadDial Num ueber USB"); }
  if (!strcmp(line, "GRIFF")) bleInfo();
  if (!strcmp(line, "BT0")) cfg.bt = 0;           // nicht gespeichert
  if (!strcmp(line, "BT1")) cfg.bt = 1;
  if (!strcmp(line, "MAUSBT")) { for (int i = 0; i < 200; i++) { bleMove(i < 100 ? 1 : -1, 0); bleTick(millis()); delay(8); } io->printf("CadDial Weg gesendet %u fehlt %u\n", (unsigned)bleSent(), (unsigned)bleFailed()); }
  if (!strcmp(line, "WISCH0")) cfg.wisch = 0;     // nicht gespeichert
  if (!strcmp(line, "WISCH1")) cfg.wisch = 1;
  if (!strcmp(line, "KNOPF")) { mode = (mode + 1) % MODE_COUNT; redraw = true; }
  if (!strcmp(line, "AUS")) powerOff();
  if (!strcmp(line, "ZEIT")) { io->printf("CadDial laengster Durchlauf %u us\n", (unsigned)slowest); slowest = 0; }
  if (!strcmp(line, "WACH")) io->printf("CadDial wach %d\n", prefs.getInt("wach", -1));
#endif
  if (!strcmp(line, "BLUETOOTH")) io->printf("CadDial Bluetooth %d aktiv %d USB %d gesendet %u fehlt %u sicher %d\n", bleState(), hid.ble, usbHost(), (unsigned)bleSent(), (unsigned)bleFailed(), btSafe);
  if (!strncmp(line, "APP ", 4) || !strncmp(line, "CLAUDE ", 7) || !strcmp(line, "?")) io->printf("CadDial " VERSION " %s\n", PROFILES[profile].name);
  else handleEditor(line);
}
static void handleSerial() {
  static LineIn usb, funk;
  while (Serial.available()) if (usb.add(Serial.read())) handleLine(usb.line);
  // Haengt ein Computer am Kabel, gilt nur der: Ueber Bluetooth koennte ein anderer verbunden sein
  if (usbHost() || bleState() != BLE_READY) { bleText.drop(); funk.len = 0; }
  io = &bleText;
  while (bleText.available()) if (funk.add(bleText.read())) { handleLine(funk.line); bleText.flush(); }
  io = &Serial;
  // Nie mitten in einer Bewegung oder im Menue umschalten
  if (pending >= 0 && screen == MAIN && !touching && !drag.active() && !wheelMod) {
    setProfile(pending);
    pending = -1;
    if (!dimmed) showRing();
  }
}

// Welche Empfindlichkeit gilt: nur fuer Zoom, Drehen und Schieben. Rollen, Undo, Bild und Seite
// bleiben bei einem Schritt je Raste.
static int sensOf(const Mode& m) {
  if (m.type == D_DRAG) return strcmp(m.name, "Schieben") ? cfg.dreh : cfg.schieb;
  return m.type == D_WHEEL && !strcmp(m.name, "Zoom") ? cfg.zoom : 1;
}

static void handleKnob(uint32_t now) {
  int s = encSteps();
  if (!s) return;
  used();
  if (screen == MENU) {                 // Aufbau der Liste: siehe uiMenu
    menuSel = constrain(menuSel + s, 0, PROFILE_COUNT + M_APPS - 1);
    showRing();
    redraw = true;
    return;
  }
  if (screen == SETUP) {
    if (setEdit) {
      setChange(cfg, setSel, s);
      ledcWrite(P_BL, setBacklight(cfg));
      if (setSel == S_BILD) lcd.setRotation(cfg.bild);
      if (setSel == S_RECH || setSel == S_TAST) applySystem();
      showRing();
    } else {
      setSel = constrain(setSel + s, 0, S_COUNT - 1);
    }
    redraw = true;
    return;
  }
  if (screen == PC) return;             // hier hat der Ring keine Aufgabe
  if (screen == CLAUDE) {               // Uebersicht, woran gearbeitet wurde
    projekte.drehe(s, now);
    redraw = true;
    return;
  }
  if (paused()) return;
  const Profile& p = PROFILES[profile];
  const Mode& m = modeOf(p, mode);
  static int rest = 0;
  const Mode* tilt = mode == MODE_MOVE ? tiltOf(p) : nullptr;
  if (tilt) {                           // rechtsherum: mehr von oben, linksherum: mehr von unten
    wheelRelease();
    drag.add(tilt->nav, 0, setScale(s, cfg.dreh, KNOB_STEP * cfg.tempo / 5, rest), now);
    return;
  }
  switch (m.type) {
    case D_WHEEL: wheel(m.mod, setScale(s, sensOf(m), 1, rest) * p.zoomDir, 0, now); break;
    case D_DRAG:  wheelRelease(); drag.add(m.nav, setScale(s, sensOf(m), KNOB_STEP * cfg.tempo / 5, rest), 0, now); break;
    case D_KEYS: {
      letGo();
      const Key& k = s > 0 ? m.cw : m.ccw;
      for (int i = min(abs(s), 4); i > 0; i--) hid.tap(k.mod, k.key);
      break;
    }
  }
}

// Das Wecken ueber den Knopf ueberlebt den Neustart nach dem Schlaf. pinMode() macht daraus einen
// Interrupt ohne Ende, sobald der Knopf gedrueckt ist, und der Waechter startet das Geraet neu.
static void keyWakeOff() {
  gpio_wakeup_disable((gpio_num_t)P_KEY);
  gpio_intr_disable((gpio_num_t)P_KEY);
  gpio_set_intr_type((gpio_num_t)P_KEY, GPIO_INTR_DISABLE);
}

// ---------- Ausschalten ----------
// Der Knopf (GPIO41) kann den Chip nur aus dem leichten Schlaf wecken, nicht aus
// dem tiefen. Danach startet das Geraet neu und meldet sich frisch am USB an.
static void powerOff() {
  letGo();
  uiOff(canvas);
  canvas.pushSprite(0, 0);
  delay(1500);
  prefs.putInt("btprobe", 0);
  bleEnd();                             // Funk aus, bevor der Chip schlaeft
  tud_disconnect();
  detachInterrupt(P_ENC_A);
  detachInterrupt(P_ENC_B);
  ring.clear(); ring.show();
  ledcDetach(P_BL);
  pinMode(P_BL, OUTPUT); digitalWrite(P_BL, LOW);
  lcd.sleep();
  digitalWrite(P_RINGPWR, LOW);
  digitalWrite(P_PWR2, LOW);            // 5 V an den Buchsen I2C und UART
  for (int p : {P_BL, P_RINGPWR, P_PWR1, P_PWR2, P_PWRLED, P_KEY}) gpio_sleep_sel_dis((gpio_num_t)p);
  gpio_wakeup_enable((gpio_num_t)P_KEY, GPIO_INTR_LOW_LEVEL);
  esp_sleep_enable_gpio_wakeup();
  while (digitalRead(P_KEY) == LOW) delay(10);
  delay(50);
#ifdef TEST_AUS                         // nur zum Pruefen ohne Hand am Knopf
  esp_sleep_enable_timer_wakeup(8000000ULL);
  esp_light_sleep_start();
  prefs.putInt("wach", (int)esp_sleep_get_wakeup_cause());
#else
  do { esp_light_sleep_start(); delay(20); } while (digitalRead(P_KEY) == HIGH);
#endif
  for (int i = 0; i < 300 && digitalRead(P_KEY) == LOW; i++) delay(10);   // Loslassen abwarten
  delay(50);
  keyWakeOff();
  ESP.restart();
}

static void handleButton(uint32_t now) {
  static bool down = false, longDone = false;
  static uint32_t t = 0;
  bool k = digitalRead(P_KEY) == LOW;
  if (k != down && now - t > 25) {      // entprellt
    t = now;
    down = keyDown = k;
    if (k) {
      longDone = false;
      used();
      tapBlocked = true;                // der Finger drueckt den Knopf, er tippt nicht
      if (pressedKey >= 0) { pressedKey = -1; redraw = true; }
    } else if (!longDone) {
      letGo();
      if (screen != MENU && screen != SETUP && burst(byKnob, now)) return;
      projekte.offen = false;           // Knopf fuehrt aus der Liste zurueck zur Figur
      if (screen == MENU && menuSel == M_OFF) powerOff();
      if (screen == MENU && menuSel == M_SETUP) {
        screen = SETUP;
        setSel = 0;
        setEdit = false;
      } else if (screen == MENU) {
        setProfile(menuSel - M_APPS);
        pending = -1;                   // die Wahl von Hand gilt
        prefs.putString("app", PROFILES[profile].name);
        screen = MAIN;
      } else if (screen == SETUP && setSel == S_BACK) {
        screen = MAIN;
      } else if (screen == SETUP) {
        setEdit = !setEdit;
        if (!setEdit) saveSettings();
      } else if (screen == MAIN) {
        mode = (mode + 1) % MODE_COUNT;
      }
      showRing();
      redraw = true;
    }
  }
  if (down && !longDone && now - t > 700) {
    longDone = true;
    letGo();
    if (screen == SETUP) saveSettings();
    projekte.offen = false;
    threeAt = 0;
    screen = screen == MAIN ? MENU : MAIN;
    setEdit = false;
    menuSel = profile + M_APPS;
    showRing();
    redraw = true;
  }
}

static void handleTouch(uint32_t now) {
  static bool swiping = false;
  static int sx, sy, lx, ly, hit, rest_x, rest_y, ex, ey, misses = 0;
  static uint32_t lastSeen = 0, lastPoll = 0, since = 0;
  if (now - lastPoll < 8) return;
  lastPoll = now;

  int x, y;
  if (touchRead(x, y)) {
    lastSeen = now;
    misses = 0;
    ex = x; ey = y;
    used();
    if (!touching) {
      touching = true; swiping = false;
      rest_x = rest_y = 0;
      since = now;
      tapBlocked = keyDown;
      sx = lx = x; sy = ly = y;
      hit = uiHit(x, y);
      if (screen == MAIN && hit >= 0 && !tapBlocked && !paused()) { pressedKey = hit; redraw = true; }
    }
    if (screen == CLAUDE && projekte.offen) {                // in der Liste blaettern
      int v = (ly - y) / 36;
      if (v) { projekte.drehe(v, now); ly -= v * 36; redraw = true; }
      return;
    }
    if (screen != MAIN) return;
    if (hit >= 0) {                     // Ringtaste: verrutscht der Finger, gilt sie nicht
      if (pressedKey >= 0 && uiHit(x, y) != hit) { pressedKey = -1; redraw = true; }
      return;
    }
    if ((cfg.wisch || mode == MODE_MOVE) && !swiping && abs(x - sx) + abs(y - sy) > 6) swiping = true;
    if (swiping && !paused()) {
      const Mode& m = modeOf(PROFILES[profile], mode);
      if (mode == MODE_MOVE) {          // Mauszeiger ohne gedrueckte Taste
        letGo();
        rest_x += (x - lx) * (cfg.beweg + 1);
        rest_y += (y - ly) * (cfg.beweg + 1);
        int mx = constrain(rest_x / 2, -127, 127), my = constrain(rest_y / 2, -127, 127);
        if (mx || my) { hid.move(mx, my); rest_x -= mx * 2; rest_y -= my * 2; }
        lx = x; ly = y;
      } else if (m.scroll) {                   // ein Radschritt je SCROLL_PX, Rest bleibt stehen
        int v = (y - ly) / SCROLL_PX, h = (x - lx) / SCROLL_PX;
        if (v || h) { wheel(0, v, -h, now); ly += v * SCROLL_PX; lx += h * SCROLL_PX; }
      } else {
        wheelRelease();
        drag.touching = true;
        rest_x += (x - lx) * SWIPE_GAIN * cfg.tempo;     // Rest merken, sonst ruckelt es bei wenig Tempo
        rest_y += (y - ly) * SWIPE_GAIN * cfg.tempo;
        int mx = rest_x / 5, my = rest_y / 5;
        if (mx || my) { drag.add(m.swipe, mx, my, now); rest_x -= mx * 5; rest_y -= my * 5; }
        lx = x; ly = y;
      }
    }
  } else if (touching && ++misses >= 2 && now - lastSeen > 40) {
    touching = false;
    drag.touching = false;
    if (tapBlocked) return;
    // Beim schnellen Tippen verrutscht der Finger leicht, das zaehlt trotzdem
    bool tap = lastSeen - since < 350 && abs(ex - sx) + abs(ey - sy) < 24;
    if (tap && (screen == CLAUDE || screen == PC || (screen == MAIN && hit < 0))) {
      if (burst(byFinger, now)) return;
      if (projekte.offen) { projekte.offen = false; redraw = true; }
    }
    if (pressedKey >= 0) {
      int k = pressedKey;
      pressedKey = -1;
      redraw = true;
      if (screen == MAIN) sendAction(keyAt(profile, page, k));
    } else if (screen == MAIN && hit < 0 && !swiping && abs(ex - sx) + abs(ey - sy) < 40) {   // Tippen in die Mitte
      letGo();
      if (uiHitMode(sy) && mode == MODE_MOVE) { if (!paused()) hid.click(); }
      else if (uiHitMode(sy)) mode = (mode + 1) % MODE_COUNT;
      else page = (page + 1) % PROFILES[profile].pages;
      redraw = true;
    }
  }
}

// ---------- USB oder Bluetooth ----------
// Haengt ein wacher Computer am Kabel, gilt USB. Sonst Bluetooth, sobald ein Computer gekoppelt ist.
static bool usbHost() {
#ifdef TEST_AUS
  if (nurBt) return false;
#endif
  return tud_mounted() && !tud_suspended();
}
// Stuerzt das Geraet beim Einschalten von Bluetooth zweimal hintereinander ab, bleibt es aus.
// Sonst kaeme man auch zum Aufspielen nicht mehr heran. In den Einstellungen aus und an = neuer Versuch.
static void linkTick(uint32_t now) {
  static uint32_t probe = 0;
  if (now < 4000) return;               // erst muss das Geraet sicher laufen
  if (probe && now - probe > 15000) { probe = 0; prefs.putInt("btprobe", 0); }
  static int shown = -1;
  static uint32_t last = 0;
  bleTick(now);
  if (now - last < 100) return;
  last = now;
  if (screen != SETUP || !setEdit) {    // erst nach dem Bestaetigen schalten
    if (cfg.bt && btSafe && bleState() == BLE_OFF) {
      prefs.putInt("btprobe", prefs.getInt("btprobe", 0) + 1);
      probe = now;
      bool neu = prefs.getInt("btdb", 1) != BLE_DB;
      bleStart(neu);
      if (neu) prefs.putInt("btdb", BLE_DB);
    }
    if (!cfg.bt && !btSafe) { btSafe = true; prefs.putInt("btprobe", 0); }
    if (!cfg.bt && bleState() != BLE_OFF) { letGo(); hid.ble = false; bleStop(); }
  }
  static int source = -1;
  int src = usbHost() ? 1 : bleState() == BLE_READY ? 2 : 0;
  if (src != source) { source = src; pcSeen = 0; front = -2; }               // anderer Weg, vielleicht anderer Computer: neu melden lassen
  bool want = !usbHost() && bleState() == BLE_READY;
  if (want != hid.ble) { letGo(); bleReleaseAll(); hid.ble = want; }
  int s = usbHost() ? 0 : bleState() == BLE_OFF ? 1 : hid.ble ? 3 : 2;
  btShow = s == 3 ? 2 : s == 2 ? 1 : 0;
  s = s * 4 + bleState();
  if (s != shown) { shown = s; if (screen == MAIN || screen == SETUP) redraw = true; }
}

void setup() {
  keyWakeOff();
  pinMode(P_PWRLED, OUTPUT); digitalWrite(P_PWRLED, LOW);
  pinMode(P_PWR1, OUTPUT);   digitalWrite(P_PWR1, HIGH);
  // why: bleibt aus. Versorgt ein Akku-Modul ueber die Buchse UART, soll der PC nicht hineinspeisen
  pinMode(P_PWR2, OUTPUT);   digitalWrite(P_PWR2, LOW);
  pinMode(P_RINGPWR, OUTPUT); digitalWrite(P_RINGPWR, HIGH);
  delay(50);

  mouse.begin();
  keyboard.begin(KeyboardLayout_de_DE);  // die richtige Belegung setzt applySystem()
  USB.begin();

  prefs.begin("caddial");
  loadSettings();
  String app = prefs.getString("app", "");
  for (int i = 0; i < PROFILE_COUNT; i++) if (app == PROFILES[i].name) profile = i;
  cfg.tempo = memo[profile].tempo;

  toldMac = prefs.getInt("smac", 0) == 1;
  toldLayout = setLimit(prefs.getInt("skb", 1), 1, LAYOUT_COUNT);
  applySystem();

  lcd.init();
  lcd.setRotation(cfg.bild);
  lcd.fillScreen(TFT_BLACK);
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(360, 360)) {
    lcd.setTextDatum(lgfx::middle_center);
    lcd.drawString("PSRAM fehlt: OPI PSRAM einstellen", 180, 180);
    ledcAttach(P_BL, 5000, 8); ledcWrite(P_BL, setBacklight(cfg));
    while (true) delay(1000);
  }
  ledcAttach(P_BL, 5000, 8);
  ledcWrite(P_BL, setBacklight(cfg));

  ring.begin();
  showRing();

  touchInit();
  pinMode(P_ENC_A, INPUT);
  pinMode(P_ENC_B, INPUT);
  pinMode(P_KEY, INPUT_PULLUP);
  encLast = (digitalRead(P_ENC_A) << 1) | digitalRead(P_ENC_B);
  attachInterrupt(P_ENC_A, encIsr, CHANGE);
  attachInterrupt(P_ENC_B, encIsr, CHANGE);
  esp_reset_reason_t why = esp_reset_reason();     // Kabel ab oder neu aufgespielt zaehlt nicht als Absturz
  bool crash = why == ESP_RST_PANIC || why == ESP_RST_INT_WDT || why == ESP_RST_TASK_WDT || why == ESP_RST_WDT || why == ESP_RST_BROWNOUT;
  if (!crash) prefs.putInt("btprobe", 0);
  btSafe = prefs.getInt("btprobe", 0) < 2;         // erst nach zwei Abstuerzen hintereinander aus
  used();
}

void loop() {
#ifdef TEST_AUS
  if (usbWeg && millis() > usbWeg) { usbWeg = 0; tud_connect(); }
  static uint32_t began = 0;
  if (began && micros() - began > slowest) slowest = micros() - began;
  began = micros();
#endif
  uint32_t now = millis();
  handleButton(now);
  handleKnob(now);
  handleTouch(now);
  handleSerial();
  linkTick(millis());
  burstTick(millis());
  static bool wasPaused = false;
  if (paused() != wasPaused) {
    wasPaused = !wasPaused;
    if (wasPaused) { letGo(); pressedKey = -1; }             // nichts gedrueckt halten, waehrend ein anderes Fenster vorne ist
    if (screen == MAIN) { redraw = true; if (!dimmed) showRing(); }
  }
  hintTick(millis());
  drag.tick(millis());
  if (wheelMod && millis() - wheelTime > 250) wheelRelease();

  if (screen == CLAUDE) {
    static uint32_t frame = 0, second = 0;
    char c = claudeNow(claude, now);
    if (claudeWorks(c) || c == 'Q') used();                  // bleibt hell, solange etwas passiert
    if (projekte.offen && now - projekte.um > 60000) { projekte.offen = false; redraw = true; }
    if (projekte.offen) {
      if (now - frame > 70) { frame = now; if (!dimmed) showRing(); }    // der Lichtring zeigt weiter, was Claude macht
    } else if (now / 1000 != second) { second = now / 1000; redraw = true; }     // die Uhr laeuft
    if (!redraw && !projekte.offen && now - frame > 70) {                       // nur die Figur neu zeichnen
      frame = now;
      canvas.setClipRect(CL_X, CL_Y, CL_W, CL_H);
      lcd.setClipRect(CL_X, CL_Y, CL_W, CL_H);
      canvas.fillRect(CL_X, CL_Y, CL_W, CL_H, TFT_BLACK);
      claudeFigure(canvas, c, now);
      canvas.pushSprite(0, 0);
      canvas.clearClipRect();
      lcd.clearClipRect();
      if (!dimmed) showRing();
    }
  }

  if (screen == PC) {                   // bleiben die Werte aus, muss das zu sehen sein
    static int shown = -1;
    int s = pcStand.frisch(now) ? 2 : now - pcSince < 4000;
    if (s != shown) { shown = s; redraw = true; if (!dimmed) showRing(); }
  }

  if (redraw && !drag.active()) {       // waehrend einer Bewegung nicht zeichnen
    redraw = false;
    if (screen == MENU)       uiMenu(canvas, menuSel);
    else if (screen == SETUP) uiSetup(canvas, cfg, setSel, setEdit, setupFoot());
    else if (screen == CLAUDE && projekte.offen) uiProjekte(canvas, projekte);
    else if (screen == CLAUDE) uiClaude(canvas, claude, now);
    else if (screen == PC)    uiPc(canvas, pcStand, now, pcSince);
    else                      uiMain(canvas, PROFILES[profile], mode, page, pressedKey, paused());
    canvas.pushSprite(0, 0);
  }
  if (!dimmed && millis() - lastUse > DIM_MS) {
    dimmed = true;
    ledcWrite(P_BL, 12);
    ring.clear(); ring.show();
  }
  delay(1);
}
