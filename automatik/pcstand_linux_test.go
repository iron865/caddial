package main

import (
	"os"
	"path/filepath"
	"testing"
	"time"
)

func TestMesseLinux(t *testing.T) {
	wurzel = t.TempDir()
	defer func() { wurzel = "" }()
	t.Setenv("PATH", wurzel) // kein nvidia-smi
	s := func(pfad, inhalt string) {
		p := filepath.Join(wurzel, pfad)
		os.MkdirAll(filepath.Dir(p), 0o755)
		os.WriteFile(p, []byte(inhalt), 0o755)
	}
	cpuStand = cpuZaehler{}
	if w := messe(); w != unbekannt {
		t.Error("nichts da:", w)
	}
	s("proc/stat", "cpu  100 0 50 800 50 0 0 0 0 0\ncpu0 1 1 1 1\n")
	s("proc/meminfo", "MemTotal:       32772416 kB\nMemFree:  1 kB\nMemAvailable:   23584620 kB\n")
	s("sys/class/hwmon/hwmon0/name", "nvme\n")
	s("sys/class/hwmon/hwmon0/temp1_input", "41850\n")
	s("sys/class/hwmon/hwmon1/name", "k10temp\n")
	s("sys/class/hwmon/hwmon1/temp1_input", "42875\n")
	k := "sys/class/drm/card1/device/"
	s(k+"gpu_busy_percent", "41\n")
	s(k+"mem_info_vram_total", "17163091968\n")
	s(k+"mem_info_vram_used", "1812824064\n")
	s(k+"hwmon/hwmon3/temp1_input", "50000\n")
	s("sys/class/drm/card0/device/gpu_busy_percent", "99\n") // kleine Karte im Prozessor
	s("sys/class/drm/card0/device/mem_info_vram_total", "536870912\n")
	s("sys/class/drm/card2/device/gpu_busy_percent", "98\n")
	s("sys/class/drm/card2/device/mem_info_vram_total", "536870912\n")
	if w := messe(); w.cpu != -1 || w.gpu != 41 {
		t.Error("erster Stand:", w)
	}
	s("proc/stat", "cpu  130 0 60 850 60 0 0 0 7 7\n")
	if z := messe().zeile(); z != "PC\t40\t41\t28\t000\t43 Grad\t50 Grad, 1,7 von 16 GB\t8,8 von 32 GB" {
		t.Errorf("%q", z)
	}
	// Intel: 300 von 1000 ms geschlafen = 70 % Arbeit
	i := "sys/class/drm/card3/gt/gt0/rc6_residency_ms"
	intelRuhe = map[string]ruhestand{}
	t0 := time.Now()
	s(i, "5000\n")
	s("sys/class/drm/card3/gt/gt1/rc6_residency_ms", "100\n")
	if w, ok := intel(t0); !ok || w.gpu != -1 {
		t.Error("Intel, erster Stand:", w, ok)
	}
	s(i, "5300\n")
	s("sys/class/drm/card3/gt/gt1/rc6_residency_ms", "1100\n")
	if w, _ := intel(t0.Add(time.Second)); w.gpu != 70 {
		t.Error("Intel:", w)
	}
	// Temperatur ohne passenden Sensor
	os.RemoveAll(filepath.Join(wurzel, "sys/class/hwmon/hwmon1"))
	s("sys/class/thermal/thermal_zone0/type", "acpitz\n")
	s("sys/class/thermal/thermal_zone0/temp", "27800\n")
	s("sys/class/thermal/thermal_zone1/type", "x86_pkg_temp\n")
	s("sys/class/thermal/thermal_zone1/temp", "61000\n")
	if g := cpuGrad(); g != 61 {
		t.Error("Thermal Zone:", g)
	}
	// NVIDIA neben der kleinen AMD-Einheit im Prozessor
	os.RemoveAll(filepath.Join(wurzel, "sys/class/drm/card1"))
	s("nvidia-smi", "#!/bin/sh\necho '12, 45, 1024, 8192'\n")
	if w := messe(); w.gpu != 12 || w.gpuGrad != 45 {
		t.Error("nvidia:", w)
	}
	s("nvidia-smi", "#!/bin/sh\nexit 9\n")
	if w := messe(); w.gpu < 98 {
		t.Error("nvidia-smi scheitert:", w)
	}
}
