#pragma once
// ---------------------------------------------------------------
//  Programm-Profile. Hier passt du Tasten und Navigation an.
//
//  Taste:  {"Name", Zusatztasten, Taste}      z. B. {"Undo", C, 'z'}
//          {"Name", 0, 0, "l"}                tippt "l" + Enter (CADCraft)
//  Zusatztasten: C = Strg, S = Umschalt, A = Alt, kombinierbar: C|S
//  Seiten und Programme nur hinten anfuegen: Eigene Tasten aus dem
//  Tasten-Editor (custom.h) merken sich die Nummer der Seite.
//  Beschriftung ohne Umlaute. Feld 0 (oben) und 3 (unten) haben mehr
//  Platz, die anderen etwa 7 Zeichen.
// ---------------------------------------------------------------
#include <stdint.h>
#include <string.h>

enum : uint8_t { C = 1, S = 2, A = 4 };

struct Nav { uint8_t mod, btn1, btn2; };         // Tasten halten + Maustaste(n) ziehen
struct Key { uint8_t mod, key; };
struct Action { const char* label; uint8_t mod, key; const char* text; };

enum DialType : uint8_t { D_WHEEL, D_DRAG, D_KEYS };
struct Mode {                                    // was der Drehring macht
  const char* name;
  DialType type;
  uint8_t mod;                                   // D_WHEEL: gehaltene Zusatztasten
  Nav nav;                                       // D_DRAG: seitlich ziehen
  Key cw, ccw;                                   // D_KEYS: rechtsherum / linksherum
  bool scroll;                                   // Wischen: true = scrollen, false = ziehen mit "swipe"
  Nav swipe;
};
struct Page { const char* name; Action act[6]; };  // Felder im Uhrzeigersinn, 0 = oben
struct Profile {
  const char* name;
  uint32_t rgb;                                  // Farbe des Programmlogos fuer den Lichtring
  int8_t zoomDir;                                // -1, falls das Rad verkehrt herum wirkt
  Mode mode[3];
  const Page* page;
  uint8_t pages;
  uint32_t rgb2;                                 // zweite Logofarbe fuer den halben Ring, 0 = keine
};

// Modus 0 gibt es in jedem Programm: Der Finger in der Mitte bewegt den Mauszeiger, Tippen klickt,
// der Drehring kippt das Modell. Programme ohne 3D-Ansicht nehmen dafuer ihren ersten Modus.
// Danach kommen die drei Modi des Programms.
enum { MODE_MOVE, MODE_COUNT = 4 };
static const Mode& modeOf(const Profile& p, int m) { return p.mode[m > 0 ? m - 1 : 0]; }

static const Mode* tiltOf(const Profile& p) {    // Modus, der die 3D-Ansicht dreht, sonst nullptr
  for (const Mode& m : p.mode) if (m.type == D_DRAG && strcmp(m.name, "Schieben")) return &m;
  return nullptr;
}

// Farben der Modi auf dem Display
static const uint32_t MODE_RGB[MODE_COUNT] = {0xFFD23F, 0x2FA8FF, 0xFF8A2B, 0x3DDC84};

// ---------- Bausteine ----------
static constexpr Nav NAV_NONE = {0, 0, 0};
static constexpr Nav PAN_MID = {0, MOUSE_MIDDLE, 0};
#define WHEEL(n, m, sw)         {n, D_WHEEL, m, NAV_NONE, {0, 0}, {0, 0}, false, sw}
#define WHEEL_SCR(n, m)         {n, D_WHEEL, m, NAV_NONE, {0, 0}, {0, 0}, true, NAV_NONE}
#define DRAGM(n, nv)            {n, D_DRAG, 0, nv, {0, 0}, {0, 0}, false, nv}
#define KEYS(n, m1, k1, m2, k2, sw)  {n, D_KEYS, 0, NAV_NONE, {m1, k1}, {m2, k2}, false, sw}
#define KEYS_SCR(n, m1, k1, m2, k2)  {n, D_KEYS, 0, NAV_NONE, {m1, k1}, {m2, k2}, true, NAV_NONE}
#define UNDO       {"Undo", C, 'z'}
#define REDO_Z     {"Redo", C | S, 'z'}
#define REDO_Y     {"Redo", C, 'y'}
#define SAVE       {"Speichern", C, 's'}
#define PAGES(p)   p, sizeof(p) / sizeof(p[0])

// ============ SolidCraft (Navigation "Fusion", Voreinstellung) ============
static const Page P_SOLID[] = {
  {"Ansicht", {{"Einpassen", 0, KEY_END}, {"Vorne", C, '1'}, {"Oben", C, '5'},
               {"Isometrisch", C, '7'}, {"Links", C, '3'}, {"Rechts", C, '4'}}},
  {"Modell",  {{"Extrudieren", 0, 'e'}, {"Ziehen", 0, 'q'}, {"Bohrung", 0, 'h'},
               {"Verrunden", 0, 'f'}, {"Schieb", 0, 'm'}, {"Gelenk", 0, 'j'}}},
  {"Skizze",  {{"Linie", 0, 'l'}, {"Kreis", 0, 'c'}, {"Eckig", 0, 'r'},
               {"Bemassung", 0, 'd'}, {"Trimmen", 0, 't'}, {"Offset", 0, 'o'}}},
  {"Pruefen", {{"Messen", 0, 'i'}, {"Isolier", C, 'i'}, {"Farbe", 0, 'a'},
               {"Sichtbarkeit", 0, 'v'}, {"Konstr.", 0, 'x'}, {"Projiz.", 0, 'p'}}},
  {"Allgemein", {{"Befehl suchen", 0, 's'}, REDO_Y, {"Erneut", S, 'r'},
               SAVE, {"Abbruch", 0, KEY_ESC}, UNDO}},
};

// ============ ArtCraft ============
static const Page P_CADCRAFT[] = {        // Befehle werden in die Befehlszeile getippt
  {"Zeichnen", {{"Linie", 0, 0, "l"}, {"Polylin", 0, 0, "pl"}, {"Kreis", 0, 0, "c"},
               {"Rechteck", 0, 0, "rec"}, {"Schraff", 0, 0, "h"}, {"Mass", 0, 0, "dli"}}},
  {"Aendern", {{"Schieben", 0, 0, "m"}, {"Kopie", 0, 0, "co"}, {"Drehen", 0, 0, "ro"},
               {"Spiegeln", 0, 0, "mi"}, {"Offset", 0, 0, "o"}, {"Stutzen", 0, 0, "tr"}}},
  {"Allgemein", {{"Zoom", 0, 0, "z"}, REDO_Z, {"Messen", 0, 0, "di"},
               SAVE, {"Abbruch", 0, KEY_ESC}, UNDO}},
};
static const Page P_PHOTO[] = {
  {"Werkzeuge", {{"Freistellen", 0, 'c'}, {"Pinsel", 0, 'b'}, {"Zeiger", 0, 'v'},
               {"Radierer", 0, 'e'}, {"Lasso", 0, 'l'}, {"Text", 0, 't'}}},
  {"Retusche", {{"Reparatur", 0, 'j'}, {"Stempel", 0, 's'}, {"Verlauf", 0, 'g'},
               {"Zauberstab", 0, 'w'}, {"Pipette", 0, 'i'}, {"Pfad", 0, 'p'}}},
  {"Ebenen",  {{"Neue Ebene", C | S, 'n'}, {"Kopie", C, 'j'}, {"Transf.", C, 't'},
               {"Abwahl", C, 'd'}, {"Alles", C, 'a'}, {"Invert", S, KEY_F7}}},
  {"Ansicht", {{"Einpassen", C, '0'}, {"100 %", C, '1'}, REDO_Z,
               SAVE, UNDO, {"Vollbild", 0, 'f'}}},
};
static const Page P_VECTOR[] = {
  {"Werkzeuge", {{"Auswahl", 0, 'v'}, {"Direkt", 0, 'a'}, {"Pfad", 0, 'p'},
               {"Text", 0, 't'}, {"Kreis", 0, 'l'}, {"Eckig", 0, 'm'}}},
  {"Ansicht", {{"Einpassen", C, '0'}, {"Umriss", C, 'y'}, {"Lineal", C, 'r'},
               {"Praesentieren", S, 'f'}, {"Hilfsl.", C, 'u'}, {"Kanten", C, 'h'}}},
  {"Allgemein", {{"Effekt erneut", C | S, 'e'}, REDO_Z, {"Kopie", C, 'c'},
               SAVE, {"Einfg.", C, 'v'}, UNDO}},
};
static const Page P_FILM[] = {
  {"Wiedergabe", {{"Play / Stop", 0, ' '}, {"Vor", 0, 'l'}, {"Halt", 0, 'k'},
               {"In bis Out", A, 'k'}, {"Zurueck", 0, 'j'}, {"Ganz", S, 'z'}}},
  {"Schnitt", {{"Schnitt setzen", C, 'k'}, {"Klinge", 0, 'c'}, {"Ripple", 0, 'b'},
               {"Clip waehlen", 0, 'd'}, {"Auswahl", 0, 'v'}, {"Fang", 0, 's'}}},
  {"Clip",    {{"Tempo / Dauer", C, 'r'}, {"Pegel", 0, 'g'}, {"Blende", C, 'd'},
               {"Lueckenlos", S, KEY_DELETE}, {"Gruppe", C, 'g'}, {"Aktiv", S, 'e'}}},
  {"Allgemein", {{"Import", C, 'i'}, REDO_Z, {"Kopie", C, 'c'},
               SAVE, {"Einfg.", C, 'v'}, UNDO}},
};
static const Page P_LIGHT[] = {
  {"Bewerten", {{"Auswaehlen", 0, 'p'}, {"3 Stern", 0, '3'}, {"5 Stern", 0, '5'},
               {"Ablehnen", 0, 'x'}, {"0 Stern", 0, '0'}, {"Rot", 0, '6'}}},
  {"Ansicht", {{"Raster", 0, 'g'}, {"Detail", 0, 'd'}, {"Vergl.", S, 'c'},
               {"Vorher/Nach", 0, 'y'}, {"Einpass", C, '0'}, {"Clip", 0, 'j'}}},
  {"Bearbeiten", {{"Automatisch", S, 'a'}, {"Schnitt", 0, 'c'}, {"Masken", 0, 'm'},
               {"Entfernen", 0, 'h'}, {"Pinsel", 0, 'b'}, {"Weissab", 0, 'w'}}},
  {"Allgemein", {{"Exportieren", S, 'e'}, REDO_Z, {"Import", C | S, 'i'},
               {"PhotoCraft", C | S, 'e'}, {"Vollbild", 0, 'f'}, UNDO}},
};
static const Page P_PDF[] = {
  {"Ansicht", {{"Einpassen", C, '0'}, {"Breite", C, '2'}, {"100 %", C, '1'},
               {"Vollbild", C, 'l'}, {"Hand", 0, 'h'}, {"Auswahl", 0, 'v'}}},
  {"Allgemein", {{"Suchen", C, 'f'}, {"Drucken", C, 'p'}, {"Notizen", C, 'm'},
               SAVE, {"Lesez.", C, 'b'}, UNDO}},
};
static const Page P_EFFECT[] = {
  {"Eigenschaft", {{"Position", 0, 'p'}, {"Skalier", 0, 's'}, {"Drehung", 0, 'r'},
               {"Deckkraft", 0, 't'}, {"Anker", 0, 'a'}, {"Effekte", 0, 'e'}}},
  {"Zeitleiste", {{"Vorschau", 0, ' '}, {"Easy E.", 0, KEY_F9}, {"Teilen", C | S, 'd'},
               {"Graph Editor", S, KEY_F3}, {"Beginn", 0, 'b'}, {"Ende", 0, 'n'}}},
  {"Werkzeuge", {{"Auswahl", 0, 'v'}, {"Form", 0, 'q'}, {"Pfad", 0, 'g'},
               {"Text", C, 't'}, {"Hand", 0, 'h'}, {"Drehen", 0, 'w'}}},
  {"Allgemein", {{"Neue Flaeche", C, 'y'}, REDO_Z, {"Alles", C, 'a'},
               SAVE, {"Kopie", C, 'c'}, UNDO}},
};
static const Page P_ANI[] = {
  {"Zeitleiste", {{"Play / Stop", 0, KEY_RETURN}, {"Bild +", 0, KEY_F5}, {"Schl.", 0, KEY_F6},
               {"Leerbild", 0, KEY_F7}, {"Bild -", S, KEY_F5}, {"Zwiebel", A | S, 'o'}}},
  {"Werkzeuge", {{"Auswahl", 0, 'v'}, {"Pinsel", 0, 'b'}, {"Transf.", 0, 'q'},
               {"Fuelleimer", 0, 'k'}, {"Radier.", 0, 'e'}, {"Pfad", 0, 'p'}}},
  {"Allgemein", {{"Einpassen", C, '0'}, REDO_Y, {"Symbol", 0, KEY_F8},
               SAVE, {"Gruppe", C, 'g'}, UNDO}},
};
static const Page P_DESIGN[] = {
  {"Ansicht", {{"Einpassen", C, '0'}, {"100 %", C, '1'}, {"Lineal", C, 'r'},
               {"Vorschau", 0, 'w'}, {"Gehe zu", C, 'j'}, {"Panels", 0, KEY_TAB}}},
  {"Text",    {{"Zeichen", C, 't'}, {"Mitte", C | S, 'c'}, {"Rechts", C | S, 'r'},
               {"Blocksatz", C | S, 'j'}, {"Links", C | S, 'l'}, {"Text", C, 'y'}}},
  {"Allgemein", {{"Suchen", C, 'f'}, REDO_Z, {"Gruppe", C, 'g'},
               SAVE, {"Sperren", C, 'l'}, UNDO}},
};
static const Page P_FIG[] = {
  {"Werkzeuge", {{"Bewegen", 0, 'v'}, {"Rahmen", 0, 'f'}, {"Eckig", 0, 'r'},
               {"Text", 0, 't'}, {"Kreis", 0, 'o'}, {"Pfad", 0, 'p'}}},
  {"Layout",  {{"Auto-Layout", S, 'a'}, {"Mitte", A, 'h'}, {"Rechts", A, 'd'},
               {"Gruppieren", C, 'g'}, {"Links", A, 'a'}, {"Dupliz.", C, 'd'}}},
  {"Allgemein", {{"Einpassen", S, '1'}, REDO_Z, {"Auswahl", S, '2'},
               {"Befehle", C, 'k'}, {"Notiz", 0, 'c'}, UNDO}},
};
static const Page P_TEXTURE[] = {
  {"Malen",   {{"Pinsel", 0, '1'}, {"Radier.", 0, '2'}, {"Projiz.", 0, '3'},
               {"Klonen", 0, '6'}, {"Fuellen", 0, '4'}, {"Wischen", 0, '5'}}},
  {"Ansicht", {{"Einpassen", 0, 'f'}, {"3D", 0, KEY_F2}, {"2D", 0, KEY_F3},
               {"3D und 2D", 0, KEY_F1}, {"Kanal", 0, 'c'}, {"Mater.", 0, 'm'}}},
  {"Modus",   {{"Malmodus", 0, KEY_F9}, {"Render", 0, KEY_F10}, {"Symm.", 0, 'l'},
               {"Backen", 0, KEY_F8}, {"Maske", 0, 'u'}, {"Lazy", 0, 'd'}}},
  {"Allgemein", {{"Exportieren", C | S, 'e'}, REDO_Y, {"Gruppe", C, 'g'},
               SAVE, {"Dupliz.", C, 'd'}, UNDO}},
};
static const Page P_MATERIAL[] = {
  {"Graph",   {{"Neuer Knoten", 0, ' '}, {"Dupliz.", C, 'd'}, {"Reihe", 0, 'h'},
               {"Einpassen", 0, 'f'}, {"Spalte", 0, 'v'}, {"Suchen", C, 'f'}}},
  {"Allgemein", {{"Exportieren", C, 'b'}, REDO_Y, {"Kopie", C, 'c'},
               SAVE, {"Einfg.", C, 'v'}, UNDO}},
};
static const Page P_SOUND[] = {
  {"Transport", {{"Play / Stop", 0, ' '}, {"Aufnah.", 0, KEY_F12}, {"Ende", 0, KEY_END},
               {"Loop", C | S, 'l'}, {"Halb", S, ' '}, {"Anfang", 0, KEY_HOME}}},
  {"Schnitt", {{"Teilen", C, 'e'}, {"Dupliz.", C, 'd'}, {"Trimmen", C, 't'},
               {"Alles zeigen", A, 'a'}, {"Stumm", C, 'm'}, {"Auswahl", A, 'f'}}},
  {"Allgemein", {{"Transport", C, '1'}, REDO_Z, {"Kopie", C, 'c'},
               SAVE, {"Einfg.", C, 'v'}, UNDO}},
};
static const Page P_WORD[] = {
  {"Text",    {{"Fett", C, 'b'}, {"Kursiv", C, 'i'}, {"Mitte", C, 'e'},
               {"Blocksatz", C, 'j'}, {"Links", C, 'l'}, {"Liste", C | S, 'l'}}},
  {"Allgemein", {{"Suchen", C, 'f'}, REDO_Y, {"Einfg.", C, 'v'},
               SAVE, {"Kopie", C, 'c'}, UNDO}},
};
static const Page P_DECK[] = {
  {"Praesentation", {{"Start", 0, KEY_F5}, {"Ab hier", S, KEY_F5}, {"Ende", 0, KEY_ESC},
               {"Einpassen", C, '0'}, {"Letzte", 0, KEY_END}, {"Erste", 0, KEY_HOME}}},
  {"Allgemein", {{"Duplizieren", C, 'd'}, REDO_Y, {"Einfg.", C, 'v'},
               SAVE, {"Kopie", C, 'c'}, UNDO}},
};
static const Page P_STENCIL[] = {
  {"Werkzeuge", {{"Auswahl", 0, 'v'}, {"Eckig", 0, 'r'}, {"Ellipse", 0, 'o'},
               {"Freihand", 0, 'n'}, {"Messer", 0, 'k'}, {"Radier.", 0, 'e'}}},
  {"Allgemein", {{"Seite fuellen", C | S, 'f'}, REDO_Z, {"Kopie", C, 'c'},
               {"Oeffnen", C, 'o'}, {"Einfg.", C, 'v'}, UNDO}},
};
static const Page P_GRID[] = {
  {"Tabelle", {{"Zelle aendern", 0, KEY_F2}, {"Fett", C, 'b'}, {"Tabelle", C, 't'},
               {"Filter", C | S, 'l'}, {"Kursiv", C, 'i'}, {"Rechnen", 0, KEY_F9}}},
  {"Allgemein", {{"Gehe zu", C, 'g'}, REDO_Y, {"Einfg.", C, 'v'},
               SAVE, {"Kopie", C, 'c'}, UNDO}},
};
static const Page P_ANYTHING[] = {
  {"Allgemein", {{"Befehle", C, 'k'}, {"Neu", C, 'n'}, {"Oeffnen", C, 'o'},
               {"Alles markieren", C, 'a'}, {"Kopie", C, 'c'}, UNDO}},
};

// ============ andere CAD-Programme ============
static const Page P_FUSION[] = {
  {"Modell",  {{"Einpassen", 0, KEY_F6}, {"Extrude", 0, 'e'}, {"Ziehen", 0, 'q'},
               UNDO, {"Messen", 0, 'i'}, {"Mass", 0, 'd'}}},
};
static const Page P_FREECAD[] = {
  {"Ansicht", {{"Abbruch", 0, KEY_ESC}, {"Vorne", 0, '1'}, {"Oben", 0, '2'},
               UNDO, {"Iso", 0, '0'}, {"Rechts", 0, '3'}}},
};
static const Page P_ONSHAPE[] = {
  {"Ansicht", {{"Einpassen", 0, 'f'}, {"Vorne", S, '1'}, {"Oben", S, '5'},
               UNDO, {"Iso", S, '7'}, {"Mass", 0, 'd'}}},
};
static const Page P_TINKER[] = {
  {"Modell",  {{"Einpassen", 0, 'f'}, {"Dupliz.", C, 'd'}, {"Ebene", 0, 'w'},
               UNDO, {"Lineal", 0, 'r'}, {"Ablegen", 0, 'd'}}},
};

static constexpr Nav ORB_SHIFT = {S, MOUSE_MIDDLE, 0};
static constexpr Nav ORB_RIGHT = {0, MOUSE_RIGHT, 0};
static constexpr Nav ORB_FREEC = {0, MOUSE_MIDDLE, MOUSE_LEFT};
static constexpr Nav ORB_ALT = {A, MOUSE_LEFT, 0};
static constexpr Nav PAN_ALT = {A, MOUSE_MIDDLE, 0};
static constexpr Nav ORB_LEFT = {0, MOUSE_LEFT, 0};
#define M_3D(orb, pan)  {WHEEL("Zoom", 0, orb), DRAGM("Drehen", orb), DRAGM("Schieben", pan)}
#define VERLAUF_Z  KEYS("Undo", C | S, 'z', C, 'z', PAN_MID)
#define VERLAUF_ZS KEYS_SCR("Undo", C | S, 'z', C, 'z')
#define VERLAUF_YS KEYS_SCR("Undo", C, 'y', C, 'z')

static const Profile PROFILES[] = {
  {"SolidCraft",   0x1878E8, 1, M_3D(ORB_SHIFT, PAN_MID), PAGES(P_SOLID)},
  {"CADCraft",     0x14A3C7, 1, {WHEEL("Zoom", 0, PAN_MID), DRAGM("Schieben", PAN_MID), VERLAUF_Z}, PAGES(P_CADCRAFT)},
  {"PhotoCraft",   0x2F7BF5, 1, {WHEEL("Zoom", A, PAN_MID), WHEEL_SCR("Rollen", 0), VERLAUF_Z}, PAGES(P_PHOTO)},
  {"VectorCraft",  0xE8573F, 1, {WHEEL("Zoom", A, PAN_MID), WHEEL_SCR("Rollen", 0), VERLAUF_Z}, PAGES(P_VECTOR)},
  {"FilmCraft",    0x8B5CF6, 1, {KEYS_SCR("Bild", 0, KEY_RIGHT_ARROW, 0, KEY_LEFT_ARROW),
                       KEYS_SCR("Schnitt", 0, KEY_DOWN_ARROW, 0, KEY_UP_ARROW), VERLAUF_ZS}, PAGES(P_FILM)},
  {"LightCraft",   0xF2A516, 1, {KEYS("Foto", 0, KEY_RIGHT_ARROW, 0, KEY_LEFT_ARROW, PAN_MID),
                       WHEEL("Zoom", C, PAN_MID), VERLAUF_Z}, PAGES(P_LIGHT)},
  {"EffectCraft",  0xE0368F, 1, {KEYS("Bild", 0, KEY_PAGE_DOWN, 0, KEY_PAGE_UP, PAN_MID),
                       WHEEL("Zoom", 0, PAN_MID), VERLAUF_Z}, PAGES(P_EFFECT)},
  {"AniCraft",     0xDAC604, 1, {KEYS("Bild", 0, '.', 0, ',', PAN_MID),
                       WHEEL("Zoom", C, PAN_MID), KEYS("Undo", C, 'y', C, 'z', PAN_MID)}, PAGES(P_ANI)},
  {"DesignCraft",  0x7BB51C, 1, {WHEEL("Zoom", A, PAN_MID), KEYS("Seite", S, KEY_PAGE_DOWN, S, KEY_PAGE_UP, PAN_MID),
                       VERLAUF_Z}, PAGES(P_DESIGN)},
  {"FigCraft",     0x02DA96, 1, {WHEEL("Zoom", C, PAN_MID), WHEEL_SCR("Rollen", 0), VERLAUF_Z}, PAGES(P_FIG)},
  {"TextureCraft", 0xC2672B, 1, M_3D(ORB_ALT, PAN_ALT), PAGES(P_TEXTURE)},
  {"MaterialCraft", 0x178A9C, 1, {WHEEL("Zoom", 0, PAN_MID), DRAGM("3D", ORB_LEFT),
                       KEYS("Undo", C, 'y', C, 'z', PAN_MID)}, PAGES(P_MATERIAL)},
  {"SoundCraft",   0x14A9C4, 1, {WHEEL_SCR("Zoom", C), WHEEL_SCR("Rollen", 0), VERLAUF_ZS}, PAGES(P_SOUND)},
  {"WordCraft",    0x3B5BDB, 1, {WHEEL_SCR("Rollen", 0), WHEEL_SCR("Zoom", C), VERLAUF_YS}, PAGES(P_WORD)},
  {"DeckCraft",    0xF26B1D, 1, {KEYS_SCR("Folie", 0, KEY_PAGE_DOWN, 0, KEY_PAGE_UP), WHEEL_SCR("Zoom", C), VERLAUF_YS},
                      PAGES(P_DECK)},
  {"GridCraft",    0x1F9D55, 1, {WHEEL_SCR("Rollen", 0), WHEEL_SCR("Zoom", C),
                       KEYS_SCR("Blatt", C, KEY_PAGE_DOWN, C, KEY_PAGE_UP)}, PAGES(P_GRID)},
  {"PdfCraft",     0xB70228, 1, {WHEEL_SCR("Rollen", 0), WHEEL_SCR("Zoom", C), VERLAUF_ZS}, PAGES(P_PDF)},
  {"StencilCraft", 0x702387, 1, {WHEEL("Zoom", 0, PAN_MID), DRAGM("Schieben", PAN_MID), VERLAUF_Z}, PAGES(P_STENCIL)},
  {"CraftAnything", 0x4E7BFB, 1, {WHEEL_SCR("Rollen", 0), WHEEL_SCR("Rollen", 0), VERLAUF_ZS}, PAGES(P_ANYTHING)},
  {"Fusion",       0xFF6A00, 1, M_3D(ORB_SHIFT, PAN_MID), PAGES(P_FUSION)},
  {"FreeCAD",      0xCB333B, 1, M_3D(ORB_FREEC, PAN_MID), PAGES(P_FREECAD), 0x418FDE},
  {"Onshape",      0x64BC4F, 1, M_3D(ORB_RIGHT, PAN_MID), PAGES(P_ONSHAPE)},
  {"Tinkercad",    0x1477D1, 1, M_3D(ORB_RIGHT, PAN_MID), PAGES(P_TINKER)},
};
static constexpr int PROFILE_COUNT = sizeof(PROFILES) / sizeof(PROFILES[0]);
