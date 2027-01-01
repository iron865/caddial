#include "ble.h"
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLESecurity.h>
#include <host/ble_gap.h>
#include <host/ble_gatt.h>
#include <host/ble_att.h>
#include <services/gatt/ble_svc_gatt.h>
#include <freertos/stream_buffer.h>
#include <host/ble_hs_mbuf.h>
#include <keyboardLayout/KeyboardLayout.h>

// Bericht 1: Maus mit 16-Bit-Wegen, Bericht 2: Tastatur
static uint8_t REPORT_MAP[] = {
  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x01, 0x09, 0x01, 0xA1, 0x00,
  0x05, 0x09, 0x19, 0x01, 0x29, 0x05, 0x15, 0x00, 0x25, 0x01, 0x95, 0x05, 0x75, 0x01, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x03, 0x81, 0x03,
  0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x16, 0x01, 0x80, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x06,
  0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06,
  0x05, 0x0C, 0x0A, 0x38, 0x02, 0x15, 0x81, 0x25, 0x7F, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06,
  0xC0, 0xC0,
  0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x02,
  0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,
  0x95, 0x01, 0x75, 0x08, 0x81, 0x03,
  0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02,
  0x95, 0x01, 0x75, 0x03, 0x91, 0x03,
  0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x26, 0xA4, 0x00, 0x05, 0x07, 0x19, 0x00, 0x29, 0xA4, 0x81, 0x00,
  0xC0,
};

static BLEServer* server = nullptr;
static StreamBufferHandle_t textIn = nullptr;
static uint16_t textOut = 0;
static uint16_t mouseIn = 0, keysIn = 0;  // Adressen der beiden Berichte
static bool running = false;
static volatile int conn = -1;          // Nummer der Verbindung, -1 = keine
static volatile uint32_t connAt = 0;
static uint8_t buttons = 0, mods = 0, keys[6] = {0};
static int ax = 0, ay = 0, aw = 0, as = 0;
static uint32_t lastFlush = 0, sent = 0, failed = 0;

// Die Dienste werden direkt bei NimBLE angemeldet: BLEHIDDevice aus dem ESP32-Paket 3.3.8 laesst bei
// mehreren Berichten alle bis auf den ersten still weg, weil sie dieselbe Kennung (2A4D) haben.
static const uint8_t PNP[]      = {0x02, 0x3A, 0x30, 0x01, 0x10, 0x00, 0x01};   // USB 303A:1001, Fassung 1.00
static const uint8_t HID_INFO[] = {0x11, 0x01, 0x00, 0x02};   // HID 1.11, darf bei gekoppeltem Computer verbinden
static const uint8_t MAKER[]    = {'C', 'a', 'd', 'D', 'i', 'a', 'l'};
static const uint8_t NULLEN[8]  = {0};
static const uint8_t REF_MOUSE[] = {1, 1}, REF_KEYS[] = {2, 1}, REF_LEDS[] = {2, 2};   // Nummer, 1 = Eingabe 2 = Ausgabe
struct Wert { const uint8_t* p; uint16_t n; };
static const Wert W_PNP = {PNP, sizeof(PNP)}, W_INFO = {HID_INFO, sizeof(HID_INFO)}, W_MAP = {REPORT_MAP, sizeof(REPORT_MAP)},
                  W_MAKER = {MAKER, sizeof(MAKER)}, W_MOUSE = {NULLEN, 7}, W_KEYS = {NULLEN, 8}, W_LEDS = {NULLEN, 1},
                  W_RM = {REF_MOUSE, 2}, W_RK = {REF_KEYS, 2}, W_RL = {REF_LEDS, 2};
static uint8_t protocol = 1;            // 1 = Berichte wie in REPORT_MAP
static const Wert W_PROTO = {&protocol, 1};
static int access(uint16_t, uint16_t, ble_gatt_access_ctxt* c, void* arg) {
  const Wert* w = (const Wert*)arg;
  if (c->op == BLE_GATT_ACCESS_OP_READ_CHR || c->op == BLE_GATT_ACCESS_OP_READ_DSC)
    return os_mbuf_append(c->om, w->p, w->n) ? BLE_ATT_ERR_INSUFFICIENT_RES : 0;
  return 0;                             // Lampen, Ruhezustand und Protokoll: annehmen, ohne Wirkung
}
template <uint16_t V> static const ble_uuid_t* id() {        // BLE_UUID16_DECLARE geht nur in C
  static const ble_uuid16_t u = {{BLE_UUID_TYPE_16}, V};
  return &u.u;
}
static const ble_gatt_dsc_def D_MOUSE[] = {{id<0x2908>(), BLE_ATT_F_READ, 0, access, (void*)&W_RM}, {}};
static const ble_gatt_dsc_def D_KEYS[]  = {{id<0x2908>(), BLE_ATT_F_READ, 0, access, (void*)&W_RK}, {}};
static const ble_gatt_dsc_def D_LEDS[]  = {{id<0x2908>(), BLE_ATT_F_READ, 0, access, (void*)&W_RL}, {}};
static ble_gatt_chr_def chr(const ble_uuid_t* u, const Wert* w, uint32_t flags, uint16_t* handle = nullptr, const ble_gatt_dsc_def* d = nullptr) {
  ble_gatt_chr_def c = {};
  c.uuid = u; c.access_cb = access; c.arg = (void*)w; c.flags = flags; c.val_handle = handle; c.descriptors = (ble_gatt_dsc_def*)d;
  return c;
}
// Eigener Dienst fuer das Hilfsprogramm: ...01 nimmt Zeilen an, ...02 schickt die Antworten
static const ble_uuid128_t TEXT_SVC = BLE_UUID128_INIT(0x00, 0x0c, 0x4f, 0x8a, 0x7b, 0x2e, 0x3c, 0x9d, 0x6a, 0x4b, 0x1e, 0x5f, 0x10, 0x1a, 0xdd, 0xca);
static const ble_uuid128_t TEXT_RX  = BLE_UUID128_INIT(0x01, 0x0c, 0x4f, 0x8a, 0x7b, 0x2e, 0x3c, 0x9d, 0x6a, 0x4b, 0x1e, 0x5f, 0x10, 0x1a, 0xdd, 0xca);
static const ble_uuid128_t TEXT_TX  = BLE_UUID128_INIT(0x02, 0x0c, 0x4f, 0x8a, 0x7b, 0x2e, 0x3c, 0x9d, 0x6a, 0x4b, 0x1e, 0x5f, 0x10, 0x1a, 0xdd, 0xca);
static int textAccess(uint16_t, uint16_t, ble_gatt_access_ctxt* c, void*) {
  if (c->op != BLE_GATT_ACCESS_OP_WRITE_CHR) return 0;
  uint8_t b[256];
  uint16_t n = 0;
  if (ble_hs_mbuf_to_flat(c->om, b, sizeof(b), &n)) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
  if (xStreamBufferSpacesAvailable(textIn) < n) return BLE_ATT_ERR_INSUFFICIENT_RES;
  xStreamBufferSend(textIn, b, n, 0);
  return 0;
}
static bool addServices() {
  const uint32_t R = BLE_GATT_CHR_F_READ, E = BLE_GATT_CHR_F_READ_ENC, N = BLE_GATT_CHR_F_NOTIFY, W = BLE_GATT_CHR_F_WRITE_NO_RSP;
  static const ble_gatt_chr_def INFO[] = {chr(id<0x2A29>(), &W_MAKER, R), chr(id<0x2A50>(), &W_PNP, R), {}};
  static const ble_gatt_chr_def HID[] = {
    chr(id<0x2A4A>(), &W_INFO, R), chr(id<0x2A4B>(), &W_MAP, R | E), chr(id<0x2A4C>(), &W_PROTO, W), chr(id<0x2A4E>(), &W_PROTO, R | W),
    chr(id<0x2A4D>(), &W_MOUSE, R | E | N, &mouseIn, D_MOUSE), chr(id<0x2A4D>(), &W_KEYS, R | E | N, &keysIn, D_KEYS),
    chr(id<0x2A4D>(), &W_LEDS, R | E | W | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC, nullptr, D_LEDS), {}};
  static ble_gatt_chr_def TEXT[3] = {};
  TEXT[0] = chr(&TEXT_RX.u, nullptr, BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_ENC);
  TEXT[1] = chr(&TEXT_TX.u, nullptr, N, &textOut);
  TEXT[0].access_cb = TEXT[1].access_cb = textAccess;
  static ble_gatt_svc_def svc[4] = {};
  svc[2].type = BLE_GATT_SVC_TYPE_PRIMARY;
  svc[2].uuid = &TEXT_SVC.u; svc[2].characteristics = TEXT;
  svc[0].type = svc[1].type = BLE_GATT_SVC_TYPE_PRIMARY;
  svc[0].uuid = id<0x180A>(); svc[0].characteristics = INFO;
  svc[1].uuid = id<0x1812>(); svc[1].characteristics = HID;
  return !ble_gatts_count_cfg(svc) && !ble_gatts_add_svcs(svc);
}

struct Links : BLEServerCallbacks {
  void onConnect(BLEServer* s, ble_gap_conn_desc* d) override {
    conn = d->conn_handle;
    connAt = millis();
    s->updateConnParams(d->conn_handle, 6, 12, 4, 400);      // 7,5 bis 15 ms, in Ruhe etwas sparsamer
  }
  void onDisconnect(BLEServer*, ble_gap_conn_desc*) override { conn = -1; }
};
static Links links;

void bleStart(bool dbNew) {
  if (running) return;
  if (server) {                         // war schon an
    running = true;
    server->advertiseOnDisconnect(true);
    BLEDevice::startAdvertising();
    return;
  }
  BLEDevice::init("CadDial");
  BLESecurity::setAuthenticationMode(true, false, true);     // merkt sich den Computer, ohne Code
  BLESecurity::setCapability(ESP_IO_CAP_NONE);
  BLESecurity::setForceAuthentication(true);
  server = BLEDevice::createServer();
  server->setCallbacks(&links);
  server->advertiseOnDisconnect(true);
  textIn = xStreamBufferCreate(2048, 1);
  if (!textIn || !addServices()) return;
  server->start();
  if (dbNew) ble_svc_gatt_changed(0x0001, 0xFFFF);           // gekoppelte Computer sollen die Dienste neu lesen
  BLEAdvertising* a = BLEDevice::getAdvertising();
  a->setAppearance(0x03C2);              // Maus
  a->addServiceUUID(BLEUUID((uint16_t)0x1812));
  a->setScanResponse(true);
  running = true;
  BLEDevice::startAdvertising();
}

void bleStop() {
  if (!running) return;
  bleReleaseAll();
  delay(30);
  running = false;
  server->advertiseOnDisconnect(false);
  BLEDevice::getAdvertising()->stop();
  if (conn >= 0) server->disconnect(conn);
}
void bleEnd() {
  if (!server) return;
  bleStop();
  delay(100);
  BLEDevice::deinit(false);
}

static bool encrypted() {
  ble_gap_conn_desc d;
  return conn >= 0 && !ble_gap_conn_find(conn, &d) && d.sec_state.encrypted;
}
BleState bleState() {
  if (!running) return BLE_OFF;
  if (conn < 0) return BLE_WAIT;
  return encrypted() ? BLE_READY : BLE_LINK;
}

static void send(uint16_t handle, const uint8_t* b, size_t n) {
  if (bleState() != BLE_READY) { failed++; return; }         // nie unverschluesselt tippen
  // Ist der Puffer voll, kurz warten: ein verlorenes Loslassen waere eine haengende Taste
  for (int i = 0; i < 100; i++) {
    os_mbuf* m = ble_hs_mbuf_from_flat(b, n);
    if (m && !ble_gatts_notify_custom(conn, handle, m)) { sent++; return; }
    if (bleState() != BLE_READY) break;
    delay(2);
  }
  failed++;
}
static void sendKeys() {
  uint8_t r[8] = {mods, 0};
  memcpy(r + 2, keys, 6);
  send(keysIn, r, sizeof(r));
}
static int take(int& v, int lim) { int t = constrain(v, -lim, lim); v -= t; return t; }
static void flush(bool force) {
  do {
    if (!force && !ax && !ay && !aw && !as) return;
    int x = take(ax, 32767), y = take(ay, 32767), w = take(aw, 127), s = take(as, 127);
    uint8_t r[7] = {buttons, (uint8_t)x, (uint8_t)(x >> 8), (uint8_t)y, (uint8_t)(y >> 8), (uint8_t)w, (uint8_t)s};
    send(mouseIn, r, sizeof(r));
    force = false;
  } while (aw || as);
  lastFlush = millis();
}

void bleTick(uint32_t now) {
  if (!running) return;
  // Wer sich verbindet, aber nicht koppelt, soll den Platz nicht blockieren
  if (conn >= 0 && now - connAt > 30000 && !encrypted()) { connAt = now; server->disconnect(conn); }
  if (now - lastFlush >= 8) flush(false);
}
void bleMove(int x, int y)           { ax += x; ay += y; if (millis() - lastFlush >= 8) flush(false); }
void bleWheel(int steps, int side)   { aw += steps; as += side; flush(false); }
void bleButtons(uint8_t set, uint8_t clear) { flush(false); buttons = (buttons | set) & ~clear; flush(true); }

// Wie USBHIDKeyboard: 0x80.. = Zusatztaste, 0x88.. = Sondertaste, sonst Zeichen nach Tastaturbelegung
static uint8_t translate(uint8_t k, const uint8_t* map, uint8_t& m) {
  m = 0;
  if (k >= 0x88) return k - 0x88;
  if (k >= 0x80) { m = 1 << (k - 0x80); return 0; }
  k = map[k];
  if (!k) return 0;
  if ((k & SHIFT) == SHIFT)   { m |= 0x02; k &= ~SHIFT; }
  if ((k & ALT_GR) == ALT_GR) { m |= 0x40; k &= ~ALT_GR; }
  return k == ISO_REPLACEMENT ? ISO_KEY : k;
}
void bleKeyDown(uint8_t k, const uint8_t* map) {
  uint8_t m, u = translate(k, map, m);
  if (!u && !m) return;
  flush(false);
  mods |= m;
  if (u && !memchr(keys, u, 6)) for (uint8_t& s : keys) if (!s) { s = u; break; }
  sendKeys();
}
void bleKeyUp(uint8_t k, const uint8_t* map) {
  uint8_t m, u = translate(k, map, m);
  if (!u && !m) return;
  mods &= ~m;
  for (uint8_t& s : keys) if (u && s == u) s = 0;
  sendKeys();
}
void bleReleaseAll() {
  bool was = mods || keys[0] || buttons;
  ax = ay = aw = as = 0;
  mods = buttons = 0;
  memset(keys, 0, sizeof(keys));
  if (was && bleState() == BLE_READY) { sendKeys(); flush(true); }
}
uint32_t bleSent()   { return sent; }
uint32_t bleFailed() { return failed; }
void bleInfo() { Serial.printf("CadDial Maus %u Tasten %u\n", mouseIn, keysIn); }

// ---------- Textzeilen ----------
BleText bleText;
static uint8_t outBuf[180];
static size_t outLen = 0;
int BleText::available() { return textIn ? xStreamBufferBytesAvailable(textIn) : 0; }
int BleText::read() {
  uint8_t c;
  return textIn && xStreamBufferReceive(textIn, &c, 1, 0) ? c : -1;
}
size_t BleText::write(uint8_t c) {
  size_t room = ble_att_mtu(conn < 0 ? 0 : conn);
  room = room > 23 ? min(room - 3, sizeof(outBuf)) : 20;
  outBuf[outLen++] = c;
  if (outLen >= room) flush();
  return 1;
}
void BleText::flush() {
  if (outLen) send(textOut, outBuf, outLen);
  outLen = 0;
}
void BleText::drop() {
  while (read() >= 0) {}
  outLen = 0;
}
