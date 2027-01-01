package main

import (
	"errors"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"regexp"
	"strings"
	"time"
)

const dienst = "io.github.iron865.caddial-auto"

func usbPorts() []string {
	p, _ := filepath.Glob("/dev/cu.usbmodem*")
	return p
}

var nameRe = regexp.MustCompile(`"(?:LSDisplayName|name)"\s*=\s*"([^"]*)"`)

// Fenstertitel braeuchten auf dem Mac eine Freigabe fuer Bildschirmaufnahmen.
// Darum zaehlt hier nur das Programm, Browserseiten werden nicht erkannt.
func aktiv() (Fenster, error) {
	vorne, err := exec.Command("/usr/bin/lsappinfo", "front").Output()
	if err != nil {
		return Fenster{}, err
	}
	asn := strings.TrimSpace(string(vorne))
	if asn == "" {
		return Fenster{}, nil
	}
	aus, err := exec.Command("/usr/bin/lsappinfo", "info", "-only", "name", asn).Output()
	if err != nil {
		return Fenster{}, err
	}
	m := nameRe.FindStringSubmatch(string(aus))
	if m == nil {
		return Fenster{}, errors.New("Programmname nicht lesbar")
	}
	return Fenster{App: m[1]}, nil
}

func programmpfad() string { return heim("Library", "Application Support", "CadDial", "caddial-auto") }
func plist() string        { return heim("Library", "LaunchAgents", dienst+".plist") }
func gui() string          { return fmt.Sprintf("gui/%d", os.Getuid()) }

func einrichten() (string, error) {
	exec.Command("launchctl", "bootout", gui()+"/"+dienst).Run()
	beendeLaufende()
	ziel := programmpfad()
	if err := kopiere(ziel); err != nil {
		return "", err
	}
	xml := strings.NewReplacer("&", "&amp;", "<", "&lt;", ">", "&gt;").Replace(ziel)
	if err := schreibe(plist(), `<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>Label</key><string>`+dienst+`</string>
<key>ProgramArguments</key><array><string>`+xml+`</string><string>run</string></array>
<key>RunAtLoad</key><true/>
</dict></plist>
`); err != nil {
		return "", err
	}
	if aus, err := exec.Command("launchctl", "bootstrap", gui(), plist()).CombinedOutput(); err != nil {
		return "", fmt.Errorf("launchctl: %s", strings.TrimSpace(string(aus)))
	}
	return "Fertig. Die Automatik laeuft und startet ab jetzt von selbst.", nil
}

func entfernen() error {
	exec.Command("launchctl", "bootout", gui()+"/"+dienst).Run()
	beendeLaufende()
	os.Remove(sperrdatei())
	entferneProjekte()
	for _, d := range []string{plist(), programmpfad()} {
		if err := os.Remove(d); err != nil && !os.IsNotExist(err) {
			return err
		}
	}
	return nil
}

func oeffne(url string) error { return exec.Command("/usr/bin/open", url).Run() }

// Fenstertitel sind auf dem Mac nicht lesbar, also gibt es hier nichts zu zaehlen.
func untaetig() (time.Duration, bool) { return 0, false }

const rechnerArt = "mac"

func tastatur() string {
	b, _ := exec.Command("/usr/bin/defaults", "read", "com.apple.HIToolbox", "AppleCurrentKeyboardLayoutInputSourceID").Output()
	return kuerzelMac(string(b))
}
