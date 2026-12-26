package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"time"
)

var wurzel = "" // nur fuer die Tests

func liesZahl(pfad string) (int64, bool) {
	b, err := os.ReadFile(pfad)
	if err != nil {
		return 0, false
	}
	v, err := strconv.ParseInt(strings.TrimSpace(string(b)), 10, 64)
	return v, err == nil
}

var cpuStand cpuZaehler

func cpuProzent() int {
	b, err := os.ReadFile(wurzel + "/proc/stat")
	if err != nil {
		return -1
	}
	f := strings.Fields(strings.SplitN(string(b), "\n", 2)[0])
	if len(f) < 6 || f[0] != "cpu" {
		return -1
	}
	var frei, alle uint64
	for i, s := range f[1:min(len(f), 9)] { // guest steckt schon in user
		v, _ := strconv.ParseUint(s, 10, 64)
		alle += v
		if i == 3 || i == 4 { // idle, iowait
			frei += v
		}
	}
	return cpuStand.prozent(alle-frei, alle)
}

func cpuGrad() int {
	namen, _ := filepath.Glob(wurzel + "/sys/class/hwmon/hwmon*/name")
	for _, n := range namen {
		b, _ := os.ReadFile(n)
		switch strings.TrimSpace(string(b)) {
		case "k10temp", "zenpower", "k8temp", "coretemp", "cpu_thermal":
			if v, ok := liesZahl(filepath.Join(filepath.Dir(n), "temp1_input")); ok && v > 0 {
				return int((v + 500) / 1000)
			}
		}
	}
	// Andere Rechner melden sie als "Thermal Zone"
	zonen, _ := filepath.Glob(wurzel + "/sys/class/thermal/thermal_zone*/type")
	for _, z := range zonen {
		b, _ := os.ReadFile(z)
		n := strings.ToLower(strings.TrimSpace(string(b)))
		if n == "x86_pkg_temp" || n == "tcpu" || strings.HasPrefix(n, "cpu") || strings.HasPrefix(n, "soc") {
			if v, ok := liesZahl(filepath.Join(filepath.Dir(z), "temp")); ok && v > 0 {
				return int((v + 500) / 1000)
			}
		}
	}
	return -1
}

// intel: Die Treiber i915 und xe sagen nur, wie lange die Grafikeinheit geschlafen hat.
// Der Rest der Zeit ist Arbeit.
type ruhestand struct {
	ms int64
	um time.Time
}

var intelRuhe = map[string]ruhestand{}

func intel(jetzt time.Time) (w werte, ok bool) {
	w = unbekannt
	for _, muster := range []string{"card*/gt/gt*/rc6_residency_ms", "card*/device/tile*/gt*/gtidle/idle_residency_ms", "card*/power/rc6_residency_ms"} {
		dateien, _ := filepath.Glob(wurzel + "/sys/class/drm/" + muster)
		for _, d := range dateien {
			ms, gut := liesZahl(d)
			if !gut {
				continue
			}
			ok = true
			alt, da := intelRuhe[d]
			dt := jetzt.Sub(alt.um).Milliseconds()
			if da && dt < 200 {
				continue
			}
			intelRuhe[d] = ruhestand{ms, jetzt}
			if da && dt < 10000 && ms >= alt.ms {
				w.gpu = max(w.gpu, begrenzt(int(100-(ms-alt.ms)*100/dt)))
			}
			karte := d[:strings.Index(d, "/card")+5]
			karte += strings.SplitN(d[len(karte):], "/", 2)[0]
			if t, _ := filepath.Glob(filepath.Join(karte, "device", "hwmon", "hwmon*", "temp*_input")); len(t) > 0 {
				if v, gut := liesZahl(t[0]); gut && v > 0 {
					w.gpuGrad = int((v + 500) / 1000)
				}
			}
		}
		if ok {
			break
		}
	}
	return w, ok
}

// amd liest die Werte, die der Treiber amdgpu bereitstellt. Bei mehreren Karten zaehlt
// die mit dem groessten Speicher, sonst waere es oft die kleine im Prozessor.
func amd() (w werte, ok bool) {
	w = unbekannt
	karten, _ := filepath.Glob(wurzel + "/sys/class/drm/card*/device/gpu_busy_percent")
	for _, k := range karten {
		d := filepath.Dir(k)
		p, gut := liesZahl(k)
		if !gut {
			continue
		}
		g, _ := liesZahl(filepath.Join(d, "mem_info_vram_total"))
		if ok && g <= w.vramGesamt {
			continue
		}
		w, ok = unbekannt, true
		w.gpu, w.vramGesamt = begrenzt(int(p)), g
		w.vram, _ = liesZahl(filepath.Join(d, "mem_info_vram_used"))
		if t, _ := filepath.Glob(filepath.Join(d, "hwmon", "hwmon*", "temp1_input")); len(t) > 0 {
			if v, gut := liesZahl(t[0]); gut && v > 0 {
				w.gpuGrad = int((v + 500) / 1000)
			}
		}
	}
	return w, ok
}

func messe() werte {
	w, ok := amd()
	if !ok || w.vramGesamt < 4<<30 { // keine AMD-Karte oder nur die kleine im Prozessor
		if prog, err := exec.LookPath("nvidia-smi"); err == nil {
			if n, gut := nvidia(prog); gut {
				w, ok = n, true
			}
		}
	}
	if !ok {
		w, _ = intel(time.Now())
	}
	w.cpu, w.cpuGrad = cpuProzent(), cpuGrad()
	if b, err := os.ReadFile(wurzel + "/proc/meminfo"); err == nil {
		var frei int64
		for _, z := range strings.Split(string(b), "\n") {
			f := strings.Fields(z)
			if len(f) < 2 {
				continue
			}
			v, _ := strconv.ParseInt(f[1], 10, 64)
			switch f[0] {
			case "MemTotal:":
				w.gesamt = v << 10
			case "MemAvailable:":
				frei = v << 10
			}
		}
		w.speicher = w.gesamt - frei
	}
	return w
}

func verstecke(*exec.Cmd) {}
