package main

import (
	"fmt"
	"os/exec"
	"syscall"
	"unsafe"

	"golang.org/x/sys/windows"
)

var (
	kernel32             = windows.NewLazySystemDLL("kernel32.dll")
	getSystemTimes       = kernel32.NewProc("GetSystemTimes")
	globalMemoryStatusEx = kernel32.NewProc("GlobalMemoryStatusEx")
)

var cpuStand cpuZaehler

func cpuProzent() int {
	var frei, kern, nutzer windows.Filetime
	if ok, _, _ := getSystemTimes.Call(uintptr(unsafe.Pointer(&frei)), uintptr(unsafe.Pointer(&kern)), uintptr(unsafe.Pointer(&nutzer))); ok == 0 {
		return -1
	}
	z := func(f windows.Filetime) uint64 { return uint64(f.HighDateTime)<<32 | uint64(f.LowDateTime) }
	alle := z(kern) + z(nutzer) // Kernzeit enthaelt die Leerlaufzeit
	return cpuStand.prozent(alle-z(frei), alle)
}

// ---------- Grafikkarte ----------
// Auslastung und belegter Speicher kommen aus den Leistungszaehlern (ab Windows 10 1709),
// Temperatur und Groesse aus derselben Schnittstelle, die auch der Task-Manager benutzt.
// So geht es mit jeder Karte und ohne Administratorrechte.

var (
	gdi32            = windows.NewLazySystemDLL("gdi32.dll")
	enumAdapters     = gdi32.NewProc("D3DKMTEnumAdapters2")
	queryAdapterInfo = gdi32.NewProc("D3DKMTQueryAdapterInfo")
	closeAdapter     = gdi32.NewProc("D3DKMTCloseAdapter")
	pdh              = windows.NewLazySystemDLL("pdh.dll")
	pdhOpen          = pdh.NewProc("PdhOpenQueryW")
	pdhAdd           = pdh.NewProc("PdhAddEnglishCounterW")
	pdhCollect       = pdh.NewProc("PdhCollectQueryData")
	pdhArray         = pdh.NewProc("PdhGetFormattedCounterArrayW")
)

type karte struct {
	groesse int64
	grad    int
}

func karten() map[string]karte {
	alle := map[string]karte{}
	if enumAdapters.Find() != nil || queryAdapterInfo.Find() != nil || closeAdapter.Find() != nil {
		return alle
	}
	type adapter struct {
		griff         uint32
		tief          uint32
		hoch          int32
		quellen, prae uint32
	}
	liste := make([]adapter, 34)
	frage := struct {
		anzahl uint32
		wo     *adapter
	}{uint32(len(liste)), &liste[0]}
	if r, _, _ := enumAdapters.Call(uintptr(unsafe.Pointer(&frage))); int32(r) < 0 || int(frage.anzahl) > len(liste) {
		return alle
	}
	for _, a := range liste[:frage.anzahl] {
		hole := func(art uint32, wohin unsafe.Pointer, laenge uintptr) bool {
			f := struct {
				griff, art uint32
				wohin      unsafe.Pointer
				laenge     uint32
			}{a.griff, art, wohin, uint32(laenge)}
			r, _, _ := queryAdapterInfo.Call(uintptr(unsafe.Pointer(&f)))
			return int32(r) >= 0
		}
		k := karte{grad: -1}
		var g struct{ eigen, eigenSystem, geteilt uint64 }
		if hole(3, unsafe.Pointer(&g), unsafe.Sizeof(g)) { // KMTQAITYPE_GETSEGMENTSIZE
			k.groesse = int64(g.eigen)
		}
		var p struct {
			nummer                    uint32
			takt, max, maxOC, sp, bus uint64
			luefter, leistung, grad   uint32 // Zehntelgrad
			an                        uint8
		}
		if hole(62, unsafe.Pointer(&p), unsafe.Sizeof(p)) && p.grad > 0 && p.grad < 1500 { // KMTQAITYPE_ADAPTERPERFDATA
			k.grad = int(p.grad+5) / 10
		}
		alle[fmt.Sprintf("0x%08x_0x%08x", uint32(a.hoch), a.tief)] = k
		closeAdapter.Call(uintptr(unsafe.Pointer(&a.griff)))
	}
	return alle
}

type pdhAbfrage struct {
	offen        bool
	abfrage      uintptr
	last, belegt uintptr
}

var gpuZaehler pdhAbfrage

func (q *pdhAbfrage) oeffne() bool {
	if q.offen {
		return q.last != 0
	}
	q.offen = true
	if pdh.Load() != nil || pdhAdd.Find() != nil || pdhArray.Find() != nil {
		return false
	}
	if r, _, _ := pdhOpen.Call(0, 0, uintptr(unsafe.Pointer(&q.abfrage))); r != 0 {
		return false
	}
	dazu := func(pfad string, wohin *uintptr) {
		p, _ := windows.UTF16PtrFromString(pfad)
		if r, _, _ := pdhAdd.Call(q.abfrage, uintptr(unsafe.Pointer(p)), 0, uintptr(unsafe.Pointer(wohin))); r != 0 {
			*wohin = 0
		}
	}
	dazu(`\GPU Engine(*)\Utilization Percentage`, &q.last)
	dazu(`\GPU Adapter Memory(*)\Dedicated Usage`, &q.belegt)
	return q.last != 0
}

func (q *pdhAbfrage) lies(zaehler uintptr) (alle []zaehlwert) {
	const alsKommazahl, zuKlein = 0x200, 0x800007D2
	type eintrag struct {
		name   *uint16
		status uint32
		wert   float64
	}
	var laenge, anzahl uint32
	if zaehler == 0 {
		return nil
	}
	if r, _, _ := pdhArray.Call(zaehler, alsKommazahl, uintptr(unsafe.Pointer(&laenge)), uintptr(unsafe.Pointer(&anzahl)), 0); uint32(r) != zuKlein || laenge == 0 {
		return nil
	}
	puffer := make([]uint64, laenge/8+1) // richtig ausgerichtet, die Namen stehen hinter der Liste
	if r, _, _ := pdhArray.Call(zaehler, alsKommazahl, uintptr(unsafe.Pointer(&laenge)), uintptr(unsafe.Pointer(&anzahl)), uintptr(unsafe.Pointer(&puffer[0]))); r != 0 || uintptr(anzahl)*unsafe.Sizeof(eintrag{}) > uintptr(len(puffer)*8) {
		return nil
	}
	for _, e := range unsafe.Slice((*eintrag)(unsafe.Pointer(&puffer[0])), anzahl) {
		if e.status <= 1 && e.name != nil { // gueltig oder neu
			alle = append(alle, zaehlwert{windows.UTF16PtrToString(e.name), e.wert})
		}
	}
	return alle
}

func grafik() werte {
	w := unbekannt
	k := karten()
	var last map[string]int
	belegt := map[string]int64{}
	if gpuZaehler.oeffne() {
		if r, _, _ := pdhCollect.Call(gpuZaehler.abfrage); r == 0 {
			last = gpuLast(gpuZaehler.lies(gpuZaehler.last))
			for _, z := range gpuZaehler.lies(gpuZaehler.belegt) {
				belegt[karteAus(z.name)] += int64(z.wert)
			}
		}
	}
	// Bei mehreren Karten zaehlt die mit dem groessten eigenen Speicher
	beste := ""
	for n, v := range k {
		if beste == "" || v.groesse > k[beste].groesse || v.groesse == k[beste].groesse && last[n] > last[beste] {
			beste = n
		}
	}
	if beste == "" {
		for n := range last {
			if beste == "" || last[n] > last[beste] {
				beste = n
			}
		}
	}
	if beste == "" {
		return w
	}
	if last != nil {
		w.gpu = last[beste]
	}
	if v, ok := k[beste]; ok {
		w.gpuGrad = v.grad
		if v.groesse >= 1<<30 { // Grafik im Prozessor benutzt den normalen Arbeitsspeicher
			w.vram, w.vramGesamt = belegt[beste], v.groesse
		}
	}
	return w
}

// Die Temperatur der CPU gibt Windows ohne Administratorrechte nicht heraus.
func messe() werte {
	w := grafik()
	if w.gpu < 0 || w.gpuGrad < 0 { // aeltere Treiber von NVIDIA
		if prog, err := exec.LookPath("nvidia-smi.exe"); err == nil {
			if n, gut := nvidia(prog); gut {
				w = n
			}
		}
	}
	w.cpu = cpuProzent()
	m := struct {
		laenge, last                uint32
		gesamt, frei, a, b, c, d, e uint64
	}{}
	m.laenge = uint32(unsafe.Sizeof(m))
	if ok, _, _ := globalMemoryStatusEx.Call(uintptr(unsafe.Pointer(&m))); ok != 0 {
		w.gesamt, w.speicher = int64(m.gesamt), int64(m.gesamt-m.frei)
	}
	return w
}

func verstecke(c *exec.Cmd) {
	c.SysProcAttr = &syscall.SysProcAttr{HideWindow: true, CreationFlags: windows.CREATE_NO_WINDOW}
}
