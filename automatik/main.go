// caddial-auto meldet dem CadDial, welches Programm gerade vorne ist und was Claude Code macht.
// Ohne Angabe: einrichten. Sonst: tasten | projekte [leeren] | pc | run | test | uninstall. "claude" ruft nur Claude Code auf.
package main

import (
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"time"
)

const version = "1.10.0"

func main() {
	befehl := "install"
	if len(os.Args) > 1 {
		befehl = os.Args[1]
	} else if os.Getenv("CLAUDE_PROJECT_DIR") != "" && os.Getenv("CLAUDECODE") == "" {
		befehl = "claude" // altes Claude Code laesst "args" weg: dann keinesfalls neu einrichten
	}
	switch befehl {
	case "claude":
		claudeEreignis(os.Stdin, claudeOrdner(), time.Now())
	case "install":
		text, err := einrichten()
		if err != nil {
			melde("Einrichten fehlgeschlagen: "+err.Error(), true)
			os.Exit(1)
		}
		switch err := claudeEintragen(programmpfad()); {
		case err == nil:
			text += "\n\nClaude-Anzeige: eingerichtet. Starte Claude Code einmal neu, dann tippe dreimal auf die Mitte des Displays."
		case errors.Is(err, errKeinClaude):
			text += "\n\nClaude-Anzeige: uebersprungen, Claude Code ist auf diesem Computer nicht eingerichtet."
		default:
			text += "\n\nClaude-Anzeige: nicht eingerichtet. " + err.Error()
		}
		melde(text, false)
	case "uninstall":
		if err := claudeEintragen(""); err != nil && !errors.Is(err, errKeinClaude) {
			melde("Entfernen fehlgeschlagen: "+err.Error(), true)
			os.Exit(1)
		}
		if err := entfernen(); err != nil {
			melde("Entfernen fehlgeschlagen: "+err.Error(), true)
			os.Exit(1)
		}
		melde("Die Automatik ist entfernt.", false)
	case "run":
		beendeLaufende() // z. B. ein Rest aus der vorigen Anmeldung
		if !sperre() {
			return
		}
		laufen()
	case "tasten":
		if err := tastenEditor(); err != nil {
			melde(err.Error(), true)
			os.Exit(1)
		}
	case "projekte":
		if err := zeigeProjekte(len(os.Args) > 2 && os.Args[2] == "leeren"); err != nil {
			melde(err.Error(), true)
			os.Exit(1)
		}
	case "pc":
		messe()
		time.Sleep(time.Second)
		melde(messe().zeile(), false)
	case "test":
		testen()
	default:
		melde("caddial-auto "+version+"\nBefehle: install, uninstall, tasten, projekte, projekte leeren, pc, run, test", false)
	}
}

func laufen() {
	var port, letztes, gemeldet string
	var kannClaude, kannProjekte, kannPC, kannSystem, kannVorn, pcOffen bool
	var gemeldetUm, listeUm, geprueftUm, pcUm, systemUm, vornUm time.Time
	var system, vorn string
	var liste string
	projekte := ladeProjekte()
	stumm := map[string]bool{} // Geraete, die kein CadDial sind
	var naechsteSuche time.Time
	for ; ; time.Sleep(400 * time.Millisecond) {
		f, fehler := aktiv()
		if fehler == nil {
			projekte.merke(f, time.Now())
		}
		projekte.pflege(time.Now())
		if time.Now().After(naechsteSuche) {
			naechsteSuche = time.Now().Add(2 * time.Second)
			da := map[string]bool{}
			for _, p := range ports() {
				da[p] = true
			}
			for p := range stumm {
				if !da[p] {
					delete(stumm, p)
				}
			}
			if !da[port] {
				port = ""
			}
			for p := range da {
				if port != "" || stumm[p] {
					continue
				}
				switch antwort, err := sende(p, "?"); {
				case antwort != "":
					port, letztes, gemeldet, liste = p, "", "", ""
					kannClaude, kannProjekte = abFassung(antwort, 1, 4), abFassung(antwort, 1, 6)
					kannPC, pcOffen = abFassung(antwort, 1, 7), false
					kannSystem, system, systemUm = abFassung(antwort, 1, 8), "", time.Time{}
					kannVorn, vorn = abFassung(antwort, 1, 9), ""
					geprueftUm = time.Time{}
				case err == nil && !istFunk(p): // ueber Bluetooth schweigt es, solange ein Computer am Kabel haengt
					stumm[p] = true
				}
			}
		}
		if port == "" {
			continue
		}
		if kannClaude {
			// Nur bei einer Aenderung senden, waehrend der Arbeit aber mindestens alle 20 s:
			// Daran erkennt das Geraet, dass die Anzeige noch stimmt.
			zustand, sek, schritte, text := claudeStand(claudeOrdner(), time.Now())
			neu := fmt.Sprintf("%s\x00%d\x00%s", zustand, schritte, text)
			lebt := (arbeitet(zustand) || zustand == "Q") && time.Since(gemeldetUm) > 20*time.Second
			if neu != gemeldet || lebt {
				if antwort, _ := sende(port, fmt.Sprintf("CLAUDE %s %d %d %s", zustand, sek, schritte, text)); antwort == "" {
					port = ""
					continue
				}
				gemeldet, gemeldetUm = neu, time.Now()
			}
		}
		// Mac oder PC, und welche Tastatur: Danach richten sich die Tasten, die CadDial schickt
		if kannSystem && time.Since(systemUm) > 30*time.Second {
			systemUm = time.Now()
			if neu := systemZeile(); neu != system && sendeAlle(port, []string{neu}) == nil {
				system = neu
			}
		}
		// Ist die PC-Anzeige offen, bekommt sie jede Sekunde neue Werte. Sonst nur nachfragen.
		if kannPC && (pcOffen && time.Since(pcUm) > 900*time.Millisecond || time.Since(pcUm) > 1500*time.Millisecond) {
			pcUm = time.Now()
			zeile := "PC?"
			if pcOffen {
				zeile = messe().zeile()
			} else if runtime.GOOS != "darwin" {
				cpuProzent() // damit beim Oeffnen gleich ein Vergleichswert da ist
			}
			antwort, err := liesAntwort(port, zeile)
			if err != nil {
				port = ""
				continue
			}
			vorher := pcOffen
			if pcOffen = antwort == "OK\t1\n"; pcOffen && !vorher {
				pcUm = time.Time{} // gerade geoeffnet: beim naechsten Durchlauf gleich senden
			}
		}
		if kannProjekte && time.Since(geprueftUm) > 10*time.Second {
			geprueftUm = time.Now()
			projekte.lies()
			z := projekte.zeilen(time.Now())
			// Alle zwei Minuten auf jeden Fall, falls das Geraet neu gestartet ist
			if neu := strings.Join(z, "\n"); neu != liste || time.Since(listeUm) > 2*time.Minute {
				if sendeAlle(port, z) == nil {
					liste, listeUm = neu, time.Now()
				}
			}
		}
		if fehler == nil {
			if name := erkenne(f); name != letztes {
				if name != "" {
					if antwort, _ := sende(port, "APP "+name); antwort == "" {
						port = "" // naechste Suche prueft das Geraet neu
						continue
					}
				}
				letztes = name
			}
		}
		// Danach richtet sich, ob Drehring und Tasten gerade wirken duerfen
		if neu := wasVorneIst(f, fehler); kannVorn && (neu != vorn || time.Since(vornUm) > 10*time.Second) {
			if sendeAlle(port, []string{"VORN\t" + neu}) == nil {
				vorn, vornUm = neu, time.Now()
			}
		}
	}
}

// wasVorneIst liefert den Namen des Programms, "-" fuer ein anderes Fenster und "?", wenn es sich
// nicht feststellen laesst. Bei "?" sperrt das Geraet nichts.
func wasVorneIst(f Fenster, fehler error) string {
	if fehler != nil {
		return "?"
	}
	if name := erkenne(f); name != "" {
		return name
	}
	if runtime.GOOS == "darwin" && istBrowser(f.App) { // Titel sind dort nicht lesbar, es koennte Onshape sein
		return "?"
	}
	return "-"
}

// abFassung prueft die Antwort "CadDial 1.3.0 SolidCraft".
func abFassung(antwort string, haupt, neben int) bool {
	var h, n int
	if _, err := fmt.Sscanf(antwort, "CadDial %d.%d", &h, &n); err != nil {
		return false
	}
	return h > haupt || h == haupt && n >= neben
}

// sende oeffnet den Anschluss nur kurz, damit er zum Aufspielen frei bleibt.
// Leere Antwort ohne Fehler = kein CadDial. err = Anschluss gerade nicht benutzbar.
func sende(port, zeile string) (string, error) {
	s, err := oeffneLeitung(port)
	if err != nil {
		return "", err
	}
	defer s.Close()
	if _, err = s.Write([]byte(zeile + "\n")); err != nil {
		return "", err
	}
	s.SetReadTimeout(100 * time.Millisecond)
	antwort, puffer := "", make([]byte, 64)
	for ende := time.Now().Add(800 * time.Millisecond); time.Now().Before(ende); {
		n, err := s.Read(puffer)
		if err != nil {
			return "", err
		}
		antwort += string(puffer[:n])
		if len(antwort) >= 8 && antwort[:8] == "CadDial " && antwort[len(antwort)-1] == '\n' {
			return strings.TrimSpace(antwort), nil
		}
	}
	return "", nil
}

func testen() {
	for _, p := range ports() {
		antwort, err := sende(p, "?")
		fmt.Printf("Anschluss %s: Antwort=%q Fehler=%v\n", p, antwort, err)
	}
	fmt.Println("Wechsle jetzt das Fenster. Beenden mit Strg+C.")
	alt := ""
	for ; ; time.Sleep(400 * time.Millisecond) {
		f, err := aktiv()
		neu := fmt.Sprintf("Fenster %q -> %q", f.App, erkenne(f))
		if err != nil {
			neu = "Fenster nicht lesbar: " + err.Error()
		}
		z, _, n, text := claudeStand(claudeOrdner(), time.Now())
		neu += fmt.Sprintf(" | Claude %s, %d Schritte %q", z, n, text)
		if neu != alt {
			fmt.Println(neu)
			alt = neu
		}
	}
}

// kopiere legt dieses Programm am Zielort ab (auch wenn dort eine alte Fassung liegt).
func kopiere(ziel string) error {
	ich, err := os.Executable()
	if err != nil {
		return err
	}
	if ich, _ = filepath.EvalSymlinks(ich); ich == ziel {
		return nil
	}
	b, err := os.ReadFile(ich)
	if err != nil {
		return err
	}
	if err = os.MkdirAll(filepath.Dir(ziel), 0o755); err != nil {
		return err
	}
	if err = os.WriteFile(ziel+".neu", b, 0o755); err != nil {
		return err
	}
	return os.Rename(ziel+".neu", ziel)
}
