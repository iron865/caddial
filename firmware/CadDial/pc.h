#pragma once
// PC-Anzeige: wie viel CPU, Grafikkarte und Arbeitsspeicher gerade zu tun haben.
// Das Hilfsprogramm caddial-auto schickt die Werte, solange die Anzeige zu sehen ist:
//   PC <CPU %> <GPU %> <RAM %> <Stufen> <Text CPU> <Text GPU> <Text RAM>     (Tabulatoren)
//   -1 = unbekannt. Stufen: je eine Ziffer, 0 = ruhig, 1 = viel zu tun, 2 = am Anschlag oder heiss
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"

static struct PcStand {
  int wert[3] = {-1, -1, -1};
  uint8_t stufe[3] = {0, 0, 0};
  char text[3][32] = {"", "", ""};
  uint32_t um = 0;                      // letzte Meldung, 0 = noch keine

  bool setze(const int v[3], const char* s, const char* const t[3], uint32_t now) {
    if (strlen(s) != 3) return false;
    for (int i = 0; i < 3; i++) if (v[i] < -1 || v[i] > 100 || s[i] < '0' || s[i] > '2') return false;
    for (int i = 0; i < 3; i++) {
      wert[i] = v[i];
      stufe[i] = s[i] - '0';
      snprintf(text[i], sizeof(text[i]), "%s", t[i]);
    }
    um = now ? now : 1;
    return true;
  }
  bool frisch(uint32_t now) const { return um && now - um < 6000; }
} pcStand;

static const char* const PC_NAME[3] = {"CPU", "GPU", "RAM"};
static const uint32_t PC_RGB[3] = {0x2FA8FF, 0x3DE07A, 0xB48CFF};
static const uint32_t PC_STUFE[3] = {0x3DE07A, 0xFFC53D, 0xFF4040};

// Drei Boegen, unten offen: aussen CPU, dann GPU, innen RAM. Die Zahlen stehen in der Mitte.
template <class G> void uiPc(G& g, const PcStand& p, uint32_t now, uint32_t seit) {
  const lgfx::IFont *klein = &lgfx::fonts::DejaVu12, *normal = &lgfx::fonts::DejaVu18, *gross = &lgfx::fonts::DejaVu24;
  const bool da = p.frisch(now);
  g.fillScreen(uiCol(g, 0x000000));
  auto bogen = [&](int r, float grad, uint32_t rgb) {        // mit runden Enden
    uint32_t c = uiCol(g, rgb);
    if (grad > 0.5f) g.fillArc(CX, CY, r + 7, r - 7, 135, 135 + grad, c);
    for (float a : {135.0f, 135.0f + grad})
      g.fillSmoothCircle(CX + lroundf(r * cosf(a * (float)M_PI / 180)), CY + lroundf(r * sinf(a * (float)M_PI / 180)), 7, c);
  };
  for (int i = 0; i < 3; i++) {
    int r = 169 - i * 21, y = 116 + i * 58;
    bogen(r, 270, 0x1D232B);
    if (!da) continue;
    if (p.wert[i] > 0) bogen(r, 2.7f * p.wert[i], PC_RGB[i]);
    char s[12];
    snprintf(s, sizeof(s), p.wert[i] < 0 ? "-" : "%d%%", p.wert[i]);
    g.setFont(normal);
    int a = g.textWidth(PC_NAME[i]);
    g.setFont(gross);
    int b = g.textWidth(s), x = CX - (a + 12 + b) / 2;       // Name und Zahl zusammen mittig
    uiText(g, PC_NAME[i], x + a / 2, y + 2, PC_RGB[i], normal);
    uiText(g, s, x + a + 12 + b / 2, y, p.stufe[i] ? PC_STUFE[p.stufe[i]] : 0xFFFFFF, gross);
    char t[32];
    snprintf(t, sizeof(t), "%s", p.text[i]);
    uiFit(g, t, 186, klein);
    uiText(g, t, CX, y + 22, 0x9AA7B4, klein);
  }
  if (!da) {
    bool warte = now - seit < 4000;                          // gerade erst geoeffnet
    uiText(g, warte ? "Moment ..." : "Kein Kontakt", CX, CY - 12, 0xFFFFFF, gross);
    if (!warte) uiText(g, "caddial-auto am PC?", CX, CY + 20, 0x9AA7B4, klein);
  }
  uiText(g, "5x tippen = zurueck", CX, 330, 0x6B7785, klein);
}

static uint32_t pcRing(const PcStand& p, uint32_t now) {
  if (!p.frisch(now)) return 0x202020;
  int s = 0;
  for (int v : p.stufe) if (v > s) s = v;
  return ringColor(PC_STUFE[s]);
}
