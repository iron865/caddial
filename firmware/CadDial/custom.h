#pragma once
// Selbst belegte Tasten. Sie ueberdecken die aus profile.h und werden je Programm im
// Geraet gespeichert. Der Tasten-Editor (docs/tasten.html) schickt sie ueber USB.
#include <string.h>
#include <vector>
#include "profile.h"

struct OwnKey {
  uint8_t page, slot, mod, key;
  char label[19], text[21];
};
static std::vector<OwnKey> own[PROFILE_COUNT];

static OwnKey* ownFind(int prof, int page, int slot) {
  for (auto& k : own[prof]) if (k.page == page && k.slot == slot) return &k;
  return nullptr;
}
// Gueltige Belegung eines Feldes: die eigene, sonst die aus profile.h
static Action keyAt(int prof, int page, int slot) {
  const OwnKey* k = ownFind(prof, page, slot);
  if (!k) return PROFILES[prof].page[page].act[slot];
  return {k->label, k->mod, k->key, k->text[0] ? k->text : nullptr};
}
static bool ownPlain(const char* s, size_t space) {
  if (strlen(s) >= space) return false;
  for (; *s; s++) if (*s < 32 || *s > 126) return false;
  return true;
}
// key = 0 und kein Text: Das Feld bleibt ohne Wirkung.
static bool ownSet(int prof, int page, int slot, int mod, int key, const char* label, const char* text) {
  if (prof < 0 || prof >= PROFILE_COUNT || page < 0 || page >= PROFILES[prof].pages || slot < 0 || slot > 5) return false;
  if (mod < 0 || mod > (C | S | A) || key < 0 || key > 255) return false;
  if (!ownPlain(label, sizeof(OwnKey::label)) || !ownPlain(text, sizeof(OwnKey::text))) return false;
  OwnKey* k = ownFind(prof, page, slot);
  if (!k) { own[prof].push_back({}); k = &own[prof].back(); }
  k->page = page; k->slot = slot; k->mod = mod; k->key = key;
  strcpy(k->label, label); strcpy(k->text, text);
  return true;
}
static void ownClear(int prof, int page = -1, int slot = -1) {
  auto& v = own[prof];
  for (size_t i = v.size(); i-- > 0;)
    if (page < 0 || (v[i].page == page && v[i].slot == slot)) v.erase(v.begin() + i);
}
// Speicherform: 1, dann je Taste Seite, Feld, Zusatztasten, Taste, Name\0, Text\0
static std::vector<uint8_t> ownPack(int prof) {
  std::vector<uint8_t> b = {1};
  for (auto& k : own[prof]) {
    b.insert(b.end(), {k.page, k.slot, k.mod, k.key});
    b.insert(b.end(), k.label, k.label + strlen(k.label) + 1);
    b.insert(b.end(), k.text, k.text + strlen(k.text) + 1);
  }
  return b;
}
static void ownUnpack(int prof, const uint8_t* b, size_t n) {
  own[prof].clear();
  if (!n || b[0] != 1 || b[n - 1] != 0) return;
  for (size_t i = 1; i + 6 <= n;) {
    const uint8_t* k = b + i;
    const char* label = (const char*)k + 4;
    size_t e = i + 4 + strlen(label) + 1;
    if (e >= n) return;
    const char* text = (const char*)b + e;
    ownSet(prof, k[0], k[1], k[2], k[3], label, text);
    i = e + strlen(text) + 1;
  }
}
static int profileByName(const char* s) {
  for (int i = 0; i < PROFILE_COUNT; i++) if (!strcmp(s, PROFILES[i].name)) return i;
  return -1;
}
