// caddial-auto meldet dem CadDial, welches Programm gerade vorne ist.
// Ohne Angabe: einrichten. Sonst: run | test | uninstall
package main

import (
	"fmt"
	"os"
	"path/filepath"
	"time"

	"go.bug.st/serial"
)

const version = "1.1.0"

func main() {
	befehl := "install"
	if len(os.Args) > 1 {
		befehl = os.Args[1]
	}
	switch befehl {
	case "install":
		text, err := einrichten()
		if err != nil {
			melde("Einrichten fehlgeschlagen: "+err.Error(), true)
			os.Exit(1)
		}
		melde(text, false)
	case "uninstall":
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
	case "test":
		testen()
	default:
		melde("caddial-auto "+version+"\nBefehle: install, uninstall, run, test", false)
	}
}

func laufen() {
	var port, letztes string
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
				switch ok, err := sende(p, "?"); {
				case ok:
					port, letztes = p, ""
				case err == nil:
					stumm[p] = true
				}
			}
		}
		if port == "" {
			continue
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
			if ok, _ := sende(port, "APP "+name); !ok {
				port = "" // naechste Suche prueft das Geraet neu
				continue
			}
		}
		letztes = name
	}
}

// sende oeffnet den Anschluss nur kurz, damit er zum Aufspielen frei bleibt.
// ok = ein CadDial hat geantwortet. err = Anschluss gerade nicht benutzbar.
func sende(port, zeile string) (bool, error) {
	s, err := serial.Open(port, &serial.Mode{BaudRate: 115200})
	if err != nil {
		return false, err
	}
	defer s.Close()
	if _, err = s.Write([]byte(zeile + "\n")); err != nil {
		return false, err
	}
	s.SetReadTimeout(100 * time.Millisecond)
	antwort, puffer := "", make([]byte, 64)
	for ende := time.Now().Add(800 * time.Millisecond); time.Now().Before(ende); {
		n, err := s.Read(puffer)
		if err != nil {
			return false, err
		}
		antwort += string(puffer[:n])
		if len(antwort) >= 8 && antwort[:8] == "CadDial " && antwort[len(antwort)-1] == '\n' {
			return true, nil
		}
	}
	return false, nil
}

func testen() {
	for _, p := range ports() {
		ok, err := sende(p, "?")
		fmt.Printf("Anschluss %s: CadDial=%v Fehler=%v\n", p, ok, err)
	}
	fmt.Println("Wechsle jetzt das Fenster. Beenden mit Strg+C.")
	alt := ""
	for ; ; time.Sleep(400 * time.Millisecond) {
		f, err := aktiv()
		neu := fmt.Sprintf("Fenster %q -> %q", f.App, erkenne(f))
		if err != nil {
			neu = "Fenster nicht lesbar: " + err.Error()
		}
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
