package main

import (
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

// Temperatur der CPU und Karten von AMD und Intel gibt Windows nicht einfach heraus.
func messe() werte {
	w := unbekannt
	if prog, err := exec.LookPath("nvidia-smi.exe"); err == nil {
		if n, gut := nvidia(prog); gut {
			w = n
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
