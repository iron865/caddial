package main

import (
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestChatTitel(t *testing.T) {
	for _, f := range []struct{ app, titel, soll string }{
		{"com.anthropic.Claude", `Elecrow CrowPanel 1.46" Runddisplay — Claude`, `Elecrow CrowPanel 1.46" Runddisplay`},
		{"claude.exe", "Tasse zeichnen - Claude", "Tasse zeichnen"},
		{"com.anthropic.Claude", "Claude", ""},
		{"com.anthropic.Claude", "Neuer Chat — Claude", ""},
		{"brave-browser", "Vogelhaus - Claude - Brave", "Vogelhaus"},
		{"firefox", "(2) Vogelhaus - Claude — Mozilla Firefox", "Vogelhaus"},
		{"brave-browser", "Vergleich - Claude gegen andere - Claude - Brave", "Vergleich - Claude gegen andere"},
		{"brave-browser", "Die Faust mit HotMirjam - Brave", ""},
		{"brave-browser", "Claude Monet - Wikipedia - Brave", ""},
		{"gedit", "Notiz - Claude", ""},
	} {
		if ist := chatTitel(Fenster{f.app, f.titel}); ist != f.soll {
			t.Errorf("%q: %q statt %q", f.titel, ist, f.soll)
		}
	}
}

func TestProjektName(t *testing.T) {
	h := filepath.FromSlash("/home/nutzer")
	for _, f := range []struct{ ordner, soll string }{
		{"/home/nutzer", "Titel"}, {"/home/nutzer/Schreibtisch", "Titel"}, {"/home/nutzer/Downloads", "Titel"}, {"", "Titel"}, {"/", "Titel"},
		{"/home/nutzer/.config/Claude/scratch-workspaces/a/b/scratch-1", "Titel"}, {"/home/nutzer/.cache/x", "Titel"}, {os.TempDir() + "/x", "Titel"},
		{"/home/nutzer/caddial", "caddial"}, {"/home/nutzer/Schreibtisch/Haus", "Haus"}, {"/mnt/daten/Tasse/", "Tasse"}, {"/home/nutzerin/Tisch", "Tisch"},
		{"/home/nutzer/caddial/.claude/worktrees/neu-1", "caddial"},
	} {
		if ist := projektName(filepath.FromSlash(f.ordner), "Titel", h); ist != f.soll {
			t.Errorf("%q: %q statt %q", f.ordner, ist, f.soll)
		}
	}
}

func neuesP(t *testing.T) *projekte {
	d := t.TempDir()
	p := &projekte{datei: filepath.Join(d, "caddial", "projekte.json"), quelle: filepath.Join(d, "projects"), heim: "/home/nutzer"}
	p.pruefe()
	return p
}

func TestMitschriften(t *testing.T) {
	p := neuesP(t)
	jetzt := time.Date(2026, 12, 26, 15, 0, 0, 0, time.Local)
	datei := func(id string) string { return filepath.Join(p.quelle, "x", id+".jsonl") }
	os.MkdirAll(filepath.Join(p.quelle, "x", "a", "subagents"), 0o755)
	z := func(id, art, ordner string, vor time.Duration) {
		f, _ := os.OpenFile(datei(id), os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0o600)
		defer f.Close()
		fmt.Fprintf(f, `{"parentUuid":null,"type":%q,"cwd":%q,"message":{"content":"Passwort geheim123"},"timestamp":%q}`+"\n", art, ordner, jetzt.Add(-vor).UTC().Format("2006-01-02T15:04:05.000Z"))
	}
	titel := func(id, art, feld, wert string) {
		f, _ := os.OpenFile(datei(id), os.O_APPEND|os.O_CREATE|os.O_WRONLY, 0o600)
		defer f.Close()
		fmt.Fprintf(f, `{"type":%q,%q:%q}`+"\n", art, feld, wert)
	}
	soll := func(s ...string) {
		t.Helper()
		p.lies()
		if ist := strings.Join(p.zeilen(jetzt), "|"); ist != strings.ReplaceAll(strings.Join(s, "|"), ";", "\t") {
			t.Errorf("\nist  %s\nsoll %s", strings.ReplaceAll(ist, "\t", ";"), strings.Join(s, "|"))
		}
	}
	soll("PROJEKTE;0;")
	z("a", "user", "/home/nutzer", 60*time.Minute)
	z("a", "assistant", "/home/nutzer", 55*time.Minute)
	soll("PROJEKTE;0;") // noch ohne Titel
	titel("a", "ai-title", "aiTitle", "Müll trennen")
	soll("PROJEKTE;1;5 Min", "PROJEKT;0;Muell trennen;heute 14:05;5 Min")
	z("a", "user", "/home/nutzer/anders", 20*time.Minute) // Pause zaehlt nicht, Ordner bleibt
	z("a", "assistant", "/home/nutzer", 18*time.Minute)
	titel("a", "custom-title", "customTitle", "Mein Titel")
	titel("a", "ai-title", "aiTitle", "Automatisch")
	soll("PROJEKTE;1;7 Min", "PROJEKT;0;Mein Titel;heute 14:42;7 Min")
	// Zwei Gespraeche im selben Ordner sind ein Projekt
	z("b", "user", "/home/nutzer/caddial", 25*time.Hour)
	z("b", "assistant", "/home/nutzer/caddial", 24*time.Hour+51*time.Minute)
	z("c", "user", "/home/nutzer/caddial", 50*time.Hour)
	z("c", "assistant", "/home/nutzer/caddial", 50*time.Hour-9*time.Minute)
	z("d", "user", "/home/nutzer/caddial2", 40*24*time.Hour)
	z("d", "assistant", "/home/nutzer/caddial2", 40*24*time.Hour-9*time.Minute)
	z("e", "user", "/home/nutzer/kurz", 24*time.Hour) // nur eine kurze Frage
	soll("PROJEKTE;3;7 Min", "PROJEKT;0;Mein Titel;heute 14:42;7 Min", "PROJEKT;1;caddial;gestern 14:09;18 Min", "PROJEKT;2;caddial2;am 16. Nov;9 Min")
	// Halbe letzte Zeile: erst spaeter lesen
	f, _ := os.OpenFile(datei("a"), os.O_APPEND|os.O_WRONLY, 0o600)
	s := fmt.Sprintf(`{"type":"user","timestamp":%q}`+"\n", jetzt.Add(-17*time.Minute).UTC().Format(time.RFC3339))
	f.WriteString(s[:20])
	soll("PROJEKTE;3;7 Min", "PROJEKT;0;Mein Titel;heute 14:42;7 Min", "PROJEKT;1;caddial;gestern 14:09;18 Min", "PROJEKT;2;caddial2;am 16. Nov;9 Min")
	f.WriteString(s[20:])
	f.Close()
	soll("PROJEKTE;3;8 Min", "PROJEKT;0;Mein Titel;heute 14:43;8 Min", "PROJEKT;1;caddial;gestern 14:09;18 Min", "PROJEKT;2;caddial2;am 16. Nov;9 Min")
	p.Chats["hallo"] = &projekt{Name: "Hallo", Zuletzt: jetzt.Unix() - 200, Sek: 900}
	if z := p.zeilen(jetzt); len(z) != 5 || !strings.Contains(z[1], "Hallo") {
		t.Error("Gruss zaehlt, solange er frisch ist:", z)
	}
	p.Chats["hallo"].Zuletzt -= 100 // danach nicht mehr
	if z := p.zeilen(jetzt); len(z) != 4 {
		t.Error("alter Gruss:", z)
	}
	delete(p.Chats, "hallo")
	// Speichern und wieder laden. Claude Code loescht alte Mitschriften, die Liste behaelt sie.
	if err := p.speichere(); err != nil {
		t.Fatal(err)
	}
	b, _ := os.ReadFile(p.datei)
	if strings.Contains(string(b), "geheim") {
		t.Error("Inhalt gespeichert")
	}
	if st, _ := os.Stat(p.datei); os.PathSeparator == '/' && st.Mode().Perm() != 0o600 {
		t.Error("Rechte", st.Mode())
	}
	os.Remove(datei("c"))
	q := neuesP(t)
	q.datei, q.quelle = p.datei, p.quelle
	if err := ladeAus(q); err != nil {
		t.Fatal(err)
	}
	p = q
	soll("PROJEKTE;3;8 Min", "PROJEKT;0;Mein Titel;heute 14:43;8 Min", "PROJEKT;1;caddial;gestern 14:09;18 Min", "PROJEKT;2;caddial2;am 16. Nov;9 Min")
	// Dasselbe Gespraech auch als Fenster: nicht doppelt zaehlen
	p.Chats["mein titel"] = &projekt{Name: "Mein Titel", Zuletzt: jetzt.Unix() - 60, Sek: 120, Tag: "2026-12-26", TagSek: 120}
	soll("PROJEKTE;3;8 Min", "PROJEKT;0;Mein Titel;gerade eben;8 Min", "PROJEKT;1;caddial;gestern 14:09;18 Min", "PROJEKT;2;caddial2;am 16. Nov;9 Min")
	// Leeren
	os.WriteFile(p.datei+".leeren", nil, 0o600)
	p.leereAufWunsch(jetzt)
	soll("PROJEKTE;0;")
	jetzt = jetzt.Add(time.Hour)
	z("f", "user", "/home/nutzer/caddial", 9*time.Minute)
	z("f", "assistant", "/home/nutzer/caddial", 5*time.Minute)
	soll("PROJEKTE;1;4 Min", "PROJEKT;0;caddial;heute 15:55;4 Min")
}

func TestVieleProjekte(t *testing.T) {
	p := neuesP(t)
	jetzt := time.Now()
	for i := 0; i < 50; i++ {
		n := fmt.Sprintf("Ein sehr langer Name fuer ein Projekt mit der Nummer %d", i)
		if i == 7 {
			n = strings.Repeat("ß", 60)
		}
		p.Chats[fmt.Sprint(i, n)] = &projekt{Name: fmt.Sprint(i, n), Zuletzt: jetzt.Unix() - int64(i*90000), Sek: 1e6}
	}
	z := p.zeilen(jetzt)
	if len(z) != projekteMax+1 || !strings.HasPrefix(z[0], "PROJEKTE\t30\t") {
		t.Fatal(len(z), z[0])
	}
	for _, s := range z {
		if len(s) > 110 || strings.Count(s, "\t") != 2 && strings.Count(s, "\t") != 4 {
			t.Errorf("%d %q", len(s), s)
		}
	}
}

func TestMerke(t *testing.T) {
	p := neuesP(t)
	jetzt := time.Date(2026, 12, 26, 15, 0, 0, 0, time.Local)
	chat := Fenster{"com.anthropic.Claude", "Tasse — Claude"}
	lauf := func(f Fenster, dauer time.Duration) {
		for ende := jetzt.Add(dauer); jetzt.Before(ende); jetzt = jetzt.Add(400 * time.Millisecond) {
			p.ruheUm = jetzt // die Abfrage selbst wird hier nicht geprueft
			p.merke(f, jetzt)
		}
	}
	sek := func() int64 {
		if c := p.Chats["tasse"]; c != nil {
			return c.Sek
		}
		return -1
	}
	p.ruheBekannt = true
	lauf(chat, 100*time.Second)
	if s := sek(); s < 96 || s > 100 {
		t.Error("100 s:", s)
	}
	a := sek()
	lauf(Fenster{"gedit", "x"}, 50*time.Second)
	jetzt = jetzt.Add(3 * time.Hour) // Ruhezustand
	lauf(chat, 2*time.Second)
	if s := sek(); s < a || s > a+3 {
		t.Error("andere Fenster und Ruhezustand zaehlen nicht:", s-a)
	}
	a = sek()
	p.ruhe = 6 * time.Minute
	lauf(chat, time.Minute)
	if sek() != a {
		t.Error("niemand da:", sek()-a)
	}
	p.ruheBekannt, p.ruhe = false, 0
	lauf(Fenster{}, time.Second)
	a = sek()
	lauf(chat, time.Hour)
	if s := sek() - a; s < 1780 || s > 1800 {
		t.Error("ohne Auskunft hoechstens 30 Minuten am Stueck:", s)
	}
}

func TestTexte(t *testing.T) {
	for s, soll := range map[int64]string{0: "unter 1 Min", 29: "unter 1 Min", 60: "1 Min", 3570: "1 Std", 3600: "1 Std", 3900: "1 Std 5 Min", 7199: "2 Std", 360000: "100 Std"} {
		if ist := dauerText(s); ist != soll {
			t.Errorf("%d: %q", s, ist)
		}
	}
	jetzt := time.Date(2027, 1, 1, 0, 5, 0, 0, time.Local)
	for vor, soll := range map[time.Duration]string{time.Minute: "gerade eben", 4 * time.Minute: "heute 00:01", 10 * time.Minute: "gestern 23:55", 48 * time.Hour: "am 30.12.2026"} {
		if ist := wannText(jetzt.Add(-vor).Unix(), jetzt); ist != soll {
			t.Errorf("%v: %q", vor, ist)
		}
	}
}
