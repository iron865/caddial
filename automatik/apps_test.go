package main

import (
	"errors"
	"os"
	"regexp"
	"strings"
	"testing"
)

func TestErkenne(t *testing.T) {
	for _, c := range []struct{ app, titel, soll string }{
		{"io.tangencylabs.solidcraft", "Teil1 - SolidCraft", "SolidCraft"},
		{"ai.storyteller.photocraft", "", "PhotoCraft"},
		{"ai.storyteller.craft-anything", "", "CraftAnything"},
		{"ai.storyteller.craft_anything.nightly", "", "CraftAnything"},
		{"Craft Anything", "", "CraftAnything"},
		{"materialcraft", "", "MaterialCraft"},
		{"SolidCraft.exe", "", "SolidCraft"},
		{"Fusion360.exe", "Autodesk Fusion", "Fusion"},
		{"Autodesk Fusion", "", "Fusion"},
		{"FreeCAD", "", "FreeCAD"},
		{"freecad_freecad", "", "FreeCAD"},
		{"photocraft-0.24.6-linux-x86_64.AppImage", "", "PhotoCraft"},
		{"brave-browser", "Teil 1 | Onshape - Brave", "Onshape"},
		{"msedge.exe", "3D design Kiste - Tinkercad - Microsoft Edge", "Tinkercad"},
		{"org.mozilla.firefox", "SolidCraft — Mozilla Firefox", "SolidCraft"},
		{"firefox", "GitHub - storytold/solidcraft: CAD", ""},
		{"brave-browser", "SolidCraft lernen in 10 Minuten - YouTube - Brave", ""},
		{"io.github.billsecond.mailcraft", "Mail", ""},
		{"ai.storyteller.artcraft-launcher", "ArtCraft", ""},
		{"org.gnome.Nautilus", "SolidCraft", ""},
		{"librecad", "LibreCAD", ""},
		{"Minecraft", "", ""},
		{"", "", ""},
	} {
		if ist := erkenne(Fenster{c.app, c.titel}); ist != c.soll {
			t.Errorf("%q / %q: %q statt %q", c.app, c.titel, ist, c.soll)
		}
	}
}

// Die Namen muessen genau so in der Firmware stehen, sonst schaltet das Geraet nicht um.
func TestNamen(t *testing.T) {
	namen := profileAusFirmware(t)
	for _, p := range programme {
		if !namen[p] {
			t.Errorf("%s fehlt in profile.h", p)
		}
	}
	da := map[string]bool{}
	for _, p := range programme {
		da[p] = true
	}
	for n := range namen {
		if !da[n] {
			t.Errorf("%s wird nicht erkannt", n)
		}
	}
}

func profileAusFirmware(t *testing.T) map[string]bool {
	b, err := os.ReadFile("../firmware/CadDial/profile.h")
	if err != nil {
		t.Fatal(err)
	}
	s := string(b)
	s = s[strings.Index(s, "PROFILES[] = {"):]
	namen := map[string]bool{}
	for _, m := range regexp.MustCompile(`(?m)^  \{"([^"]+)",`).FindAllStringSubmatch(s, -1) {
		namen[m[1]] = true
	}
	return namen
}

func TestWasVorneIst(t *testing.T) {
	for _, c := range []struct {
		f    Fenster
		err  error
		soll string
	}{
		{Fenster{"io.tangencylabs.solidcraft", "Teil"}, nil, "SolidCraft"},
		{Fenster{"org.gnome.Nautilus", "SolidCraft"}, nil, "-"},
		{Fenster{}, nil, "-"},
		{Fenster{}, errors.New("nicht lesbar"), "?"},
	} {
		if ist := wasVorneIst(c.f, c.err); ist != c.soll {
			t.Errorf("%+v: %q statt %q", c.f, ist, c.soll)
		}
	}
}
