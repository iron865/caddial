package main

import (
	"strings"
	"testing"
)

func TestZeile(t *testing.T) {
	const gb = 1 << 30
	for _, f := range []struct {
		w    werte
		soll string
	}{
		{werte{23, 43, 41, 50, 17 * gb / 10, 16 * gb * 999 / 1000, 88 * gb / 10, 32772416 << 10}, "PC;23;41;28;000;43 Grad;50 Grad, 1,7 von 16 GB;8,8 von 32 GB"},
		{werte{100, 91, 99, 83, 15 * gb, 16 * gb, 30 * gb, 31 * gb}, "PC;100;99;97;212;91 Grad;83 Grad, 15,0 von 16 GB;30,0 von 32 GB"},
		{unbekannt, "PC;-1;-1;-1;000;;unbekannt;"},
		{werte{cpu: 80, cpuGrad: -1, gpu: 7, gpuGrad: -1, speicher: 7 * gb, gesamt: 78 * gb / 10}, "PC;80;7;90;101;;;7,0 von 8 GB"},
		{werte{cpu: 1, cpuGrad: 30, gpu: -1, gpuGrad: 55}, "PC;1;-1;-1;000;30 Grad;55 Grad;"},
	} {
		z := f.w.zeile()
		if ist := strings.ReplaceAll(z, "\t", ";"); ist != f.soll {
			t.Errorf("\nist  %s\nsoll %s", ist, f.soll)
		}
		if len(z) > 120 || strings.Count(z, "\t") != 7 {
			t.Error(len(z), z)
		}
	}
}

func TestCpuZaehler(t *testing.T) {
	var z cpuZaehler
	for i, f := range []struct {
		a, b uint64
		soll int
	}{{100, 1000, -1}, {125, 1100, 25}, {125, 1100, -1}, {225, 1200, 100}, {225, 1300, 0}, {10, 50, -1}, {15, 60, 50}} {
		if ist := z.prozent(f.a, f.b); ist != f.soll {
			t.Errorf("%d: %d statt %d", i, ist, f.soll)
		}
	}
}

func TestNvidia(t *testing.T) {
	w, ok := liesNvidia("3, 41, 512, 4096\n87, 66, 9011, 12282\n")
	if !ok || w.gpu != 87 || w.gpuGrad != 66 || speicherText(w.vram, w.vramGesamt) != "8,8 von 12 GB" {
		t.Error(w, ok)
	}
	if w, ok = liesNvidia("[N/A], 50, 1, 8192\n"); !ok || w.gpu != -1 || w.gpuGrad != 50 {
		t.Error(w, ok)
	}
	if _, ok = liesNvidia("NVIDIA-SMI has failed because it couldn't communicate\n"); ok {
		t.Error("Fehlertext")
	}
}

func TestMac(t *testing.T) {
	if v := macCpu(" 12.5\n  0,5\n187.0\n", 8); v != 25 {
		t.Error("CPU", v)
	}
	if v := macGpu(`"PerformanceStatistics" = {"In use system memory"=1,"Device Utilization %"=37,"Tiler Utilization %"=90}`); v != 37 {
		t.Error("GPU", v)
	}
	if macGpu("") != -1 || macSpeicher("") != 0 {
		t.Error("leer")
	}
	s := "Mach Virtual Memory Statistics: (page size of 16384 bytes)\nPages free:                 10000.\nPages active:              200000.\nPages inactive:            190000.\nPages wired down:          100000.\nPages occupied by compressor: 50000.\n"
	if v := macSpeicher(s); v != 350000*16384 {
		t.Error("RAM", v)
	}
}

func TestGpuLast(t *testing.T) {
	a, b := "0x00000000_0x0000c8e4", "0x00000000_0x00001234"
	k := gpuLast([]zaehlwert{
		{"pid_1_luid_0x00000000_0x0000C8E4_phys_0_eng_0_engtype_3D", 30.4},
		{"pid_2_luid_0x00000000_0x0000C8E4_phys_0_eng_0_engtype_3D", 12},
		{"pid_1_luid_0x00000000_0x0000C8E4_phys_0_eng_3_engtype_VideoDecode", 40},
		{"pid_1_luid_0x00000000_0x00001234_phys_0_eng_0_engtype_3D", 5},
		{"pid_9_luid_0x00000000_0x00001234_phys_0_eng_0_engtype_3D", 99},
		{"_Total", 500},
	})
	if len(k) != 2 || k[a] != 42 || k[b] != 100 {
		t.Error(k)
	}
	if karteAus("luid_0x00000000_0x0000C8E4_phys_0") != a || karteAus("x") != "" || karteAus("luid_1") != "" {
		t.Error("Kennung")
	}
}
