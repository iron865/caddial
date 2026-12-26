package main

import (
	"net"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestTastaturLinux(t *testing.T) {
	if k := gnomeTastatur("[('xkb', 'de+nodeadkeys'), ('xkb', 'us')]\n"); k != "de" {
		t.Error(k)
	}
	if gnomeTastatur("@a(ss) []") != "-" || gnomeTastatur("[('ibus', 'mozc-jp')]") != "-" {
		t.Error("leer")
	}
	for s, a := range map[string]string{"rules:  evdev\nlayout:     de,us\n": "layout:", "[Layout]\nLayoutList=de,us\n": "LayoutList=", "XKBMODEL=\"pc105\"\nXKBLAYOUT=\"de\"\n": "XKBLAYOUT="} {
		if k := zeilenwert(s, a); k != "de" {
			t.Errorf("%q: %s", s, k)
		}
	}
}

func TestGnomeFassung(t *testing.T) {
	m, c, err := gnomeFassung(46)
	if err != nil || m != gnomeMeta || c != gnomeCode {
		t.Error("46 bleibt wie es ist", err)
	}
	if m, _, _ = gnomeFassung(77); !strings.Contains(m, `["77", "45"`) {
		t.Error(m)
	}
	m, c, err = gnomeFassung(43)
	if err != nil || !strings.Contains(m, `"43"`) || strings.Contains(c, "import ") || strings.Contains(c, "export default") || !strings.Contains(c, "imports.gi") || !strings.Contains(c, "function init()") || !strings.Contains(c, "class CadDial {") {
		t.Error(m, c, err)
	}
	if d := os.Getenv("GNOME_ALT"); d != "" { // fuer die Pruefung mit gjs
		os.WriteFile(d, []byte(c), 0o600)
	}
	if _, _, err = gnomeFassung(36); err == nil {
		t.Error("zu alt")
	}
}

func TestHyprland(t *testing.T) {
	d, _ := os.MkdirTemp("", "h") // kurzer Pfad, Sockets duerfen nur 108 Zeichen haben
	defer os.RemoveAll(d)
	os.MkdirAll(filepath.Join(d, "hypr", "abc"), 0o700)
	l, err := net.Listen("unix", filepath.Join(d, "hypr", "abc", ".socket.sock"))
	if err != nil {
		t.Fatal(err)
	}
	defer l.Close()
	antwort := make(chan string, 9)
	go func() {
		for {
			c, err := l.Accept()
			if err != nil {
				return
			}
			b := make([]byte, 99)
			n, _ := c.Read(b)
			if string(b[:n]) == "j/activewindow" {
				c.Write([]byte(<-antwort))
			}
			c.Close()
		}
	}()
	t.Setenv("XDG_RUNTIME_DIR", d)
	t.Setenv("SWAYSOCK", "")
	t.Setenv("HYPRLAND_INSTANCE_SIGNATURE", "abc")
	antwort <- `{"address": "0x1","at": [1,2],"workspace": {"id": 1},"class": "brave-browser","title": "Teil 1 | Onshape - Brave","pid": 5}`
	if f, err := aktivWayland(); err != nil || f != (Fenster{"brave-browser", "Teil 1 | Onshape - Brave"}) {
		t.Error(f, err)
	}
	antwort <- "{}" // kein Fenster
	if f, err := aktivWayland(); err != nil || f != (Fenster{}) {
		t.Error(f, err)
	}
}
