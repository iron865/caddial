// caddial-auto meldet dem CadDial, welches Programm gerade vorne ist und was Claude Code macht.
// Ohne Angabe: einrichten. Sonst: tasten | run | test | uninstall. "claude" ruft nur Claude Code auf.
package main

import (
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"time"

	"go.bug.st/serial"
)

const version = "1.5.0"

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
	case "test":
		testen()
	default:
		melde("caddial-auto "+version+"\nBefehle: install, uninstall, tasten, run, test", false)
	}
}

func laufen() {
	var port, letztes, gemeldet string
	var kannClaude bool
	var gemeldetUm time.Time
	stumm := map[string]bool{} // Geraete, die kein CadDial sind
	var naechsteSuche time.Time
	for ; ; time.Sleep(400 * time.Millisecond) {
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
					port, letztes, gemeldet = p, "", ""
					kannClaude = abFassung(antwort, 1, 4)
				case err == nil:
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
		f, err := aktiv()
		if err != nil {
			continue
		}
		name := erkenne(f)
		if name == letztes {
			continue
		}
		if name != "" {
			if antwort, _ := sende(port, "APP "+name); antwort == "" {
				port = "" // naechste Suche prueft das Geraet neu
				continue
			}
		}
		letztes = name
	}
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
	s, err := serial.Open(port, &serial.Mode{BaudRate: 115200})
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
