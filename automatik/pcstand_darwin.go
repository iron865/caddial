package main

import (
	"os/exec"
	"runtime"
	"strconv"
	"strings"
)

// Temperaturen gibt macOS ohne Administratorrechte nicht heraus.
func messe() werte {
	w := unbekannt
	lies := func(prog string, args ...string) string {
		b, _ := exec.Command(prog, args...).Output()
		return string(b)
	}
	w.cpu = cpuProzent()
	if s := lies("/usr/sbin/ioreg", "-r", "-d", "1", "-w", "0", "-c", "IOAccelerator"); s != "" {
		w.gpu = macGpu(s)
	}
	w.gesamt, _ = strconv.ParseInt(strings.TrimSpace(lies("/usr/sbin/sysctl", "-n", "hw.memsize")), 10, 64)
	w.speicher = macSpeicher(lies("/usr/bin/vm_stat"))
	return w
}

func cpuProzent() int {
	b, err := exec.Command("/bin/ps", "-A", "-o", "%cpu=").Output()
	if err != nil {
		return -1
	}
	return macCpu(string(b), runtime.NumCPU())
}

func verstecke(*exec.Cmd) {}
