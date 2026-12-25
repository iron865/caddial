/* ================================================================
   CadDial - Bediengeraet fuer SolidCraft, ArtCraft und andere CAD-
   Programme mit dem Elecrow CrowPanel 1.46"
   Meldet sich per USB-Kabel als Maus + Tastatur an.

   Bedienung
     Drehring          Funktion des Modus (Zoom, Drehen, Bild, Seite ...)
     Knopf kurz        naechster Modus
     Knopf lang        Programm, Einstellungen, Ausschalten (drehen, druecken)
     Wischen (Mitte)   Ansicht drehen, schieben oder rollen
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

// ---------- Einstellungen ----------
// Tempo, Drehrichtung, Helligkeit und Bildlage stehen im Menue am Geraet (settings.h).
#define VERSION "1.4.0"
static constexpr int KNOB_STEP  = 24;    // Mausweg pro Raste bei Tempo 5
static constexpr int SWIPE_GAIN = 2;     // Mausweg pro Pixel bei Tempo 5
static constexpr int SCROLL_PX  = 22;    // Wischweg pro Radschritt beim Rollen
static constexpr uint32_t DIM_MS = 5UL * 60 * 1000;   // Display nach 5 min dimmen
#define KEY_LAYOUT KeyboardLayout_de_DE  // en_US bei englischem Tastaturlayout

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
struct UsbHid {
  void modDown(uint8_t m) {
    if (m & C) keyboard.press(KEY_LEFT_CTRL);
    if (m & S) keyboard.press(KEY_LEFT_SHIFT);
    if (m & A) keyboard.press(KEY_LEFT_ALT);
  }
  void modUp(uint8_t m) {
    if (m & A) keyboard.release(KEY_LEFT_ALT);
    if (m & S) keyboard.release(KEY_LEFT_SHIFT);
    if (m & C) keyboard.release(KEY_LEFT_CTRL);
  }
  void tap(uint8_t m, uint8_t k) {
    if (m) { modDown(m); delay(12); }
    keyboard.press(k); delay(18); keyboard.release(k);
    if (m) { delay(8); modUp(m); }
  }
  void btnDown(uint8_t b) { mouse.press(b); }
  void btnUp(uint8_t b)   { mouse.release(b); }
  void move(int x, int y) { mouse.move(x, y, 0); }
  void wait(int ms)       { delay(ms); }
} hid;

static Lcd lcd;
static LGFX_Sprite canvas(&lcd);
static Adafruit_NeoPixel ring(P_LED_N, P_LED, NEO_GRB + NEO_KHZ800);
static Preferences prefs;
static Drag<UsbHid> drag(hid);

static int mode = 0, page = 0, profile = 0, menuSel = 0, pressedKey = -1;
static uint8_t wheelMod = 0;            // beim Rollen gehaltene Zusatztasten
static uint32_t wheelTime = 0;
static enum { MAIN, MENU, SETUP, CLAUDE } screen = MAIN;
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
static bool touchRead(int& x, int& y) {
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

// ---------- Hilfen ----------
static void showRing() {
  ring.setBrightness(setRing(cfg));
  // Im Hauptbild die Farbe vom Logo des Programms, im Menue schon die vom markierten
  int p = screen == MAIN ? profile : screen == MENU ? menuSel - M_APPS : -1;
  for (int i = 0; i < P_LED_N; i++)
    ring.setPixelColor(i, screen == CLAUDE ? claudeRing(claudeNow(claude, millis()), i, millis())
                                           : p >= 0 ? profileRing(PROFILES[p], i) : 0x303030);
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
  mouse.move(0, 0, constrain(steps, -10, 10), constrain(side, -10, 10));
  wheelTime = now;
}
static void sendAction(const Action& a) {
  letGo();
  if (a.text) {                         // Befehl eintippen, vorher laufenden abbrechen
    hid.tap(0, KEY_ESC); delay(30);
    for (const char* c = a.text; *c; c++) { hid.tap(0, *c); delay(8); }
    hid.tap(0, KEY_RETURN);
  } else {
    hid.tap(a.mod, a.key);
  }
}

static void loadSettings() {
  for (auto& r : SET_ROWS) cfg.*r.val = setLimit(prefs.getInt(r.key, cfg.*r.val), r.lo, r.hi);
}
static void saveSettings() {            // schreibt nur, was sich geaendert hat
  for (auto& r : SET_ROWS) if (prefs.getInt(r.key, -1) != cfg.*r.val) prefs.putInt(r.key, cfg.*r.val);
}
static void powerOff();
static void setProfile(int i) {
  if (i != profile) { profile = i; mode = page = 0; }
  redraw = true;
}

// ---------- Dreimal tippen oder druecken: Claude-Anzeige an und aus ----------
// Die ersten beiden Male wirken noch wie sonst (naechste Seite, naechster Modus).
// Darum wird der Stand von vorher gemerkt und beim dritten Mal zurueckgeholt.
static struct { int profile, mode, page; uint32_t last; } before;
static void remember(uint32_t now) {
  if (now - before.last > 600) before = {profile, mode, page, now};
  before.last = now;
}
static bool toggleClaude(Triple& t, uint32_t now) {
  static uint32_t done = 0;
  if (!t.hit(now)) return false;
  if (now - done < 700) return true;    // Finger und Knopf haben beide gezaehlt
  done = now;
  letGo();
  if (before.profile == profile) { mode = before.mode; page = before.page; }
  screen = screen == CLAUDE ? MAIN : CLAUDE;
  showRing();
  redraw = true;
  return true;
}

#ifdef TEST_AUS
static uint32_t slowest = 0;
#endif

// ---------- Meldungen vom PC (caddial-auto): "APP SolidCraft" ----------
static void handleSerial() {
  static char line[96];
  static size_t len = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n') {
      if (len < sizeof(line)) line[len] = c;
      len++;                            // zu lange Zeilen zaehlen weiter und fallen unten raus
      continue;
    }
    bool ok = len < sizeof(line);
    if (ok) line[len] = 0;
    len = 0;
    if (!ok) continue;
    if (!strncmp(line, "APP ", 4) && cfg.autom)
      for (int i = 0; i < PROFILE_COUNT; i++) if (!strcmp(line + 4, PROFILES[i].name)) pending = i;
    if (!strncmp(line, "CLAUDE ", 7)) {
      char old = claudeNow(claude, millis());
      if (claudeParse(line, claude, millis()) && screen == CLAUDE) {
        if (claude.code != old) used();
        redraw = true;
      }
    }
#ifdef TEST_AUS
    if (!strcmp(line, "3X")) { static Triple t; for (int i = 0; i < 3; i++) { remember(millis()); toggleClaude(t, millis()); } Serial.printf("CadDial Anzeige %d Modus %d Seite %d\n", screen, mode, page); }
    if (!strcmp(line, "AUS")) powerOff();
    if (!strcmp(line, "ZEIT")) { Serial.printf("CadDial laengster Durchlauf %u us\n", (unsigned)slowest); slowest = 0; }
    if (!strcmp(line, "WACH")) Serial.printf("CadDial wach %d\n", prefs.getInt("wach", -1));
#endif
    if (!strncmp(line, "APP ", 4) || !strncmp(line, "CLAUDE ", 7) || !strcmp(line, "?")) Serial.printf("CadDial " VERSION " %s\n", PROFILES[profile].name);
  }
  // Nie mitten in einer Bewegung oder im Menue umschalten
  if (pending >= 0 && screen == MAIN && !touching && !drag.active() && !wheelMod) {
    setProfile(pending);
    pending = -1;
    if (!dimmed) showRing();
  }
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
      showRing();
    } else {
      setSel = constrain(setSel + s, 0, S_COUNT - 1);
    }
    redraw = true;
    return;
  }
  if (screen == CLAUDE) return;         // dort hat der Ring keine Aufgabe
  const Profile& p = PROFILES[profile];
  const Mode& m = p.mode[mode];
  switch (m.type) {
    case D_WHEEL: wheel(m.mod, s * p.zoomDir, 0, now); break;
    case D_DRAG:  wheelRelease(); drag.add(m.nav, s * KNOB_STEP * cfg.tempo / 5, 0, now); break;
    case D_KEYS: {
      letGo();
      const Key& k = s > 0 ? m.cw : m.ccw;
      for (int i = min(abs(s), 4); i > 0; i--) hid.tap(k.mod, k.key);
      break;
    }
  }
}

// ---------- Ausschalten ----------
// Der Knopf (GPIO41) kann den Chip nur aus dem leichten Schlaf wecken, nicht aus
// dem tiefen. Danach startet das Geraet neu und meldet sich frisch am USB an.
static void powerOff() {
  letGo();
  uiOff(canvas);
  canvas.pushSprite(0, 0);
  delay(1500);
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
  ESP.restart();
}

static void handleButton(uint32_t now) {
  static Triple three;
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
      if (screen == MAIN || screen == CLAUDE) {
        remember(now);
        if (toggleClaude(three, now)) return;
      }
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
        mode = (mode + 1) % 3;
      }
      showRing();
      redraw = true;
    }
  }
  if (down && !longDone && now - t > 700) {
    longDone = true;
    letGo();
    if (screen == SETUP) saveSettings();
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
  static Triple three;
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
      if (screen == MAIN && hit >= 0 && !tapBlocked) { pressedKey = hit; redraw = true; }
    }
    if (screen != MAIN) return;
    if (hit >= 0) {                     // Ringtaste: verrutscht der Finger, gilt sie nicht
      if (pressedKey >= 0 && uiHit(x, y) != hit) { pressedKey = -1; redraw = true; }
      return;
    }
    if (!swiping && abs(x - sx) + abs(y - sy) > 6) swiping = true;
    if (swiping) {
      const Mode& m = PROFILES[profile].mode[mode];
      if (m.scroll) {                   // ein Radschritt je SCROLL_PX, Rest bleibt stehen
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
    if (tap && (screen == CLAUDE || (screen == MAIN && hit < 0))) {
      remember(now);
      if (toggleClaude(three, now)) return;
    }
    if (pressedKey >= 0) {
      int k = pressedKey;
      pressedKey = -1;
      redraw = true;
      if (screen == MAIN) sendAction(PROFILES[profile].page[page].act[k]);
    } else if (screen == MAIN && hit < 0 && !swiping && PROFILES[profile].pages > 1) {
      page = (page + 1) % PROFILES[profile].pages;      // Tippen in die Mitte
      redraw = true;
    }
  }
}

void setup() {
  pinMode(P_PWRLED, OUTPUT); digitalWrite(P_PWRLED, LOW);
  pinMode(P_PWR1, OUTPUT);   digitalWrite(P_PWR1, HIGH);
  pinMode(P_PWR2, OUTPUT);   digitalWrite(P_PWR2, HIGH);
  pinMode(P_RINGPWR, OUTPUT); digitalWrite(P_RINGPWR, HIGH);
  delay(50);

  mouse.begin();
  keyboard.begin(KEY_LAYOUT);
  USB.begin();

  prefs.begin("caddial");
  loadSettings();
  String app = prefs.getString("app", "");
  for (int i = 0; i < PROFILE_COUNT; i++) if (app == PROFILES[i].name) profile = i;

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
  used();
}

void loop() {
#ifdef TEST_AUS
  static uint32_t began = 0;
  if (began && micros() - began > slowest) slowest = micros() - began;
  began = micros();
#endif
  uint32_t now = millis();
  handleButton(now);
  handleKnob(now);
  handleTouch(now);
  handleSerial();
  drag.tick(millis());
  if (wheelMod && millis() - wheelTime > 250) wheelRelease();

  if (screen == CLAUDE) {
    static uint32_t frame = 0, second = 0;
    char c = claudeNow(claude, now);
    if (claudeWorks(c) || c == 'Q') used();                  // bleibt hell, solange etwas passiert
    if (now / 1000 != second) { second = now / 1000; redraw = true; }     // die Uhr laeuft
    if (!redraw && now - frame > 70) {                       // nur die Figur neu zeichnen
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

  if (redraw && !drag.active()) {       // waehrend einer Bewegung nicht zeichnen
    redraw = false;
    if (screen == MENU)       uiMenu(canvas, menuSel);
    else if (screen == SETUP) uiSetup(canvas, cfg, setSel, setEdit);
    else if (screen == CLAUDE) uiClaude(canvas, claude, now);
    else                      uiMain(canvas, PROFILES[profile], mode, page, pressedKey);
    canvas.pushSprite(0, 0);
  }
  if (!dimmed && millis() - lastUse > DIM_MS) {
    dimmed = true;
    ledcWrite(P_BL, 12);
    ring.clear(); ring.show();
  }
  delay(1);
}
