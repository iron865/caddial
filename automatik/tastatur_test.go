package main

import (
	"regexp"
	"testing"
	"time"
)

func TestKuerzel(t *testing.T) {
	for s, soll := range map[string]string{"de": "de", "de+nodeadkeys": "de", "de,us": "de", " us ": "en", "us(intl)": "en", "gb": "en", "ch+fr": "ch", "br": "br", "latam": "es", "dk": "da", "se": "sv", "jp": "-", "": "-"} {
		if k := kuerzel(s); k != soll {
			t.Errorf("%q: %s", s, k)
		}
	}
	for id, soll := range map[uint16]string{0x0407: "de", 0x0c07: "de", 0x0807: "ch", 0x100c: "ch", 0x0409: "en", 0x0809: "en", 0x040c: "fr", 0x080a: "es", 0x0816: "pt", 0x0416: "br", 0x0406: "da", 0x041d: "sv", 0x0410: "it", 0x040e: "hu", 0x0411: "-", 0: "-"} {
		if k := kuerzelWindows(id); k != soll {
			t.Errorf("%#x: %s", id, k)
		}
	}
	for s, soll := range map[string]string{"com.apple.keylayout.German\n": "de", "com.apple.keylayout.SwissGerman": "ch", "com.apple.keylayout.SwissFrench": "ch", "com.apple.keylayout.US": "en", "com.apple.keylayout.USInternational-PC": "en", "com.apple.keylayout.ABC": "en", "com.apple.keylayout.ABC-QWERTZ": "de", "com.apple.keylayout.ABC-AZERTY": "fr", "com.apple.keylayout.British": "en", "com.apple.keylayout.French": "fr", "com.apple.keylayout.Brazilian-ABNT2": "br", "com.apple.keylayout.Russian": "-", "": "-"} {
		if k := kuerzelMac(s); k != soll {
			t.Errorf("%q: %s", s, k)
		}
	}
	if z := systemZeile(); !regexp.MustCompile(`^SYSTEM\t(pc|mac)\t([a-z]{2}|-)$`).MatchString(z) {
		t.Errorf("%q", z)
	}
	t.Log(systemZeile())
}

// Laeuft auf jedem System gegen die echte Hardware: Es muss etwas Sinnvolles herauskommen.
func TestMesseEcht(t *testing.T) {
	messe()
	for i := 0; i < 40_000_000; i++ { // etwas Arbeit fuer die CPU
		if i%7 == 8 {
			t.Fatal()
		}
	}
	time.Sleep(1200 * time.Millisecond)
	w := messe()
	t.Logf("%+v", w)
	t.Logf("%q", w.zeile())
	if w.cpu < 0 || w.gesamt < 1<<29 || w.speicher <= 0 || w.speicher > w.gesamt {
		t.Errorf("CPU oder Arbeitsspeicher fehlt: %+v", w)
	}
	if len(w.zeile()) > 120 {
		t.Error("zu lang")
	}
	f, err := aktiv()
	t.Logf("Fenster %+v %v", f, err)
	t.Logf("Anschluesse %v", ports())
	r, bekannt := untaetig()
	t.Log("untaetig", r, bekannt)
}
