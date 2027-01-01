#pragma once
// Einstellungen, die direkt am Geraet geaendert und dort gespeichert werden.
#include <math.h>
#include <stdint.h>
#include <stdio.h>

struct Settings {
  int tempo = 5;    // 1..10, 5 = normal, jedes Programm hat seinen eigenen Wert
  int beweg = 5;    // 1..10, Mauszeiger im Modus Bewegen, 1 = ein Punkt je Pixel, 10 = 5,5
  int zoom  = 1;    // 1..10, Empfindlichkeit vom Drehring je Funktion, 1 = einfach, 10 = 5,5-fach
  int dreh  = 1;
  int schieb = 1;
  int wisch = 0;    // 1 = Wischen in der Mitte bewegt die Ansicht, 0 = Touch nur zum Antippen
  int dir   = 0;    // 1 = Drehring umgekehrt
  int hell  = 6;    // 1..10, Display und Lichtring
  int bild  = 0;    // 0..3 = 0/90/180/270 Grad
  int autom = 1;    // Programm vom PC umschalten lassen
  int nur   = 1;    // Hauptbild wirkt nur, wenn das Programm am PC vorne ist
  int hint  = 1;    // Lichtring blinkt, wenn Claude wartet oder fertig ist
  int rechner = 0;  // 0 = auto (sagt das Hilfsprogramm), 1 = Windows oder Linux, 2 = Mac
  int bt    = 1;    // Bluetooth, wird benutzt, wenn kein Computer am USB-Kabel haengt
  int tast  = 0;    // Tastatur des Computers: 0 = auto, sonst Nummer aus LAYOUTS
};
enum { S_TEMPO, S_BEWEG, S_ZOOM, S_DREH, S_SCHIEB, S_WISCH, S_DIR, S_HELL, S_BILD, S_AUTO, S_NUR, S_HINT, S_RECH, S_TAST, S_BT, S_BACK, S_COUNT };

// Eingestellte Sprache der Tastatur am Computer, Kuerzel wie beim Hilfsprogramm
struct Layout { const char* code; const char* name; };
static const Layout LAYOUTS[] = {
  {"de", "Deutsch"}, {"en", "Englisch"}, {"es", "Spanisch"}, {"ch", "Schweiz"}, {"fr", "Franzoes."}, {"it", "Italienisch"},
  {"pt", "Portugal"}, {"sv", "Schwedisch"}, {"da", "Daenisch"}, {"hu", "Ungarisch"}, {"br", "Brasilien"},
};
static constexpr int LAYOUT_COUNT = sizeof(LAYOUTS) / sizeof(LAYOUTS[0]);
static int layoutByCode(const char* c) {                     // 1.., 0 = unbekannt
  for (int i = 0; i < LAYOUT_COUNT; i++) if (c[0] == LAYOUTS[i].code[0] && c[1] == LAYOUTS[i].code[1] && !c[2]) return i + 1;
  return 0;
}

struct SetRow { const char* name; const char* key; int Settings::*val; int lo, hi; };
static const SetRow SET_ROWS[S_BACK] = {
  {"Tempo",      "tempo", &Settings::tempo, 1, 10},
  {"Bewegen",    "ebeweg", &Settings::beweg, 1, 10},
  {"Zoom",       "ezoom", &Settings::zoom,  1, 10},
  {"Drehen",     "edreh", &Settings::dreh,  1, 10},
  {"Schieben",   "eschieb", &Settings::schieb, 1, 10},
  {"Wischen",    "wisch", &Settings::wisch, 0, 1},
  {"Richtung",   "dir",   &Settings::dir,   0, 1},
  {"Helligkeit", "hell",  &Settings::hell,  1, 10},
  {"Bild",       "bild",  &Settings::bild,  0, 3},
  {"Automatik",  "auto",  &Settings::autom, 0, 1},
  {"Auto-Pause", "nur", &Settings::nur, 0, 1},
  {"Claude blinkt", "hint", &Settings::hint, 0, 1},
  {"Computer",   "rech",  &Settings::rechner, 0, 2},
  {"Tastatur",   "tast",  &Settings::tast,  0, LAYOUT_COUNT},
  {"Bluetooth",  "bt",    &Settings::bt,    0, 1},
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
    case S_WISCH: case S_AUTO: case S_NUR: case S_HINT: case S_BT: snprintf(out, n, "%s", s.*SET_ROWS[row].val ? "an" : "aus"); break;
    case S_RECH: snprintf(out, n, "%s", s.rechner == 2 ? "Mac" : s.rechner ? "PC" : "auto"); break;
    case S_TAST: snprintf(out, n, "%s", s.tast ? LAYOUTS[s.tast - 1].name : "auto"); break;
    default:     snprintf(out, n, "%d", s.*SET_ROWS[row].val);
  }
}
// Rasten mal Empfindlichkeit: 1 = 1-fach, 2 = 1,5-fach ... 10 = 5,5-fach. Halbe Schritte
// bleiben in rest stehen, beim Wechsel der Drehrichtung faengt es neu an.
static int setScale(int steps, int sens, int unit, int& rest) {
  if ((steps > 0 && rest < 0) || (steps < 0 && rest > 0)) rest = 0;
  int v = steps * unit * (sens + 1) + rest;
  rest = v % 2;
  return v / 2;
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
