package main

import (
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

func TestTastenEditor(t *testing.T) {
	var bekommen []string
	e := &editor{pfad: "/geheim/", host: "127.0.0.1:9", frage: func(z string) (string, error) {
		bekommen = append(bekommen, z)
		return "OK\n", nil
	}}
	ruf := func(art, pfad, host, herkunft, inhalt string) int {
		r := httptest.NewRequest(art, "http://"+host+pfad, strings.NewReader(inhalt))
		if herkunft != "" {
			r.Header.Set("Origin", herkunft)
		}
		w := httptest.NewRecorder()
		e.ServeHTTP(w, r)
		return w.Code
	}
	gut := "http://127.0.0.1:9"
	for _, f := range []struct {
		art, pfad, host, herkunft, inhalt string
		code                              int
	}{
		{"GET", "/geheim/", "127.0.0.1:9", "", "", 200},
		{"GET", "/", "127.0.0.1:9", "", "", 404},
		{"GET", "/geheim/", "boese.de", "", "", 403},
		{"POST", "/geheim/z", "127.0.0.1:9", "http://boese.de", "?", 403},
		{"POST", "/geheim/z", "127.0.0.1:9", "null", "?", 403},
		{"POST", "/z", "127.0.0.1:9", gut, "?", 404},
		{"GET", "/geheim/z", "127.0.0.1:9", gut, "", 404},
		{"POST", "/geheim/z", "127.0.0.1:9", gut, "APP Fusion", 400},
		{"POST", "/geheim/z", "127.0.0.1:9", gut, "TASTEN\tFusion\nCLAUDE F 1 1 x", 400},
		{"POST", "/geheim/z", "127.0.0.1:9", gut, "TASTEN\t" + strings.Repeat("a", 200), 400},
		{"POST", "/geheim/z", "127.0.0.1:9", gut, "SETZE\tFusion\t0\t0\t1\t122\tUndo\t", 200},
	} {
		if c := ruf(f.art, f.pfad, f.host, f.herkunft, f.inhalt); c != f.code {
			t.Errorf("%+v: %d", f, c)
		}
	}
	if len(bekommen) != 1 || bekommen[0] != "SETZE\tFusion\t0\t0\t1\t122\tUndo\t" {
		t.Errorf("weitergereicht: %q", bekommen)
	}
	// Beendet sich erst, wenn keine Seite mehr offen ist
	s := httptest.NewServer(e)
	defer s.Close()
	e.host = strings.TrimPrefix(s.URL, "http://")
	a, err := http.Get(s.URL + "/geheim/lebt")
	if err != nil {
		t.Fatal(err)
	}
	for i := 0; i < 100 && e.unbenutzt(0); i++ {
		time.Sleep(10 * time.Millisecond)
	}
	if e.unbenutzt(0) {
		t.Error("offene Seite nicht gezaehlt")
	}
	a.Body.Close()
	for i := 0; i < 100 && !e.unbenutzt(0); i++ {
		time.Sleep(10 * time.Millisecond)
	}
	if !e.unbenutzt(0) || e.unbenutzt(time.Minute) {
		t.Error("geschlossene Seite nicht bemerkt")
	}
}

func TestAntwortEnde(t *testing.T) {
	for s, soll := range map[string]bool{
		"OK\n": true, "P\tFusion\t0\nENDE\n": true, "FEHLER\tSpeicher voll\n": true, "CadDial 1.5.0 Fusion\n": true,
		"": false, "P\tFusion": false, "T\t0\t0\t0\t0\t0\tOK\t\n": false, "ENDE": false, "FEHLER\tSpei": false,
	} {
		if antwortEnde.MatchString(s) != soll {
			t.Errorf("%q", s)
		}
	}
}
