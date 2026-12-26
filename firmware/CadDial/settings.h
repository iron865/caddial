#pragma once
// Einstellungen, die direkt am Geraet geaendert und dort gespeichert werden.
#include <math.h>
#include <stdint.h>
#include <stdio.h>

struct Settings {
  int tempo = 5;    // 1..10, 5 = normal, jedes Programm hat seinen eigenen Wert
  int dir   = 0;    // 1 = Drehring umgekehrt
  int hell  = 6;    // 1..10, Display und Lichtring
  int bild  = 0;    // 0..3 = 0/90/180/270 Grad
  int autom = 1;    // Programm vom PC umschalten lassen
  int hint  = 1;    // Lichtring blinkt, wenn Claude wartet oder fertig ist
};
enum { S_TEMPO, S_DIR, S_HELL, S_BILD, S_AUTO, S_HINT, S_BACK, S_COUNT };

struct SetRow { const char* name; const char* key; int Settings::*val; int lo, hi; };
static const SetRow SET_ROWS[S_BACK] = {
  {"Tempo",      "tempo", &Settings::tempo, 1, 10},
  {"Richtung",   "dir",   &Settings::dir,   0, 1},
  {"Helligkeit", "hell",  &Settings::hell,  1, 10},
  {"Bild",       "bild",  &Settings::bild,  0, 3},
  {"Automatik",  "auto",  &Settings::autom, 0, 1},
  {"Claude blinkt", "hint", &Settings::hint, 0, 1},
};

static int setLimit(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void setChange(Settings& s, int row, int steps) {
  const SetRow& r = SET_ROWS[row];
  int& v = s.*r.val;
  if (r.hi == 1)          v ^= steps & 1;                 // zwei Werte: jede Raste schaltet um
  else if (row == S_BILD) v = ((v + steps) % 4 + 4) % 4;  // im Kreis
  else                    v = setLimit(v + steps, r.lo, r.hi);
}
static void setText(const Settings& s, int row, char* out, size_t n) {
  switch (row) {
    case S_DIR:  snprintf(out, n, "%s", s.dir ? "umgekehrt" : "normal"); break;
    case S_BILD: snprintf(out, n, "%d Grad", s.bild * 90); break;
    case S_AUTO: case S_HINT: snprintf(out, n, "%s", s.*SET_ROWS[row].val ? "an" : "aus"); break;
    default:     snprintf(out, n, "%d", s.*SET_ROWS[row].val);
  }
}
static int setBacklight(const Settings& s) { return 10 + s.hell * 24; }   // 6 -> 154, 10 -> 250
static int setRing(const Settings& s)      { return s.hell * 7; }         // 6 -> 42

// Logofarbe fuer die LEDs umrechnen: Ohne Gamma wirken sie blass, und ohne das
// Anheben auf volle Staerke waeren dunkle Logos (Lila, Dunkelrot) kaum zu sehen.
static uint32_t ringColor(uint32_t rgb) {
  int c[3] = {(int)(rgb >> 16 & 255), (int)(rgb >> 8 & 255), (int)(rgb & 255)}, top = 1;
  for (int v : c) if (v > top) top = v;
  uint32_t out = 0;
  for (int v : c) out = out << 8 | (uint32_t)lroundf(255 * powf((float)v / top, 2.2f));
  return out;
}
