#pragma once
// Projekt-Uebersicht in der Claude-Anzeige: woran gearbeitet wurde, wann und wie lange.
// Das Hilfsprogramm caddial-auto schickt die Liste, das neueste Projekt zuerst:
//   PROJEKTE <Anzahl> <Zeit heute>
//   PROJEKT <Nummer> <Name> <zuletzt> <Dauer>       (getrennt durch Tabulatoren)
// Erst wenn die letzte Zeile da ist, loest die neue Liste die alte ab.
#include <string.h>
#include <vector>
#include "ui.h"

struct Projekt { char name[41], wann[20], dauer[20]; };
static constexpr int PROJ_MAX = 30;

static struct Projekte {
  std::vector<Projekt> da, neu;
  char heute[20] = "", heuteNeu[20] = "";
  int erwartet = -1, sel = 0;
  bool offen = false;                   // Liste statt Figur zu sehen
  uint32_t um = 0;                      // zuletzt gedreht oder gewischt

  bool beginn(int n, const char* tag) {
    if (n < 0 || n > PROJ_MAX) return false;
    neu.clear();
    erwartet = n;
    snprintf(heuteNeu, sizeof(heuteNeu), "%s", tag);
    if (!n) fertig();
    return true;
  }
  bool zeile(int i, const char* name, const char* wann, const char* dauer) {
    if (erwartet < 0 || i != (int)neu.size() || !*name) { erwartet = -1; return false; }
    Projekt p;
    snprintf(p.name, sizeof(p.name), "%s", name);
    snprintf(p.wann, sizeof(p.wann), "%s", wann);
    snprintf(p.dauer, sizeof(p.dauer), "%s", dauer);
    neu.push_back(p);
    if ((int)neu.size() == erwartet) fertig();
    return true;
  }
  void fertig() {
    int s = 0;                          // die Auswahl bleibt beim selben Projekt
    if (sel > 0 && sel < (int)da.size())
      for (size_t i = 0; i < neu.size(); i++) if (!strcmp(neu[i].name, da[sel].name)) s = i;
    da.swap(neu);
    neu.clear();
    memcpy(heute, heuteNeu, sizeof(heute));
    sel = s;
    erwartet = -1;
  }
  void drehe(int s, uint32_t now) {
    if (!offen) { offen = true; sel = 0; }                   // die erste Raste oeffnet nur
    else sel += s;
    int max = (int)da.size() - 1;
    sel = sel > max ? max : sel;
    sel = sel < 0 ? 0 : sel;
    um = now;
  }
} projekte;

template <class G> void uiProjekte(G& g, const Projekte& p) {
  const lgfx::IFont *klein = &lgfx::fonts::DejaVu12, *normal = &lgfx::fonts::DejaVu18;
  char s[48];
  g.fillScreen(uiCol(g, 0x000000));
  uiText(g, "Projekte", CX, 30, 0x9AA7B4, normal);
  if (p.da.empty()) {
    uiText(g, "Noch keine", CX, CY - 12, 0xFFFFFF, &lgfx::fonts::DejaVu24);
    uiText(g, "Sie kommen von selbst dazu", CX, CY + 24, 0x9AA7B4, klein);
    uiText(g, "Knopf = zurueck", CX, 322, 0x9AA7B4, klein);
    return;
  }
  if (p.heute[0]) {
    snprintf(s, sizeof(s), "heute %s", p.heute);
    uiText(g, s, CX, 54, 0xFF8A4C, klein);
  }
  for (int d = -2; d <= 2; d++) {
    int i = p.sel + d, y = CY - 6 + d * 42;
    if (i < 0 || i >= (int)p.da.size()) continue;
    snprintf(s, sizeof(s), "%s", p.da[i].name);
    const lgfx::IFont* f = normal;
    if (!d) {
      g.fillSmoothRoundRect(CX - 154, y - 19, 308, 38, 19, uiCol(g, 0xFF8A4C));
      g.setFont(normal);
      if (g.textWidth(s) > 284) f = klein;                   // lange Namen lieber kleiner als gekuerzt
    }
    uiFit(g, s, !d ? 284 : d == 1 || d == -1 ? 290 : 262, f);
    uiText(g, s, CX, y, !d ? 0x000000 : d == 1 || d == -1 ? 0xE8EDF2 : 0x6B7785, f);
  }
  const Projekt& a = p.da[p.sel];
  uiText(g, a.wann, CX, 296, 0xFFFFFF, normal);
  uiText(g, a.dauer, CX, 319, 0x9AA7B4, klein);
  snprintf(s, sizeof(s), "%d/%d", p.sel + 1, (int)p.da.size());
  uiText(g, s, CX, 340, 0x6B7785, klein);
}
