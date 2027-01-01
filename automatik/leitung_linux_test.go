package main

import (
	"testing"

	"github.com/godbus/dbus/v5"
)

func TestFunkSuche(t *testing.T) {
	feld := func(uuid string) map[string]map[string]dbus.Variant {
		return map[string]map[string]dbus.Variant{gattFeld: {"UUID": dbus.MakeVariant(uuid)}}
	}
	geraet := func(verbunden bool) map[string]map[string]dbus.Variant {
		return map[string]map[string]dbus.Variant{"org.bluez.Device1": {"Connected": dbus.MakeVariant(verbunden)}}
	}
	alle := map[dbus.ObjectPath]map[string]map[string]dbus.Variant{
		"/org/bluez/hci0/dev_A":                      geraet(true),
		"/org/bluez/hci0/dev_A/service0028/char0029": feld(funkHin),
		"/org/bluez/hci0/dev_A/service0028/char002b": feld(funkHer),
		"/org/bluez/hci0/dev_A/service0001/char0002": feld("00002a05-0000-1000-8000-00805f9b34fb"),
		"/org/bluez/hci0/dev_B":                      geraet(false), // gekoppelt, aber nicht verbunden
		"/org/bluez/hci0/dev_B/service0028/char0029": feld(funkHin),
		"/org/bluez/hci0/dev_B/service0028/char002b": feld(funkHer),
		"/org/bluez/hci0/dev_C":                      geraet(true), // alte Fassung ohne Antwortfeld
		"/org/bluez/hci0/dev_C/service0028/char0029": feld(funkHin),
	}
	g := funkSuche(alle)
	if len(g) != 1 || g["/org/bluez/hci0/dev_A"] != [2]dbus.ObjectPath{"/org/bluez/hci0/dev_A/service0028/char0029", "/org/bluez/hci0/dev_A/service0028/char002b"} {
		t.Fatalf("gefunden %v", g)
	}
}

func TestFunkWert(t *testing.T) {
	her := dbus.ObjectPath("/x/char002b")
	s := &dbus.Signal{Path: her, Name: "org.freedesktop.DBus.Properties.PropertiesChanged",
		Body: []any{gattFeld, map[string]dbus.Variant{"Value": dbus.MakeVariant([]byte("OK\n"))}, []string{}}}
	if w := funkWert(s, her); string(w) != "OK\n" {
		t.Fatalf("Wert %q", w)
	}
	if w := funkWert(s, "/y"); w != nil {
		t.Fatalf("fremdes Feld %q", w)
	}
	s.Body[1] = map[string]dbus.Variant{"Notifying": dbus.MakeVariant(true)}
	if w := funkWert(s, her); w != nil {
		t.Fatalf("kein Wert erwartet: %q", w)
	}
}
