package main

import (
	"crypto/rand"
	_ "embed"
	"encoding/hex"
	"errors"
	"fmt"
	"io"
	"net"
	"net/http"
	"regexp"
	"strings"
	"sync"
	"time"

	"go.bug.st/serial"
)

// Der Tasten-Editor: eine Seite im Browser, die ueber dieses Programm mit dem Geraet spricht.
// Erreichbar nur von diesem Computer und nur mit der geheimen Adresse.

//go:embed web/tasten.html
var tastenSeite string

var erlaubt = regexp.MustCompile(`^(\?|PROGRAMME|(TASTEN|SETZE|ZURUECK|ZEIGE)\t[ -~\t]+)$`)
var antwortEnde = regexp.MustCompile(`(^|\n)(OK(\t[01])?|ENDE|FEHLER[^\n]*|CadDial [^\n]*)\n$`)

type editor struct {
	pfad, host string
	frage      func(string) (string, error)
	mu         sync.Mutex
	offen      int       // Seiten, die gerade offen sind
	zuletzt    time.Time // letztes Schliessen
}

func (e *editor) ServeHTTP(w http.ResponseWriter, r *http.Request) {
	h := w.Header()
	h.Set("Cache-Control", "no-store")
	h.Set("Referrer-Policy", "no-referrer")
	h.Set("X-Content-Type-Options", "nosniff")
	h.Set("Content-Security-Policy", "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'; base-uri 'none'; form-action 'none'")
	if o := r.Header.Get("Origin"); r.Host != e.host || o != "" && o != "http://"+e.host {
		http.Error(w, "nicht erlaubt", http.StatusForbidden)
		return
	}
	switch r.Method + " " + r.URL.Path {
	case "GET " + e.pfad:
		h.Set("Content-Type", "text/html; charset=utf-8")
		io.WriteString(w, tastenSeite)
	case "GET " + e.pfad + "lebt": // bleibt offen, solange die Seite offen ist
		h.Set("Content-Type", "text/event-stream")
		w.WriteHeader(http.StatusOK)
		w.(http.Flusher).Flush()
		e.zaehle(1)
		<-r.Context().Done()
		e.zaehle(-1)
	case "POST " + e.pfad + "z":
		b, err := io.ReadAll(http.MaxBytesReader(w, r.Body, 120))
		if err != nil || !erlaubt.Match(b) {
			http.Error(w, "Befehl ungueltig", http.StatusBadRequest)
			return
		}
		h.Set("Content-Type", "text/plain; charset=utf-8")
		e.mu.Lock()
		antwort, err := e.frage(string(b))
		e.mu.Unlock()
		if err != nil {
			w.WriteHeader(http.StatusBadGateway)
			antwort = err.Error()
		}
		io.WriteString(w, antwort)
	default:
		http.NotFound(w, r)
	}
}

func (e *editor) zaehle(n int) {
	e.mu.Lock()
	e.offen += n
	e.zuletzt = time.Now()
	e.mu.Unlock()
}

func (e *editor) unbenutzt(dauer time.Duration) bool {
	e.mu.Lock()
	defer e.mu.Unlock()
	return e.offen == 0 && time.Since(e.zuletzt) > dauer
}

func tastenEditor() error {
	l, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		return err
	}
	b := make([]byte, 16)
	if _, err := rand.Read(b); err != nil {
		return err
	}
	e := &editor{pfad: "/" + hex.EncodeToString(b) + "/", host: l.Addr().String(), frage: frageGeraet, zuletzt: time.Now()}
	url := "http://" + e.host + e.pfad
	ende := make(chan error, 1)
	go func() { ende <- http.Serve(l, e) }()
	if err := oeffne(url); err != nil {
		return fmt.Errorf("Browser nicht gefunden. Oeffne diese Adresse von Hand: %s", url)
	}
	for {
		select {
		case err := <-ende:
			return err
		case <-time.After(5 * time.Second):
			if e.unbenutzt(10 * time.Minute) {
				return nil
			}
		}
	}
}

var editorPort string // zuletzt benutzter Anschluss

// frageGeraet schickt eine Zeile und liest, bis die Antwort vollstaendig ist. Ist der Anschluss
// kurz belegt (die Automatik fragt auch nach), wird es noch einmal versucht.
func frageGeraet(zeile string) (string, error) {
	for ende := time.Now().Add(4 * time.Second); ; time.Sleep(150 * time.Millisecond) {
		if editorPort == "" {
			for _, p := range ports() {
				if antwort, _ := sende(p, "?"); antwort != "" {
					editorPort = p
					break
				}
			}
		}
		if editorPort != "" {
			antwort, err := liesAntwort(editorPort, zeile)
			if err == nil {
				return antwort, nil
			}
			editorPort = ""
		}
		if time.Now().After(ende) {
			break
		}
	}
	if len(ports()) > 0 {
		return "", errors.New("CadDial antwortet nicht. Kabel ab- und anstecken, dann noch einmal.")
	}
	return "", errors.New("CadDial nicht gefunden. Ist das Kabel dran und das Gerät an?")
}

func liesAntwort(port, zeile string) (string, error) {
	s, err := serial.Open(port, &serial.Mode{BaudRate: 115200})
	if err != nil {
		return "", err
	}
	defer s.Close()
	return frageOffen(s, zeile)
}

// sendeAlle schickt mehrere Zeilen, ohne den Anschluss dazwischen zu schliessen.
func sendeAlle(port string, zeilen []string) error {
	s, err := serial.Open(port, &serial.Mode{BaudRate: 115200})
	if err != nil {
		return err
	}
	defer s.Close()
	for _, z := range zeilen {
		if a, err := frageOffen(s, z); err != nil || a != "OK\n" {
			return fmt.Errorf("%q: %q %v", z, a, err)
		}
	}
	return nil
}

func frageOffen(s serial.Port, zeile string) (string, error) {
	if _, err := s.Write([]byte(zeile + "\n")); err != nil {
		return "", err
	}
	s.SetReadTimeout(100 * time.Millisecond)
	var antwort strings.Builder
	puffer := make([]byte, 512)
	for ende := time.Now().Add(2 * time.Second); time.Now().Before(ende); {
		n, err := s.Read(puffer)
		if err != nil {
			return "", err
		}
		antwort.Write([]byte(strings.ReplaceAll(string(puffer[:n]), "\r", "")))
		if n > 0 && antwortEnde.MatchString(antwort.String()) {
			return antwort.String(), nil
		}
	}
	return "", errors.New("keine Antwort")
}
