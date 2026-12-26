package main

import (
	_ "embed"
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"syscall"
	"time"

	"github.com/jezek/xgb"
	"github.com/jezek/xgb/xproto"
)

//go:embed gnome/metadata.json
var gnomeMeta string

//go:embed gnome/extension.js
var gnomeCode string

//go:embed web/symbol.svg
var symbol string

const gnomeID = "caddial@iron865.github.io"

func ports() []string {
	p, _ := filepath.Glob("/dev/serial/by-id/usb-*CadDial*")
	return p
}

func fensterdatei() string { return filepath.Join(os.Getenv("XDG_RUNTIME_DIR"), "caddial-fenster") }

func aktiv() (Fenster, error) {
	if b, err := os.ReadFile(fensterdatei()); err == nil { // geschrieben von der GNOME-Erweiterung
		t := strings.SplitN(string(b), "\n", 3)
		if len(t) < 3 {
			return Fenster{}, errors.New("Fensterdatei unvollstaendig")
		}
		return Fenster{t[0], t[1]}, nil
	}
	if os.Getenv("WAYLAND_DISPLAY") != "" {
		return Fenster{}, errors.New("unter Wayland nur mit GNOME moeglich (nach dem Einrichten einmal neu anmelden)")
	}
	return aktivX11()
}

var x *xgb.Conn

func aktivX11() (f Fenster, err error) {
	if x == nil {
		if x, err = xgb.NewConn(); err != nil {
			x = nil
			return f, err
		}
	}
	defer func() {
		if err != nil && x != nil { // Verbindung beim naechsten Mal neu aufbauen
			x.Close()
			x = nil
		}
	}()
	lies := func(w xproto.Window, name string) ([]byte, error) {
		a, err := xproto.InternAtom(x, false, uint16(len(name)), name).Reply()
		if err != nil {
			return nil, err
		}
		r, err := xproto.GetProperty(x, false, w, a.Atom, xproto.GetPropertyTypeAny, 0, 256).Reply()
		if err != nil {
			return nil, err
		}
		return r.Value, nil
	}
	b, err := lies(xproto.Setup(x).DefaultScreen(x).Root, "_NET_ACTIVE_WINDOW")
	if err != nil || len(b) < 4 {
		return f, err
	}
	w := xproto.Window(xgb.Get32(b))
	if w == 0 {
		return f, nil
	}
	// Das Fenster kann gerade geschlossen worden sein: dann gilt "kein Fenster".
	if b, e := lies(w, "WM_CLASS"); e == nil { // "name\0Klasse\0"
		t := strings.Split(strings.TrimRight(string(b), "\x00"), "\x00")
		f.App = t[len(t)-1]
	}
	for _, name := range []string{"_NET_WM_NAME", "WM_NAME"} {
		if b, e := lies(w, name); e == nil && f.Titel == "" {
			f.Titel = string(b)
		}
	}
	return f, nil
}

func programmpfad() string { return heim(".local", "bin", "caddial-auto") }
func autostart() string    { return heim(".config", "autostart", "caddial-auto.desktop") }
func menuepunkt() string {
	return heim(".local", "share", "applications", "caddial-tasten.desktop")
}
func symbolpfad() string { return heim(".local", "share", "icons", "caddial-tasten.svg") }
func erweiterung() string {
	return heim(".local", "share", "gnome-shell", "extensions", gnomeID)
}

func einrichten() (string, error) {
	beendeLaufende()
	ziel := programmpfad()
	if err := kopiere(ziel); err != nil {
		return "", err
	}
	if err := schreibe(autostart(), "[Desktop Entry]\nType=Application\nName=CadDial Automatik\n"+
		"Comment=Schaltet das CadDial auf das offene Programm um\nExec=\""+ziel+"\" run\n"); err != nil {
		return "", err
	}
	if err := schreibe(symbolpfad(), symbol); err != nil {
		return "", err
	}
	if err := schreibe(menuepunkt(), "[Desktop Entry]\nType=Application\nName=CadDial Tasten\n"+
		"Comment=Eigene Tasten auf das CadDial legen\nExec=\""+ziel+"\" tasten\nIcon="+symbolpfad()+
		"\nCategories=Utility;\nKeywords=CadDial;Tasten;CrowPanel;\n"); err != nil {
		return "", err
	}
	text := "Fertig. Die Automatik laeuft und startet ab jetzt von selbst."
	wayland := os.Getenv("WAYLAND_DISPLAY") != "" || os.Getenv("XDG_SESSION_TYPE") == "wayland"
	if wayland && strings.Contains(strings.ToUpper(os.Getenv("XDG_CURRENT_DESKTOP")), "GNOME") {
		if err := schreibe(filepath.Join(erweiterung(), "metadata.json"), gnomeMeta); err != nil {
			return "", err
		}
		if err := schreibe(filepath.Join(erweiterung(), "extension.js"), gnomeCode); err != nil {
			return "", err
		}
		if err := gnomeSchalten(true); err != nil {
			return "", err
		}
		if _, err := os.Stat(fensterdatei()); err != nil {
			text = "Fast fertig. Bitte einmal ab- und wieder anmelden, danach laeuft die Automatik von selbst."
		}
	} else if wayland {
		text = "Eingerichtet. Unter Wayland klappt die Erkennung aber nur mit GNOME. Melde dich mit einer X11-Sitzung an, sonst waehle das Programm am Geraet."
	}
	return text, starte(ziel)
}

func entfernen() error {
	beendeLaufende()
	if _, err := os.Stat(erweiterung()); err == nil {
		gnomeSchalten(false)
		os.Remove(filepath.Join(erweiterung(), "metadata.json"))
		os.Remove(filepath.Join(erweiterung(), "extension.js"))
		os.Remove(erweiterung())
	}
	os.Remove(sperrdatei())
	entferneProjekte()
	for _, d := range []string{autostart(), menuepunkt(), symbolpfad(), programmpfad()} {
		if err := os.Remove(d); err != nil && !os.IsNotExist(err) {
			return err
		}
	}
	return nil
}

func gnomeSchalten(an bool) error {
	aus, err := exec.Command("gsettings", "get", "org.gnome.shell", "enabled-extensions").Output()
	if err != nil {
		return err
	}
	neu := gnomeListe(string(aus), an)
	return exec.Command("gsettings", "set", "org.gnome.shell", "enabled-extensions", neu).Run()
}

// gnomeListe nimmt die Erweiterung in die Liste "['a', 'b']" auf oder heraus.
func gnomeListe(liste string, an bool) string {
	liste = strings.TrimSpace(strings.TrimPrefix(strings.TrimSpace(liste), "@as"))
	var teile []string
	for _, t := range strings.Split(strings.Trim(liste, "[]"), ",") {
		if t = strings.TrimSpace(t); t != "" && t != "'"+gnomeID+"'" {
			teile = append(teile, t)
		}
	}
	if an {
		teile = append(teile, "'"+gnomeID+"'")
	}
	return "[" + strings.Join(teile, ", ") + "]"
}

func starte(prog string) error {
	c := exec.Command(prog, "run")
	c.SysProcAttr = &syscall.SysProcAttr{Setsid: true}
	return c.Start()
}

func oeffne(url string) error {
	c := exec.Command("xdg-open", url)
	err := c.Start()
	if err == nil {
		go c.Wait()
	}
	return err
}

var ruheRe = regexp.MustCompile(`uint64 (\d+)`)

// untaetig: So lange hat niemand Maus oder Tastatur benutzt (nur GNOME sagt es).
func untaetig() (time.Duration, bool) {
	aus, err := exec.Command("gdbus", "call", "--session", "--timeout", "2", "--dest", "org.gnome.Mutter.IdleMonitor",
		"--object-path", "/org/gnome/Mutter/IdleMonitor/Core", "--method", "org.gnome.Mutter.IdleMonitor.GetIdletime").Output()
	m := ruheRe.FindSubmatch(aus)
	if err != nil || m == nil {
		return 0, false
	}
	ms, err := strconv.ParseInt(string(m[1]), 10, 64)
	return time.Duration(ms) * time.Millisecond, err == nil
}
