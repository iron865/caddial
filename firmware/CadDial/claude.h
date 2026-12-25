#pragma once
// Zweites Programm auf dem Geraet: zeigt, was Claude Code am PC gerade macht.
// Die Meldungen kommen vom Hilfsprogramm caddial-auto:
//   "CLAUDE <Zustand> <Sekunden> <Schritte> <Text>"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "ui.h"

// D denkt, L liest, E schreibt, C fuehrt aus, S sucht, A Helfer,
// Q wartet auf dich, F fertig, B bereit, X kein Kontakt zum PC
struct Claude {
  char code = 'X';
  uint32_t sek = 0, at = 0;   // Dauer laut PC und wann die Meldung kam
  int schritte = 0;
  char text[56] = "";
};
static bool claudeWorks(char c) { return c && strchr("DLECSA", c); }

static bool claudeParse(const char* line, Claude& c, uint32_t now) {
  char code; unsigned sek; int n, pos = 0;
  if (sscanf(line, "CLAUDE %c %u %d%n", &code, &sek, &n, &pos) != 3 || !strchr("DLECSAQFB", code)) return false;
  c.code = code; c.sek = sek; c.schritte = n < 0 ? 0 : n; c.at = now ? now : 1;
  const char* t = line + pos;
  while (*t == ' ') t++;
  size_t i = 0;
  for (; *t && i < sizeof(c.text) - 1; t++) if (*t >= 32 && *t < 127) c.text[i++] = *t;
  c.text[i] = 0;
  return true;
}
// Meldet sich der PC eine Minute lang nicht, obwohl gearbeitet wird, stimmt die Anzeige nicht mehr
static char claudeNow(const Claude& c, uint32_t now) {
  if (!c.at) return 'X';
  return (claudeWorks(c.code) || c.code == 'Q') && now - c.at > 60000 ? 'X' : c.code;
}

// Dreimal kurz hintereinander
struct Triple {
  int n = 0; uint32_t last = 0;
  bool hit(uint32_t now) {
    n = n && now - last < 600 ? n + 1 : 1;
    last = now;
    if (n < 3) return false;
    n = 0;
    return true;
  }
};

static uint32_t claudeColor(char c) {
  switch (c) {
    case 'Q': return 0xFFC53D;
    case 'F': return 0x3DE07A;
    case 'B': case 'X': return 0x6B7785;
    default:  return 0xFF8A4C;
  }
}
static const char* claudeTitle(char c) {
  switch (c) {
    case 'D': return "Denkt nach";
    case 'L': return "Liest";
    case 'E': return "Schreibt";
    case 'C': return "Fuehrt aus";
    case 'S': return "Sucht";
    case 'A': return "Schickt Helfer";
    case 'Q': return "Wartet auf dich";
    case 'F': return "Fertig";
    case 'B': return "Bereit";
    default:  return "Kein Kontakt";
  }
}

// Nur dieser Ausschnitt bewegt sich und wird bei jedem Bild neu uebertragen
static constexpr int CL_X = 70, CL_Y = 47, CL_W = 220, CL_H = 167;

template <class G> void claudeFigure(G& g, char c, uint32_t t) {
  const uint32_t acc = claudeColor(c), shell = 0xE9E4DA, dark = 0x1D232B;
  const bool works = claudeWorks(c), sleeps = c == 'B' || c == 'X';
  const float s = t / 1000.0f;
  const int y0 = 108 + lroundf((works ? 3 : 2) * sinf(s * (works ? 5 : 1.6f)));   // wippt
  auto col = [&](uint32_t v) { return uiCol(g, v); };

  // Antenne, Ohren, Kopf, Visier
  g.fillRect(CX - 2, y0 - 50, 4, 14, col(shell));
  bool blink = works ? (t / 250) % 2 : c == 'Q' ? (t / 400) % 2 : c == 'F';
  g.fillSmoothCircle(CX, y0 - 51, 5, col(blink ? acc : 0x4A5560));
  g.fillSmoothRoundRect(CX - 70, y0 - 14, 12, 28, 5, col(0xB9B3A7));
  g.fillSmoothRoundRect(CX + 58, y0 - 14, 12, 28, 5, col(0xB9B3A7));
  g.fillSmoothRoundRect(CX - 62, y0 - 38, 124, 76, 26, col(shell));
  g.fillSmoothRoundRect(CX - 50, y0 - 26, 100, 52, 18, col(dark));

  // Augen
  int ex = 0, ey = 0;
  if (c == 'D') { ex = lroundf(5 * sinf(s * 1.3f)); ey = -7; }
  if (c == 'L') { ex = lroundf(10 * sinf(s * 3)); ey = 5; }
  if (c == 'E' || c == 'C') { ex = lroundf(4 * sinf(s * 4)); ey = 6; }
  if (c == 'S' || c == 'A') ex = lroundf(12 * sinf(s * 2));
  bool lid = !sleeps && t % 3400 < 130;                      // blinzeln
  for (int side : {-1, 1}) {
    int x = CX + side * 22 + ex, y = y0 + ey;
    if (c == 'F')            g.fillArc(x, y + 5, 11, 7, 190, 350, col(acc));     // lacht
    else if (sleeps || lid)  g.fillSmoothRoundRect(x - 9, y + 2, 18, 4, 2, col(acc));
    else if (c == 'Q')       g.fillSmoothCircle(x, y, 11, col(acc));
    else                     g.fillSmoothRoundRect(x - 7, y - 10, 14, 20, 6, col(acc));
  }

  // Woran er arbeitet
  const int py = 182;
  switch (c) {
    case 'D':
      for (int i = 0; i < 3; i++) {
        float h = sinf(s * 5 - i * 0.8f);
        g.fillSmoothCircle(CX - 24 + i * 24, py - lroundf(7 * (h > 0 ? h : 0)), 7, col(h > 0 ? acc : 0x4A5560));
      }
      break;
    case 'L': case 'E': {
      g.fillSmoothRoundRect(CX - 44, py - 24, 88, 50, 5, col(0x2B333D));
      int step = (t / 90) % 44;                              // 4 Zeilen zu 11 Schritten
      for (int i = 0; i < 4; i++) {
        int full = i == 3 ? 44 : 68, w = full, y = py - 16 + i * 10;
        if (c == 'E') {
          w = i < step / 11 ? full : i == step / 11 ? full * (step % 11 + 1) / 11 : 0;
          if (i == step / 11) g.fillRect(CX - 32 + w, y - 2, 3, 8, col(0xFFFFFF));
        }
        if (w) g.fillRect(CX - 34, y, w, 4, col(c == 'L' && i == (int)(t / 450) % 4 ? acc : c == 'E' ? acc : 0x6B7785));
      }
      break;
    }
    case 'C': {
      g.fillSmoothRoundRect(CX - 52, py - 24, 104, 50, 5, col(0x2B333D));
      for (int i = 0; i < 3; i++) g.fillSmoothCircle(CX - 42 + i * 9, py - 16, 3, col(0x6B7785));
      uiText(g, ">", CX - 38, py + 7, acc, &lgfx::fonts::DejaVu18);
      int n = (t / 160) % 9;
      for (int i = 0; i < n && i < 6; i++) g.fillRect(CX - 26 + i * 10, py + 5, 7, 5, col(0xE8EDF2));
      if ((t / 300) % 2) g.fillRect(CX - 26 + (n < 6 ? n : 6) * 10, py - 1, 8, 14, col(acc));
      break;
    }
    case 'S': {
      int x = CX + lroundf(34 * sinf(s * 2)), y = py - 4 + lroundf(5 * cosf(s * 4));
      for (int i = 0; i < 3; i++) g.fillRect(CX - 50, py - 16 + i * 14, 100, 4, col(0x3A4450));
      g.drawWideLine(x + 9, y + 9, x + 20, y + 20, 3, col(acc));
      g.fillSmoothCircle(x, y, 15, col(acc));
      g.fillSmoothCircle(x, y, 11, col(dark));
      break;
    }
    case 'A':
      for (int i = 0; i < 3; i++) {
        int x = CX - 42 + i * 42, y = py + lroundf(5 * sinf(s * 6 + i * 2));
        g.fillSmoothRoundRect(x - 15, y - 12, 30, 24, 8, col(shell));
        g.fillSmoothRoundRect(x - 11, y - 7, 22, 14, 5, col(dark));
        g.fillSmoothCircle(x - 5, y, 2, col(acc));
        g.fillSmoothCircle(x + 5, y, 2, col(acc));
      }
      break;
    case 'Q':
      if (blink) g.fillSmoothRoundRect(CX - 20, py - 22, 40, 44, 12, col(acc));
      uiText(g, "?", CX, py + 1, blink ? 0x000000 : acc, &lgfx::fonts::DejaVu40);
      break;
    case 'F':
      g.fillSmoothCircle(CX, py, 22, col(acc));
      g.drawWideLine(CX - 10, py + 1, CX - 3, py + 8, 3, col(0x000000));
      g.drawWideLine(CX - 3, py + 8, CX + 11, py - 7, 3, col(0x000000));
      break;
    default: {                                               // schlaeft
      int n = (t / 700) % 4;
      for (int i = 0; i < n; i++)
        uiText(g, "z", CX + 6 + i * 16, py + 12 - i * 12, 0x9AA7B4, i < 1 ? (const lgfx::IFont*)&lgfx::fonts::DejaVu12 : i < 2 ? (const lgfx::IFont*)&lgfx::fonts::DejaVu18 : (const lgfx::IFont*)&lgfx::fonts::DejaVu24);
    }
  }
}

// Kuerzt den Text, bis er in die Breite passt
template <class G> void claudeFit(G& g, char* s, int width, const lgfx::IFont* f) {
  g.setFont(f);
  size_t n = strlen(s);
  if (g.textWidth(s) <= width) return;
  while (n > 3) {
    n--;
    s[n] = 0; s[n - 1] = s[n - 2] = '.';
    if (g.textWidth(s) <= width) return;
  }
}

template <class G> void uiClaude(G& g, const Claude& c, uint32_t now) {
  char code = claudeNow(c, now), s[64];
  g.fillScreen(uiCol(g, 0x000000));
  uiText(g, "Claude", CX, 32, 0x9AA7B4, &lgfx::fonts::DejaVu18);
  claudeFigure(g, code, now);
  uiText(g, claudeTitle(code), CX, 234, 0xFFFFFF, &lgfx::fonts::DejaVu24);
  snprintf(s, sizeof(s), "%s", code == 'X' ? "caddial-auto am PC?" : c.text);
  claudeFit(g, s, 270, &lgfx::fonts::DejaVu18);
  uiText(g, s, CX, 266, claudeColor(code) == 0x6B7785 ? 0x9AA7B4 : claudeColor(code), &lgfx::fonts::DejaVu18);
  if (claudeWorks(code) || code == 'F' || code == 'Q') {
    uint32_t sek = c.sek + (code == 'F' ? 0 : (now - c.at) / 1000);
    snprintf(s, sizeof(s), "%u:%02u min  %d %s", (unsigned)(sek / 60), (unsigned)(sek % 60), c.schritte, c.schritte == 1 ? "Schritt" : "Schritte");
    uiText(g, s, CX, 296, 0xE8EDF2, &lgfx::fonts::DejaVu18);
  }
  uiText(g, "3x tippen = zurueck", CX, 326, 0x6B7785, &lgfx::fonts::DejaVu12);
}

// Farbe einer der 8 Lampen im Lichtring
static uint32_t claudeRing(char c, int led, uint32_t t) {
  auto scale = [](uint32_t v, int p) { return ((v >> 16) * p / 100) << 16 | ((v >> 8 & 255) * p / 100) << 8 | (v & 255) * p / 100; };
  uint32_t col = claudeColor(c);
  if (claudeWorks(c)) {                                      // laeuft im Kreis
    int back = ((int)(t / 110) - led % 8 + 800000) % 8;
    return scale(col, back == 0 ? 100 : back == 1 ? 45 : back == 2 ? 15 : 0);
  }
  if (c == 'Q') return (t / 400) % 2 ? col : 0;              // blinkt
  if (c == 'F') return col;
  return scale(col, 25);
}
