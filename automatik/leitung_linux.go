package main

import (
	"context"
	"errors"
	"os"
	"path/filepath"
	"strings"
	"sync"
	"time"

	"github.com/godbus/dbus/v5"
	"golang.org/x/sys/unix"
)

// Ueber Bluetooth spricht das Hilfsprogramm mit CadDial ueber einen eigenen Dienst: In das eine Feld
// werden Zeilen geschrieben, im anderen kommen die Antworten. BlueZ macht beides ohne besondere Rechte.
const (
	bluez      = "org.bluez"
	gattFeld   = "org.bluez.GattCharacteristic1"
	funkHin    = "cadd1a10-5f1e-4b6a-9d3c-2e7b8a4f0c01"
	funkHer    = "cadd1a10-5f1e-4b6a-9d3c-2e7b8a4f0c02"
	funkStueck = 180 // so viel passt sicher in ein Paket
)

type funkgeraet struct {
	hin, her dbus.BusObject
	post     chan *dbus.Signal
}

var funk struct {
	sync.Mutex
	bus       *dbus.Conn
	geraete   map[string]*funkgeraet
	gesuchtUm time.Time
}

func funkRuf(o dbus.BusObject, was string, args ...any) *dbus.Call {
	ctx, halt := context.WithTimeout(context.Background(), 3*time.Second)
	defer halt()
	return o.CallWithContext(ctx, was, 0, args...)
}

// funkPorts liefert die verbundenen CadDial, z. B. "bluetooth:/org/bluez/hci0/dev_44_BD...".
func funkPorts() (namen []string) {
	funk.Lock()
	defer funk.Unlock()
	if funk.bus != nil && !funk.bus.Connected() {
		funk.bus, funk.geraete = nil, nil
	}
	if funk.bus == nil {
		bus, err := dbus.ConnectSystemBus()
		if err != nil {
			return nil
		}
		funk.bus = bus
	}
	for pfad := range funk.geraete {
		if v, err := funk.bus.Object(bluez, dbus.ObjectPath(pfad)).GetProperty("org.bluez.Device1.Connected"); err != nil || v.Value() != true {
			funkTrenne(pfad)
			continue
		}
		namen = append(namen, funkVorsatz+pfad)
	}
	if len(namen) > 0 || time.Since(funk.gesuchtUm) < 5*time.Second {
		return namen
	}
	funk.gesuchtUm = time.Now()
	var alle map[dbus.ObjectPath]map[string]map[string]dbus.Variant
	if funkRuf(funk.bus.Object(bluez, "/"), "org.freedesktop.DBus.ObjectManager.GetManagedObjects").Store(&alle) != nil {
		return nil
	}
	for pfad, felder := range funkSuche(alle) {
		g := &funkgeraet{funk.bus.Object(bluez, felder[0]), funk.bus.Object(bluez, felder[1]), make(chan *dbus.Signal, 256)}
		if funk.bus.AddMatchSignal(dbus.WithMatchObjectPath(felder[1]), dbus.WithMatchInterface("org.freedesktop.DBus.Properties")) != nil ||
			funkRuf(g.her, gattFeld+".StartNotify").Err != nil {
			continue
		}
		funk.bus.Signal(g.post)
		if funk.geraete == nil {
			funk.geraete = map[string]*funkgeraet{}
		}
		funk.geraete[pfad] = g
		namen = append(namen, funkVorsatz+pfad)
	}
	return namen
}

func funkTrenne(pfad string) {
	if g := funk.geraete[pfad]; g != nil {
		funk.bus.RemoveSignal(g.post)
		funk.bus.RemoveMatchSignal(dbus.WithMatchObjectPath(g.her.Path()), dbus.WithMatchInterface("org.freedesktop.DBus.Properties"))
		delete(funk.geraete, pfad)
	}
}

// funkSuche findet zu jedem verbundenen Geraet die beiden Felder {hin, her}.
func funkSuche(alle map[dbus.ObjectPath]map[string]map[string]dbus.Variant) map[string][2]dbus.ObjectPath {
	gefunden := map[string][2]dbus.ObjectPath{}
	for pfad, arten := range alle {
		feld, ok := arten[gattFeld]
		if !ok {
			continue
		}
		// .../dev_XX/service0028/char0029
		geraet := filepath.Dir(filepath.Dir(string(pfad)))
		if alle[dbus.ObjectPath(geraet)]["org.bluez.Device1"]["Connected"].Value() != true {
			continue
		}
		p := gefunden[geraet]
		switch feld["UUID"].Value() {
		case funkHin:
			p[0] = pfad
		case funkHer:
			p[1] = pfad
		default:
			continue
		}
		gefunden[geraet] = p
	}
	for geraet, p := range gefunden {
		if p[0] == "" || p[1] == "" {
			delete(gefunden, geraet)
		}
	}
	return gefunden
}

// funkLeitung gehoert von oeffneFunk bis Close einem Programm allein: Die Automatik und der
// Tasten-Editor laufen getrennt, hoeren aber beide alle Antworten.
type funkLeitung struct {
	g      *funkgeraet
	sperre *os.File
	rest   []byte
	warte  time.Duration
}

func oeffneFunk(pfad string) (leitung, error) {
	funk.Lock()
	g := funk.geraete[pfad]
	funk.Unlock()
	if g == nil {
		return nil, errors.New("nicht mehr ueber Bluetooth verbunden")
	}
	f, err := os.OpenFile(filepath.Join(os.Getenv("XDG_RUNTIME_DIR"), "caddial-funk.lock"), os.O_CREATE|os.O_RDWR, 0o600)
	if err != nil {
		return nil, err
	}
	if err := unix.Flock(int(f.Fd()), unix.LOCK_EX|unix.LOCK_NB); err != nil {
		f.Close()
		return nil, errors.New("gerade belegt")
	}
	l := &funkLeitung{g: g, sperre: f, warte: time.Second}
	for { // Antworten an das andere Programm verwerfen
		select {
		case <-g.post:
			continue
		default:
		}
		return l, nil
	}
}

func (l *funkLeitung) Close() error { return l.sperre.Close() }

func (l *funkLeitung) SetReadTimeout(d time.Duration) error { l.warte = d; return nil }

func (l *funkLeitung) Write(b []byte) (int, error) {
	art := map[string]dbus.Variant{"type": dbus.MakeVariant("request")}
	for i := 0; i < len(b); i += funkStueck {
		if err := funkRuf(l.g.hin, gattFeld+".WriteValue", b[i:min(i+funkStueck, len(b))], art).Err; err != nil {
			return i, err
		}
	}
	return len(b), nil
}

// Read liefert 0 Zeichen ohne Fehler, wenn innerhalb der Wartezeit nichts kam, wie beim USB-Kabel.
func (l *funkLeitung) Read(b []byte) (int, error) {
	if len(l.rest) == 0 {
		select {
		case s := <-l.g.post:
			l.rest = funkWert(s, l.g.her.Path())
		case <-time.After(l.warte):
			return 0, nil
		}
	}
	n := copy(b, l.rest)
	l.rest = l.rest[n:]
	return n, nil
}

func funkWert(s *dbus.Signal, her dbus.ObjectPath) []byte {
	if s == nil || s.Path != her || !strings.HasSuffix(s.Name, ".PropertiesChanged") || len(s.Body) < 2 {
		return nil
	}
	neu, _ := s.Body[1].(map[string]dbus.Variant)
	wert, _ := neu["Value"].Value().([]byte)
	return wert
}
