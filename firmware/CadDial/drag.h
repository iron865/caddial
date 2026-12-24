#pragma once
// Haelt die Maustasten fuers Drehen/Schieben und bringt den Mauszeiger
// danach wieder an seinen Ausgangspunkt zurueck.
#include <stdlib.h>
#include "profile.h"

template <class Hid> class Drag {
  Hid& hid;
  Nav nav{};
  bool held = false;
  int px = 0, py = 0;       // noch zu senden
  int nx = 0, ny = 0;       // bereits gesendet, wird spaeter zurueckgefahren
  uint32_t lastInput = 0, lastTick = 0;
  static int clip(int v, int m) { return v > m ? m : v < -m ? -m : v; }
  static bool same(const Nav& a, const Nav& b) {
    return a.mod == b.mod && a.btn1 == b.btn1 && a.btn2 == b.btn2;
  }

 public:
  bool touching = false;    // Finger liegt noch auf
  explicit Drag(Hid& h) : hid(h) {}
  bool active() const { return held; }

  void add(const Nav& n, int dx, int dy, uint32_t now) {
    if (held && !same(n, nav)) release();
    if (!held) {
      nav = n;
      if (nav.mod) { hid.modDown(nav.mod); hid.wait(10); }
      hid.btnDown(nav.btn1);
      hid.wait(10);
      if (nav.btn2) { hid.btnDown(nav.btn2); hid.wait(10); }
      held = true;
    }
    px += dx; py += dy;
    lastInput = now;
  }

  void release() {
    if (!held) return;
    if (nav.btn2) hid.btnUp(nav.btn2);
    hid.btnUp(nav.btn1);
    hid.wait(10);
    if (nav.mod) hid.modUp(nav.mod);
    held = false;
    px = py = 0;
  }

  void tick(uint32_t now) {
    if (now - lastTick < 8) return;
    lastTick = now;
    if (held) {
      int dx = clip(px, 40), dy = clip(py, 40);
      if (dx || dy) {
        hid.move(dx, dy);
        px -= dx; py -= dy; nx += dx; ny += dy;
      } else if (!touching && now - lastInput > 220) {
        release();
      }
    } else if (nx || ny) {
      int dx = clip(-nx, 40), dy = clip(-ny, 40);
      hid.move(dx, dy);
      nx += dx; ny += dy;
    }
  }
};
