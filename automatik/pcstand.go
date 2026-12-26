package main

import (
	"fmt"
	"os/exec"
	"regexp"
	"strconv"
	"strings"
	"time"
)

// Die PC-Anzeige: Auslastung und Temperatur von CPU und Grafikkarte, belegter Speicher.

// werte fuellt jedes System so weit, wie es Auskunft gibt. -1 = unbekannt, Speicher in Byte.
type werte struct {
	cpu, cpuGrad     int
	gpu, gpuGrad     int
	vram, vramGesamt int64
	speicher, gesamt int64
}

var unbekannt = werte{cpu: -1, cpuGrad: -1, gpu: -1, gpuGrad: -1}

// cpuZaehler rechnet aus zwei Staenden (beschaeftigt, gesamt) die Auslastung dazwischen aus.
type cpuZaehler struct{ fleissig, gesamt uint64 }

func (z *cpuZaehler) prozent(fleissig, gesamt uint64) int {
	df, dg := fleissig-z.fleissig, gesamt-z.gesamt
	erst := z.gesamt == 0
	if gesamt < z.gesamt || fleissig < z.fleissig {
		erst = true
	}
	if !erst && dg == 0 {
		return -1
	}
	z.fleissig, z.gesamt = fleissig, gesamt
	if erst {
		return -1
	}
	return begrenzt(int((df*100 + dg/2) / dg))
}

func begrenzt(v int) int { return max(0, min(100, v)) }

func anteil(teil, ganz int64) int {
	if ganz <= 0 {
		return -1
	}
	return begrenzt(int((teil*100 + ganz/2) / ganz))
}

// stufe: 0 ruhig, 1 viel zu tun, 2 am Anschlag oder heiss
func stufe(prozent, viel, voll, grad int) int {
	switch {
	case voll > 0 && prozent >= voll || grad >= 90:
		return 2
	case prozent >= viel || grad >= 80:
		return 1
	}
	return 0
}

func (w werte) zeile() string {
	ram := anteil(w.speicher, w.gesamt)
	// Eine voll arbeitende Grafikkarte ist beim Spielen und Rendern normal, darum nie rot
	stufen := fmt.Sprintf("%d%d%d", stufe(w.cpu, 75, 95, w.cpuGrad), stufe(w.gpu, 90, 0, w.gpuGrad), stufe(ram, 80, 92, -1))
	return fmt.Sprintf("PC\t%d\t%d\t%d\t%s\t%s\t%s\t%s", w.cpu, w.gpu, ram, stufen, gradText(w.cpuGrad),
		verbinde(gradText(w.gpuGrad), speicherText(w.vram, w.vramGesamt), w.gpu < 0), speicherText(w.speicher, w.gesamt))
}

func gradText(g int) string {
	if g < 0 {
		return ""
	}
	return fmt.Sprintf("%d Grad", g)
}

func verbinde(a, b string, fehlt bool) string {
	switch {
	case a != "" && b != "":
		return a + ", " + b
	case a+b != "":
		return a + b
	case fehlt:
		return "unbekannt"
	}
	return ""
}

func speicherText(teil, ganz int64) string {
	if ganz <= 0 {
		return ""
	}
	return fmt.Sprintf("%s von %d GB", strings.Replace(fmt.Sprintf("%.1f", float64(teil)/(1<<30)), ".", ",", 1), rund(ganz))
}

// rund nennt die Groesse, die auf der Packung steht: Ein Teil von 32 GB ist immer schon vergeben.
func rund(b int64) int {
	g := float64(b) / (1 << 30)
	for _, n := range []int{1, 2, 3, 4, 6, 8, 10, 11, 12, 16, 20, 24, 32, 36, 40, 48, 64, 80, 96, 128, 192, 256, 384, 512, 768, 1024} {
		if g <= float64(n)*1.005 && g >= float64(n)*0.92 {
			return n
		}
	}
	return int(g + 0.5)
}

// nvidia fragt das Programm, das mit dem NVIDIA-Treiber kommt.
func nvidia(prog string) (w werte, ok bool) {
	c := exec.Command(prog, "--query-gpu=utilization.gpu,temperature.gpu,memory.used,memory.total", "--format=csv,noheader,nounits")
	verstecke(c)
	fertig := time.AfterFunc(2*time.Second, func() {
		if c.Process != nil {
			c.Process.Kill()
		}
	})
	defer fertig.Stop()
	aus, err := c.Output()
	if err != nil {
		return unbekannt, false
	}
	return liesNvidia(string(aus))
}

func liesNvidia(aus string) (w werte, ok bool) {
	w = unbekannt
	for _, zeile := range strings.Split(aus, "\n") { // bei mehreren Karten die groesste
		f := strings.Split(zeile, ",")
		if len(f) != 4 {
			continue
		}
		zahl := func(i int) int {
			if v, err := strconv.Atoi(strings.TrimSpace(f[i])); err == nil {
				return v
			}
			return -1
		}
		if g := int64(zahl(3)) << 20; !ok || g > w.vramGesamt {
			w.gpu, w.gpuGrad, w.vram, w.vramGesamt, ok = zahl(0), zahl(1), int64(zahl(2))<<20, g, true
			if w.gpu > 100 {
				w.gpu = 100
			}
		}
	}
	return w, ok
}

// ---------- Windows: Zaehler der Grafikkarten ----------

type zaehlwert struct {
	name string
	wert float64
}

// karteAus holt die Kennung "0x00000000_0x0000c8e4" aus Namen wie
// "pid_1234_luid_0x00000000_0x0000C8E4_phys_0_eng_3_engtype_3D".
func karteAus(name string) string {
	name = strings.ToLower(name)
	i := strings.Index(name, "luid_")
	if i < 0 {
		return ""
	}
	f := strings.SplitN(name[i+5:], "_", 3)
	if len(f) < 2 {
		return ""
	}
	return f[0] + "_" + f[1]
}

// gpuLast rechnet wie der Task-Manager: Je Einheit der Karte alle Programme zusammen, dann zaehlt
// die Einheit, die am meisten zu tun hat.
func gpuLast(alle []zaehlwert) map[string]int {
	einheit := map[string]float64{}
	for _, z := range alle {
		if i := strings.Index(z.name, "luid_"); i >= 0 {
			einheit[strings.ToLower(z.name[i:])] += z.wert
		}
	}
	karten := map[string]int{}
	for n, v := range einheit {
		k := karteAus(n)
		karten[k] = max(karten[k], begrenzt(int(v+0.5)))
	}
	return karten
}

// ---------- Ausgaben der Mac-Programme ps, ioreg und vm_stat ----------

func macCpu(ps string, kerne int) int {
	summe := 0.0
	for _, f := range strings.Fields(ps) {
		v, _ := strconv.ParseFloat(strings.Replace(f, ",", ".", 1), 64)
		summe += v
	}
	return begrenzt(int(summe/float64(kerne) + 0.5))
}

var macGpuRe = regexp.MustCompile(`"Device Utilization %"=(\d+)`)

func macGpu(ioreg string) int {
	bester := -1
	for _, m := range macGpuRe.FindAllStringSubmatch(ioreg, -1) {
		if v, err := strconv.Atoi(m[1]); err == nil {
			bester = max(bester, begrenzt(v))
		}
	}
	return bester
}

var macSeiteRe = regexp.MustCompile(`page size of (\d+) bytes`)

func macSpeicher(vmstat string) int64 {
	m := macSeiteRe.FindStringSubmatch(vmstat)
	if m == nil {
		return 0
	}
	seite, _ := strconv.ParseInt(m[1], 10, 64)
	var n int64
	for _, z := range strings.Split(vmstat, "\n") {
		name, wert, _ := strings.Cut(z, ":")
		switch name {
		case "Pages active", "Pages wired down", "Pages occupied by compressor":
			v, _ := strconv.ParseInt(strings.Trim(wert, " ."), 10, 64)
			n += v
		}
	}
	return n * seite
}
