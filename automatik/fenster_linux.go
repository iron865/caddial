package main

import (
	"encoding/binary"
	"encoding/json"
	"errors"
	"io"
	"net"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"sync"
	"time"

	"github.com/godbus/dbus/v5"
)

// Unter Wayland verraet jede Oberflaeche das Fenster, das vorne ist, auf ihre eigene Art.
// GNOME: Erweiterung (gnome/), KDE: kleines Skript in KWin, Sway und Hyprland: Socket.

func aktivWayland() (Fenster, error) {
	switch {
	case os.Getenv("SWAYSOCK") != "":
		return aktivSway(os.Getenv("SWAYSOCK"))
	case os.Getenv("HYPRLAND_INSTANCE_SIGNATURE") != "":
		return aktivHyprland()
	case istKDE():
		return kde.aktiv()
	case istGNOME():
		return Fenster{}, errors.New("die GNOME-Erweiterung laeuft noch nicht (nach dem Einrichten einmal ab- und wieder anmelden)")
	}
	return Fenster{}, errors.New("unter dieser Wayland-Oberflaeche nicht moeglich (geht mit GNOME, KDE, Sway und Hyprland)")
}

func istGNOME() bool {
	return strings.Contains(strings.ToUpper(os.Getenv("XDG_CURRENT_DESKTOP")), "GNOME")
}

func istKDE() bool {
	return strings.Contains(strings.ToUpper(os.Getenv("XDG_CURRENT_DESKTOP")), "KDE") || os.Getenv("KDE_FULL_SESSION") == "true"
}

func hole(socket string, frage []byte, antwort func(net.Conn) ([]byte, error)) ([]byte, error) {
	c, err := net.DialTimeout("unix", socket, time.Second)
	if err != nil {
		return nil, err
	}
	defer c.Close()
	c.SetDeadline(time.Now().Add(time.Second))
	if _, err := c.Write(frage); err != nil {
		return nil, err
	}
	return antwort(c)
}

// ---------- Sway (Protokoll von i3: "i3-ipc", Laenge, Art 4 = Baum aller Fenster) ----------

type swayKnoten struct {
	Focused       bool
	Name          string
	Pid           int
	AppID         string                 `json:"app_id"`
	Eigenschaften struct{ Class string } `json:"window_properties"`
	Nodes         []swayKnoten
	FloatingNodes []swayKnoten `json:"floating_nodes"`
}

func (k swayKnoten) suche() (Fenster, bool) {
	if k.Focused {
		if k.Pid == 0 { // leere Arbeitsflaeche
			return Fenster{}, true
		}
		app := k.AppID
		if app == "" {
			app = k.Eigenschaften.Class
		}
		return Fenster{app, k.Name}, true
	}
	for _, kinder := range [][]swayKnoten{k.Nodes, k.FloatingNodes} {
		for _, n := range kinder {
			if f, ok := n.suche(); ok {
				return f, true
			}
		}
	}
	return Fenster{}, false
}

func aktivSway(socket string) (Fenster, error) {
	frage := append([]byte("i3-ipc"), 0, 0, 0, 0, 4, 0, 0, 0)
	b, err := hole(socket, frage, func(c net.Conn) ([]byte, error) {
		kopf := make([]byte, 14)
		if _, err := io.ReadFull(c, kopf); err != nil {
			return nil, err
		}
		n := binary.LittleEndian.Uint32(kopf[6:])
		if n > 32<<20 {
			return nil, errors.New("Antwort von Sway zu lang")
		}
		b := make([]byte, n)
		_, err := io.ReadFull(c, b)
		return b, err
	})
	if err != nil {
		return Fenster{}, err
	}
	var baum swayKnoten
	if err := json.Unmarshal(b, &baum); err != nil {
		return Fenster{}, err
	}
	f, _ := baum.suche()
	return f, nil
}

// ---------- Hyprland ----------

func aktivHyprland() (Fenster, error) {
	s := os.Getenv("HYPRLAND_INSTANCE_SIGNATURE")
	socket := filepath.Join(os.Getenv("XDG_RUNTIME_DIR"), "hypr", s, ".socket.sock")
	if _, err := os.Stat(socket); err != nil { // aeltere Fassungen
		socket = filepath.Join("/tmp/hypr", s, ".socket.sock")
	}
	b, err := hole(socket, []byte("j/activewindow"), func(c net.Conn) ([]byte, error) { return io.ReadAll(io.LimitReader(c, 1<<20)) })
	if err != nil {
		return Fenster{}, err
	}
	var f struct{ Class, Title string }
	if err := json.Unmarshal(b, &f); err != nil {
		return Fenster{}, err
	}
	return Fenster{f.Class, f.Title}, nil
}

// ---------- KDE ----------
// Ein Skript in KWin meldet jeden Wechsel ueber D-Bus an dieses Programm.

const kdeName = "io.github.iron865.caddial"

const kdeSkript = `
const wo = "io.github.iron865.caddial";
let fenster = null;
function melde() {
    callDBus(wo, "/caddial", wo, "Fenster", fenster ? String(fenster.resourceClass) : "", fenster ? String(fenster.caption) : "");
}
function wechsel(f) {
    if (fenster) try { fenster.captionChanged.disconnect(melde); } catch (e) {}
    fenster = f;
    if (fenster) fenster.captionChanged.connect(melde);
    melde();
}
(workspace.windowActivated || workspace.clientActivated).connect(wechsel);
wechsel(workspace.activeWindow || workspace.activeClient);
`

type kdeMelder struct {
	mu       sync.Mutex
	bus      *dbus.Conn
	letztes  Fenster
	bekommen bool
	naechste time.Time
	fehler   error
}

var kde kdeMelder

// Fenster wird von KWin aufgerufen.
func (k *kdeMelder) Fenster(app, titel string) *dbus.Error {
	k.mu.Lock()
	k.letztes, k.bekommen = Fenster{app, titel}, true
	k.mu.Unlock()
	return nil
}

func (k *kdeMelder) aktiv() (Fenster, error) {
	k.mu.Lock()
	defer k.mu.Unlock()
	if k.bus != nil && !k.bus.Connected() {
		k.bus, k.bekommen = nil, false
	}
	if k.bus == nil {
		if time.Now().Before(k.naechste) {
			return Fenster{}, k.fehler
		}
		k.naechste = time.Now().Add(10 * time.Second) // nach der Anmeldung ist KWin vielleicht noch nicht so weit
		k.mu.Unlock()
		bus, err := kdeAnmelden(k)
		k.mu.Lock()
		k.bus, k.fehler = bus, err
		if err != nil {
			return Fenster{}, err
		}
	}
	if !k.bekommen {
		return Fenster{}, errors.New("KDE hat noch kein Fenster gemeldet")
	}
	return k.letztes, nil
}

func kdeAnmelden(k *kdeMelder) (bus *dbus.Conn, err error) {
	bus, err = dbus.ConnectSessionBus()
	if err != nil {
		return nil, err
	}
	defer func() {
		if err != nil {
			bus.Close()
			bus = nil
		}
	}()
	if err = bus.ExportWithMap(k, map[string]string{"Fenster": "Fenster"}, "/caddial", kdeName); err != nil {
		return
	}
	if r, e := bus.RequestName(kdeName, dbus.NameFlagReplaceExisting|dbus.NameFlagAllowReplacement|dbus.NameFlagDoNotQueue); e != nil || r != dbus.RequestNameReplyPrimaryOwner {
		return bus, errors.New("Name am D-Bus ist belegt")
	}
	datei := filepath.Join(os.Getenv("XDG_RUNTIME_DIR"), "caddial-kwin.js")
	if err = os.WriteFile(datei, []byte(kdeSkript), 0o600); err != nil {
		return
	}
	kwin := bus.Object("org.kde.KWin", "/Scripting")
	kwin.Call("org.kde.kwin.Scripting.unloadScript", 0, "caddial")
	var id int32
	if err = kwin.Call("org.kde.kwin.Scripting.loadScript", 0, datei, "caddial").Store(&id); err != nil {
		return
	}
	for _, pfad := range []string{"/Scripting/Script", "/"} { // neuere und aeltere Fassungen
		if err = bus.Object("org.kde.KWin", dbus.ObjectPath(pfad+itoa(id))).Call("org.kde.kwin.Script.run", 0).Err; err == nil {
			break
		}
	}
	return
}

func itoa(v int32) string { b, _ := json.Marshal(v); return string(b) }

// ---------- Tastatur ----------

const rechnerArt = "pc"

func tastatur() string {
	oberflaeche := strings.ToUpper(os.Getenv("XDG_CURRENT_DESKTOP"))
	lies := func(prog string, args ...string) string {
		b, _ := exec.Command(prog, args...).Output()
		return string(b)
	}
	if strings.Contains(oberflaeche, "GNOME") || strings.Contains(oberflaeche, "UNITY") || strings.Contains(oberflaeche, "CINNAMON") {
		for _, schluessel := range []string{"mru-sources", "sources"} { // die zuletzt benutzte steht vorne
			if k := gnomeTastatur(lies("gsettings", "get", "org.gnome.desktop.input-sources", schluessel)); k != "-" {
				return k
			}
		}
	}
	if istKDE() {
		if b, err := os.ReadFile(heim(".config", "kxkbrc")); err == nil {
			if k := zeilenwert(string(b), "LayoutList="); k != "-" {
				return k
			}
		}
	}
	if s := os.Getenv("SWAYSOCK"); s == "" {
		if k := zeilenwert(lies("setxkbmap", "-query"), "layout:"); k != "-" {
			return k
		}
	}
	if k := zeilenwert(lies("localectl", "status"), "X11 Layout:"); k != "-" {
		return k
	}
	b, _ := os.ReadFile("/etc/default/keyboard")
	return zeilenwert(string(b), "XKBLAYOUT=")
}

// gnomeTastatur liest "[('xkb', 'de'), ('xkb', 'us')]".
func gnomeTastatur(s string) string {
	_, s, ok := strings.Cut(s, "'xkb', '")
	if !ok {
		return "-"
	}
	s, _, _ = strings.Cut(s, "'")
	return kuerzel(s)
}

func zeilenwert(text, anfang string) string {
	for _, z := range strings.Split(text, "\n") {
		if w, ok := strings.CutPrefix(strings.TrimSpace(z), anfang); ok {
			return kuerzel(strings.Trim(strings.TrimSpace(w), `"`))
		}
	}
	return "-"
}
