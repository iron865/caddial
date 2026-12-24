/* ================================================================
   CadDial - Bediengeraet fuer SolidCraft, ArtCraft und andere CAD-
   Programme mit dem Elecrow CrowPanel 1.46"
   Meldet sich per USB-Kabel als Maus + Tastatur an.

   Bedienung
     Drehring          Funktion des Modus (Zoom, Drehen, Bild, Seite ...)
     Knopf kurz        naechster Modus
     Knopf lang        Programm waehlen (drehen, dann druecken)
     Wischen (Mitte)   Ansicht drehen, schieben oder rollen
     Tippen (Mitte)    naechste Tastenseite
     Tippen (Rand)     Taste ausloesen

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
#include "ui.h"

// ---------- Einstellungen ----------
static constexpr int ROTATION   = 0;     // Bild drehen: 0, 1, 2, 3 = 0/90/180/270 Grad
static constexpr int KNOB_DIR   = 1;     // -1, falls der Drehring verkehrt herum wirkt
static constexpr int KNOB_STEP  = 24;    // Mausweg pro Raste beim Drehen/Schieben
static constexpr int SWIPE_GAIN = 2;     // Mausweg pro Pixel beim Wischen
static constexpr int SCROLL_PX  = 22;    // Wischweg pro Radschritt beim Rollen
static constexpr int LED_BRIGHT = 40;    // Lichtring 0..255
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
static bool inMenu = false, redraw = true, dimmed = false;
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
  return s * KNOB_DIR;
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
  switch (ROTATION) {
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
  ring.fill(inMenu ? 0x303030 : MODE_RGB[mode]);
  ring.show();
}
static void used() {
  lastUse = millis();
  if (dimmed) { dimmed = false; ledcWrite(P_BL, 160); showRing(); }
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

static void handleKnob(uint32_t now) {
  int s = encSteps();
  if (!s) return;
  used();
  if (inMenu) {
    menuSel = constrain(menuSel + s, 0, PROFILE_COUNT - 1);
    redraw = true;
    return;
  }
  const Profile& p = PROFILES[profile];
  const Mode& m = p.mode[mode];
  switch (m.type) {
    case D_WHEEL: wheel(m.mod, s * p.zoomDir, 0, now); break;
    case D_DRAG:  wheelRelease(); drag.add(m.nav, s * KNOB_STEP, 0, now); break;
    case D_KEYS: {
      letGo();
      const Key& k = s > 0 ? m.cw : m.ccw;
      for (int i = min(abs(s), 4); i > 0; i--) hid.tap(k.mod, k.key);
      break;
    }
  }
}

static void handleButton(uint32_t now) {
  static bool down = false, longDone = false;
  static uint32_t t = 0;
  bool k = digitalRead(P_KEY) == LOW;
  if (k != down && now - t > 25) {      // entprellt
    t = now;
    down = k;
    if (k) { longDone = false; used(); }
    else if (!longDone) {
      letGo();
      if (inMenu) {
        if (profile != menuSel) { mode = page = 0; }
        profile = menuSel;
        prefs.putString("app", PROFILES[profile].name);
        inMenu = false;
      } else {
        mode = (mode + 1) % 3;
      }
      showRing();
      redraw = true;
    }
  }
  if (down && !longDone && now - t > 700) {
    longDone = true;
    letGo();
    inMenu = !inMenu;
    menuSel = profile;
    showRing();
    redraw = true;
  }
}

static void handleTouch(uint32_t now) {
  static bool on = false, swiping = false;
  static int sx, sy, lx, ly, hit;
  static uint32_t lastSeen = 0, lastPoll = 0;
  if (now - lastPoll < 8) return;
  lastPoll = now;

  int x, y;
  if (touchRead(x, y)) {
    lastSeen = now;
    used();
    if (!on) {
      on = true; swiping = false;
      sx = lx = x; sy = ly = y;
      hit = uiHit(x, y);
      if (!inMenu && hit >= 0) { pressedKey = hit; redraw = true; }
    }
    if (inMenu) return;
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
        if (x != lx || y != ly) drag.add(m.swipe, (x - lx) * SWIPE_GAIN, (y - ly) * SWIPE_GAIN, now);
        lx = x; ly = y;
      }
    }
  } else if (on && now - lastSeen > 40) {
    on = false;
    drag.touching = false;
    if (pressedKey >= 0) {
      int k = pressedKey;
      pressedKey = -1;
      redraw = true;
      if (!inMenu) sendAction(PROFILES[profile].page[page].act[k]);
    } else if (!inMenu && hit < 0 && !swiping && PROFILES[profile].pages > 1) {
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
  USB.productName("CadDial");
  USB.begin();

  prefs.begin("caddial");
  String app = prefs.getString("app", "");
  for (int i = 0; i < PROFILE_COUNT; i++) if (app == PROFILES[i].name) profile = i;

  lcd.init();
  lcd.setRotation(ROTATION);
  lcd.fillScreen(TFT_BLACK);
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(360, 360)) {
    lcd.setTextDatum(lgfx::middle_center);
    lcd.drawString("PSRAM fehlt: OPI PSRAM einstellen", 180, 180);
    ledcAttach(P_BL, 5000, 8); ledcWrite(P_BL, 160);
    while (true) delay(1000);
  }
  ledcAttach(P_BL, 5000, 8);
  ledcWrite(P_BL, 160);

  ring.begin();
  ring.setBrightness(LED_BRIGHT);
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
  uint32_t now = millis();
  handleButton(now);
  handleKnob(now);
  handleTouch(now);
  drag.tick(millis());
  if (wheelMod && millis() - wheelTime > 250) wheelRelease();

  if (redraw && !drag.active()) {       // waehrend einer Bewegung nicht zeichnen
    redraw = false;
    if (inMenu) uiMenu(canvas, menuSel);
    else        uiMain(canvas, PROFILES[profile], mode, page, pressedKey);
    canvas.pushSprite(0, 0);
  }
  if (!dimmed && millis() - lastUse > DIM_MS) {
    dimmed = true;
    ledcWrite(P_BL, 12);
    ring.clear(); ring.show();
  }
  delay(1);
}
