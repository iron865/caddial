#pragma once
// Zeichnet die Oberflaeche in einen 360x360-Puffer.
#include <math.h>
#include <stdio.h>
#include "profile.h"
#include "custom.h"
#include "settings.h"

static constexpr int CX = 180, CY = 180, R_OUT = 177, R_IN = 122;

template <class G> void uiText(G& g, const char* s, int x, int y, uint32_t col, const lgfx::IFont* f) {
  g.setFont(f);
  g.setTextDatum(lgfx::middle_center);
  g.setTextColor(g.color888(col >> 16, (col >> 8) & 255, col & 255));
  g.drawString(s, x, y);
}
template <class G> uint32_t uiCol(G& g, uint32_t c) { return g.color888(c >> 16, (c >> 8) & 255, c & 255); }

// Kuerzt den Text, bis er in die Breite passt
template <class G> void uiFit(G& g, char* s, int width, const lgfx::IFont* f) {
  g.setFont(f);
  size_t n = strlen(s);
  if (g.textWidth(s) <= width) return;
  while (n > 3) {
    n--;
    s[n] = 0; s[n - 1] = s[n - 2] = '.';
    if (g.textWidth(s) <= width) return;
  }
}

// pause: Das Programm ist am PC nicht vorne, darum wirkt hier gerade nichts
static int btShow = 0;                   // unten im Hauptbild: 0 = nichts, 1 = wartet auf einen Computer, 2 = ueber Bluetooth verbunden
template <class G> void uiMain(G& g, const Profile& p, int m, int page, int pressed, bool pause = false) {
  g.fillScreen(uiCol(g, 0x000000));
  uint32_t acc = pause ? 0x2B333D : MODE_RGB[m];
  const Page& pg = p.page[page];
  for (int i = 0; i < 6; i++) {
    float mid = i * 60 - 90;                       // Feld 0 liegt oben
    g.fillArc(CX, CY, R_OUT, R_IN, mid - 28.5f, mid + 28.5f, uiCol(g, i == pressed ? acc : pause ? 0x12161B : 0x1D232B));
    float a = mid * (float)M_PI / 180;
    char label[24];
    snprintf(label, sizeof(label), "%s", keyAt(&p - PROFILES, page, i).label);
    uiFit(g, label, i % 3 ? 64 : 114, &lgfx::fonts::DejaVu12);
    uiText(g, label, CX + lroundf(149 * cosf(a)), CY + lroundf(149 * sinf(a)),
           i == pressed ? 0x000000 : pause ? 0x5A6672 : 0xE8EDF2, &lgfx::fonts::DejaVu12);
  }
  g.fillArc(CX, CY, 114, 110, 0, 360, uiCol(g, acc));
  if (m == MODE_MOVE && !pause) {                // sagt gleich, was der Ring hier macht
    char s[24];
    snprintf(s, sizeof(s), "Ring: %s", tiltOf(p) ? "Kippen" : modeOf(p, m).name);
    uiText(g, s, CX, CY - 84, acc, &lgfx::fonts::DejaVu12);
  }
  uiText(g, p.name, CX, CY - 60, 0x9AA7B4, &lgfx::fonts::DejaVu18);
  uiText(g, pause ? "Pause" : m == MODE_MOVE ? "Bewegen" : modeOf(p, m).name, CX, CY - 14, pause ? 0x9AA7B4 : 0xFFFFFF, &lgfx::fonts::DejaVu40);
  if (pause) {
    char s[32];
    snprintf(s, sizeof(s), "nur in %s", p.name);
    uiText(g, s, CX, CY + 24, 0xFFC53D, &lgfx::fonts::DejaVu12);
  } else for (int i = 0; i < MODE_COUNT; i++)
    g.fillSmoothCircle(CX - 30 + i * 20, CY + 24, i == m ? 6 : 4, uiCol(g, i == m ? acc : 0x4A5560));
  uiText(g, pg.name, CX, CY + 56, pause ? 0x6B7785 : 0xE8EDF2, &lgfx::fonts::DejaVu18);
  if (p.pages > 1) {
    char s[8];
    snprintf(s, sizeof(s), "%d/%d", page + 1, p.pages);
    uiText(g, s, CX, CY + 80, 0x9AA7B4, &lgfx::fonts::DejaVu12);
  }
  if (btShow) uiText(g, btShow == 2 ? "Bluetooth" : "BT wartet", CX, CY + 97, btShow == 2 ? 0x2FA8FF : 0x6B7785, &lgfx::fonts::DejaVu12);
}

static uint32_t profileRing(const Profile& p, int led) { return ringColor(p.rgb2 && led >= 4 ? p.rgb2 : p.rgb); }

// Auswahlrad: immer fuenf Zeilen sichtbar, die mittlere ist gewaehlt
template <class G, class F> void uiWheel(G& g, const char* title, int sel, int count, uint32_t bar, const char* foot, F text) {
  g.fillScreen(uiCol(g, 0x000000));
  uiText(g, title, CX, 40, 0x9AA7B4, &lgfx::fonts::DejaVu18);
  for (int d = -2; d <= 2; d++) {
    int i = sel + d;
    if (i < 0 || i >= count) continue;
    char s[40];
    text(i, s, sizeof(s));
    int y = CY + d * 46;
    if (!d) g.fillSmoothRoundRect(CX - 150, y - 21, 300, 42, 21, uiCol(g, bar));
    uiText(g, s, CX, y, !d ? 0x000000 : (d == 1 || d == -1) ? 0xE8EDF2 : 0x6B7785, &lgfx::fonts::DejaVu24);
  }
  uiText(g, foot, CX, 322, 0x9AA7B4, &lgfx::fonts::DejaVu18);
}
// Oben Ausschalten und Einstellungen, danach kommen die Programme
enum { M_OFF, M_SETUP, M_APPS };
template <class G> void uiMenu(G& g, int sel) {
  uiWheel(g, "Programm", sel, PROFILE_COUNT + M_APPS, 0x2FA8FF, "Knopf = OK", [](int i, char* s, size_t n) {
    snprintf(s, n, "%s", i == M_OFF ? "Ausschalten" : i == M_SETUP ? "Einstellungen" : PROFILES[i - M_APPS].name);
  });
}
// foot: Hinweis zur gewaehlten Zeile
template <class G> void uiSetup(G& g, const Settings& c, int sel, bool edit, const char* foot) {
  uiWheel(g, "Einstellungen", sel, S_COUNT, edit ? 0xFFC53D : 0x2FA8FF,
          edit ? "drehen = Wert" : foot, [&](int i, char* s, size_t n) {
    if (i == S_BACK) { snprintf(s, n, "Fertig"); return; }
    char v[16];
    setText(c, i, v, sizeof(v));
    snprintf(s, n, "%s: %s", SET_ROWS[i].name, v);
  });
}

template <class G> void uiOff(G& g) {
  g.fillScreen(uiCol(g, 0x000000));
  uiText(g, "Aus", CX, CY - 30, 0xFFFFFF, &lgfx::fonts::DejaVu40);
  uiText(g, "Einschalten:", CX, CY + 24, 0x9AA7B4, &lgfx::fonts::DejaVu18);
  uiText(g, "Knopf druecken", CX, CY + 50, 0x9AA7B4, &lgfx::fonts::DejaVu18);
}

// Feld unter dem Finger: 0..5 = Taste im Ring, -1 = Mitte
// Antippen in der Mitte: oben beim Namen des Modus = naechster Modus (bei Bewegen: Klick), darunter = naechste Seite
static bool uiHitMode(int y) { return y < CY + 38; }
static int uiHit(int x, int y) {
  float dx = x - CX, dy = y - CY;
  if (dx * dx + dy * dy < R_IN * R_IN) return -1;
  float a = atan2f(dy, dx) * 180 / (float)M_PI + 90 + 30;
  if (a < 0) a += 360;
  return ((int)(a / 60)) % 6;
}
