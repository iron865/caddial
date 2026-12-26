package main

import (
	"os"
	"testing"
	"time"
	"unsafe"

	"golang.org/x/sys/windows"
)

// Auf Rechnern ohne Grafikkarte gibt es keine GPU-Zaehler. Darum wird das Auslesen der
// Listen mit den Zaehlern der Prozessorkerne geprueft, der Weg ist derselbe.
func TestLeistungszaehler(t *testing.T) {
	var q pdhAbfrage
	t.Log("GPU-Zaehler:", q.oeffne())
	var z uintptr
	p, _ := windows.UTF16PtrFromString(`\Processor(*)\% Processor Time`)
	if r, _, _ := pdhAdd.Call(q.abfrage, uintptr(unsafe.Pointer(p)), 0, uintptr(unsafe.Pointer(&z))); r != 0 {
		if os.Getenv("WINEPREFIX") != "" {
			t.Skipf("Wine kennt den Zaehler nicht: %#x", r)
		}
		t.Fatalf("Zaehler: %#x", r)
	}
	pdhCollect.Call(q.abfrage)
	time.Sleep(time.Second)
	pdhCollect.Call(q.abfrage)
	alle := q.lies(z)
	t.Log(alle)
	gesamt := false
	for _, w := range alle {
		gesamt = gesamt || w.name == "_Total"
		if w.wert < 0 || w.wert > 101 {
			t.Error(w)
		}
	}
	if !gesamt || len(alle) < 2 {
		if os.Getenv("WINEPREFIX") != "" {
			t.Skip("Wine liefert keine Listen")
		}
		t.Error("Liste unvollstaendig")
	}
	t.Logf("Karten %+v, Auslastung %v, belegt %v", karten(), gpuLast(q.lies(q.last)), q.lies(q.belegt))
}
