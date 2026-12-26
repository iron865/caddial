package main

import (
	"bufio"
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"time"
)

// Die Projekt-Uebersicht: woran mit Claude gearbeitet wurde, wann zuletzt und wie lange.
// Sie kommt aus zwei Quellen, beide nur auf diesem Computer:
//   - Mitschriften von Claude Code (~/.claude/projects): nur Titel, Ordner und Uhrzeiten
//   - Titel des Claude-Fensters, solange es vorne ist: so zaehlen auch Chats und
//     Aufgaben mit, die in der Cloud laufen

type projekt struct {
	Name    string `json:"name,omitempty"`
	Zuletzt int64  `json:"zuletzt"`
	Sek     int64  `json:"sek"`
	Tag     string `json:"tag,omitempty"` // letzter Tag und die Zeit an diesem Tag
	TagSek  int64  `json:"tagsek,omitempty"`
}

type mitschrift struct {
	projekt
	Ordner string `json:"ordner,omitempty"`
	Titel  string `json:"titel,omitempty"`
	Eigen  bool   `json:"eigen,omitempty"` // Titel stammt vom Benutzer oder der App
	Bis    int64  `json:"bis"`             // so weit ist die Datei gelesen
}

type projekte struct {
	Chats map[string]*projekt    `json:"chats"`
	Code  map[string]*mitschrift `json:"code"`
	Ab    int64                  `json:"ab,omitempty"` // aelteres wurde geleert

	datei, quelle, heim string
	neu                 bool // noch nicht gespeichert
	gespeichert         time.Time
	fenster             Fenster
	seit, tick, ruheUm  time.Time
	ruhe                time.Duration
	ruheBekannt         bool
}

const (
	pauseAb     = 10 * time.Minute // laengere Luecken in einer Mitschrift sind Pausen
	untaetigAb  = 5 * time.Minute
	projekteMax = 30
)

func projektdatei() string {
	d, err := os.UserConfigDir()
	if err != nil {
		d = os.TempDir()
	}
	return filepath.Join(d, "caddial", "projekte.json")
}

func ladeProjekte() *projekte {
	h, _ := os.UserHomeDir()
	p := &projekte{datei: projektdatei(), quelle: filepath.Join(filepath.Dir(claudeEinstellungen()), "projects"), heim: h}
	ladeAus(p)
	return p
}

func ladeAus(p *projekte) error {
	b, err := os.ReadFile(p.datei)
	if err == nil {
		err = json.Unmarshal(b, p)
	}
	p.pruefe()
	return err
}

func (p *projekte) pruefe() {
	if p.Chats == nil {
		p.Chats = map[string]*projekt{}
	}
	if p.Code == nil {
		p.Code = map[string]*mitschrift{}
	}
	for k, v := range p.Chats {
		if v == nil {
			delete(p.Chats, k)
		}
	}
	for k, v := range p.Code {
		if v == nil {
			delete(p.Code, k)
		}
	}
}

func (p *projekte) speichere() error {
	b, err := json.Marshal(p)
	if err != nil {
		return err
	}
	if err = os.MkdirAll(filepath.Dir(p.datei), 0o700); err != nil {
		return err
	}
	if err = os.WriteFile(p.datei+".neu", b, 0o600); err != nil {
		return err
	}
	p.neu, p.gespeichert = false, time.Now()
	return os.Rename(p.datei+".neu", p.datei)
}

func (p *projekt) zaehle(um time.Time, dauer time.Duration) {
	if tag := um.Local().Format("2006-01-02"); tag != p.Tag {
		p.Tag, p.TagSek = tag, 0
	}
	s := int64(dauer / time.Second)
	p.Sek += s
	p.TagSek += s
	if um.Unix() > p.Zuletzt {
		p.Zuletzt = um.Unix()
	}
}

// ---------- Quelle 1: Mitschriften von Claude Code ----------

func (p *projekte) lies() {
	dateien, _ := filepath.Glob(filepath.Join(p.quelle, "*", "*.jsonl"))
	for _, d := range dateien {
		st, err := os.Stat(d)
		if err != nil || !st.Mode().IsRegular() {
			continue
		}
		id := strings.TrimSuffix(filepath.Base(d), ".jsonl")
		m := p.Code[id]
		if m == nil || st.Size() < m.Bis { // neu oder neu geschrieben
			m = &mitschrift{}
			p.Code[id] = m
		}
		if st.Size() > m.Bis && m.liesWeiter(d) == nil {
			p.neu = true
		}
	}
}

// liesWeiter wertet nur aus, was seit dem letzten Mal dazugekommen ist.
func (m *mitschrift) liesWeiter(datei string) error {
	f, err := os.Open(datei)
	if err != nil {
		return err
	}
	defer f.Close()
	if _, err = f.Seek(m.Bis, io.SeekStart); err != nil {
		return err
	}
	r := bufio.NewReaderSize(f, 1<<16)
	for {
		zeile, err := r.ReadBytes('\n')
		if err == io.EOF {
			return nil // die letzte Zeile wird vielleicht gerade noch geschrieben
		}
		if err != nil {
			return err
		}
		m.Bis += int64(len(zeile))
		m.werteAus(zeile)
	}
}

func (m *mitschrift) werteAus(zeile []byte) {
	if !bytes.Contains(zeile, []byte(`"user"`)) && !bytes.Contains(zeile, []byte(`"assistant"`)) && !bytes.Contains(zeile, []byte(`-title"`)) {
		return
	}
	var e struct {
		Type, Timestamp, Cwd, AiTitle, CustomTitle string
		IsMeta                                     bool
	}
	if json.Unmarshal(zeile, &e) != nil {
		return
	}
	switch e.Type {
	case "custom-title":
		if e.CustomTitle != "" {
			m.Titel, m.Eigen = e.CustomTitle, true
		}
	case "ai-title":
		if e.AiTitle != "" && !m.Eigen {
			m.Titel = e.AiTitle
		}
	case "user", "assistant":
		if m.Ordner == "" {
			m.Ordner = e.Cwd
		}
		um, err := time.Parse(time.RFC3339, e.Timestamp)
		if err != nil || e.IsMeta {
			return
		}
		luecke := um.Sub(time.Unix(m.Zuletzt, 0))
		if m.Zuletzt == 0 || luecke < 0 || luecke > pauseAb {
			luecke = 0
		}
		m.zaehle(um, luecke)
	}
}

// Ordner, die kein eigenes Projekt sind: Dort zaehlt der Titel des Gespraechs.
var sammelordner = map[string]bool{
	"desktop": true, "schreibtisch": true, "downloads": true, "documents": true, "dokumente": true,
	"bilder": true, "pictures": true, "videos": true, "musik": true, "music": true, "library": true, "appdata": true,
}

func projektName(ordner, titel, heim string) string {
	if ordner == "" {
		return titel
	}
	if i := strings.Index(filepath.ToSlash(ordner), "/.claude/worktrees/"); i > 0 {
		ordner = ordner[:i]
	}
	ordner = filepath.Clean(ordner)
	for _, tmp := range []string{os.TempDir(), "/tmp", "/private/tmp"} {
		if r, err := filepath.Rel(tmp, ordner); err == nil && r != ".." && !strings.HasPrefix(r, ".."+string(filepath.Separator)) {
			return titel
		}
	}
	name := filepath.Base(ordner)
	if r, err := filepath.Rel(heim, ordner); err == nil && r != ".." && !strings.HasPrefix(r, ".."+string(filepath.Separator)) {
		teile := strings.Split(r, string(filepath.Separator))
		erster := strings.ToLower(teile[0])
		if strings.HasPrefix(erster, ".") || erster == "library" || erster == "appdata" || len(teile) == 1 && sammelordner[erster] {
			return titel
		}
	}
	if name == "." || name == string(filepath.Separator) {
		return titel
	}
	return name
}

// ---------- Quelle 2: das Claude-Fenster ----------

var chatFenster = regexp.MustCompile(`^(?:\(\d+\)\s*)?(.+?)\s+[-–—|·]\s+Claude(?:\s+[-–—|·]\s+.*)?$`)

// Titel von Seiten, die kein Gespraech sind
var keinChat = map[string]bool{
	"claude": true, "neuer chat": true, "new chat": true, "chats": true, "projekte": true, "projects": true, "artefakte": true,
	"artifacts": true, "einstellungen": true, "settings": true, "anmelden": true, "login": true, "sign in": true, "code": true,
	"cowork": true, "neue aufgabe": true, "new task": true, "aufgaben": true, "tasks": true, "start": true, "home": true,
	"unbenannt": true, "untitled": true, "neue sitzung": true, "new session": true, "zuletzt": true, "recents": true,
}

func chatTitel(f Fenster) string {
	if !strings.Contains(strings.ToLower(f.App), "claude") && !istBrowser(f.App) {
		return ""
	}
	m := chatFenster.FindStringSubmatch(strings.TrimSpace(f.Titel))
	if m == nil || keinChat[strings.ToLower(m[1])] {
		return ""
	}
	return m[1]
}

// merke zaehlt die Zeit, in der ein Gespraech vorne ist und jemand am Computer sitzt.
func (p *projekte) merke(f Fenster, jetzt time.Time) {
	dt := jetzt.Sub(p.tick)
	if f != p.fenster {
		p.fenster, p.seit = f, jetzt
	}
	name := chatTitel(f)
	if name == "" {
		p.tick = jetzt
		return
	}
	if dt < time.Second { // volle Sekunden sammeln
		return
	}
	p.tick = jetzt
	if dt > 5*time.Second { // vorher nichts gezaehlt oder im Ruhezustand
		dt = 0
	}
	if jetzt.Sub(p.ruheUm) > 15*time.Second {
		p.ruheUm = jetzt
		p.ruhe, p.ruheBekannt = untaetig()
	}
	if p.ruheBekannt && p.ruhe > untaetigAb || !p.ruheBekannt && jetzt.Sub(p.seit) > 30*time.Minute {
		return
	}
	k := schluessel(name)
	if k == "" {
		return
	}
	c := p.Chats[k]
	if c == nil {
		c = &projekt{Name: name}
		p.Chats[k] = c
	}
	c.zaehle(jetzt, dt.Truncate(time.Second))
	p.tick = jetzt.Add(-(dt - dt.Truncate(time.Second)))
	p.neu = true
}

func schluessel(name string) string { return strings.ToLower(schlicht(name)) }

// ---------- Die Liste ----------

// Gespraeche, die nur so heissen, zeigen spaeter nicht mehr, worum es ging
var nurGruss = map[string]bool{"hallo": true, "hallo claude": true, "hi": true, "hey": true, "moin": true, "guten morgen": true, "test": true}

type eintrag struct {
	projekt
	code, chat projekt
}

func (p *projekte) liste(jetzt time.Time) (alle []eintrag) {
	heute := jetzt.Local().Format("2006-01-02")
	nach := map[string]*eintrag{}
	nimm := func(name string, q projekt, chat bool) {
		k := schluessel(name)
		if k == "" || q.Zuletzt <= p.Ab {
			return
		}
		e := nach[k]
		if e == nil {
			e = &eintrag{}
			nach[k] = e
		}
		ziel := &e.code
		if chat {
			ziel = &e.chat
		}
		if q.Tag != heute {
			q.TagSek = 0
		}
		ziel.Sek += q.Sek
		ziel.TagSek += q.TagSek
		if q.Zuletzt >= e.Zuletzt {
			e.Zuletzt, e.Name = q.Zuletzt, name
		}
	}
	for _, m := range p.Code {
		nimm(projektName(m.Ordner, m.Titel, p.heim), m.projekt, false)
	}
	for _, c := range p.Chats {
		nimm(c.Name, *c, true)
	}
	for k, e := range nach {
		if nurGruss[k] && jetzt.Unix()-e.Zuletzt >= 300 {
			continue
		}
		// Dasselbe Gespraech kann in beiden Quellen stehen, dann zaehlt es nur einmal
		e.Sek, e.TagSek = max(e.code.Sek, e.chat.Sek), max(e.code.TagSek, e.chat.TagSek)
		if e.Sek >= 60 || jetzt.Unix()-e.Zuletzt < 300 { // ganz kurze Fragen sind kein Projekt
			alle = append(alle, *e)
		}
	}
	sort.Slice(alle, func(i, j int) bool {
		if alle[i].Zuletzt != alle[j].Zuletzt {
			return alle[i].Zuletzt > alle[j].Zuletzt
		}
		return alle[i].Name < alle[j].Name
	})
	return alle
}

// zeilen baut die Meldungen fuer das Geraet:
//
//	PROJEKTE <Anzahl> <Zeit heute>
//	PROJEKT <Nummer> <Name> <zuletzt> <Dauer>        getrennt durch Tabulatoren
func (p *projekte) zeilen(jetzt time.Time) []string {
	alle := p.liste(jetzt)
	var heute int64
	for _, e := range alle {
		heute += e.TagSek
	}
	if len(alle) > projekteMax {
		alle = alle[:projekteMax]
	}
	text := ""
	if heute >= 60 {
		text = dauerText(heute)
	}
	z := []string{fmt.Sprintf("PROJEKTE\t%d\t%s", len(alle), text)}
	for i, e := range alle {
		n := schlicht(e.Name)
		if len(n) > 40 {
			n = strings.TrimSpace(n[:40])
		}
		z = append(z, fmt.Sprintf("PROJEKT\t%d\t%s\t%s\t%s", i, n, wannText(e.Zuletzt, jetzt), dauerText(e.Sek)))
	}
	return z
}

func dauerText(sek int64) string {
	m := (sek + 30) / 60
	switch {
	case m < 1:
		return "unter 1 Min"
	case m < 60:
		return fmt.Sprintf("%d Min", m)
	case m%60 == 0:
		return fmt.Sprintf("%d Std", m/60)
	}
	return fmt.Sprintf("%d Std %d Min", m/60, m%60)
}

func wannText(um int64, jetzt time.Time) string {
	t := time.Unix(um, 0).In(jetzt.Location())
	tag := func(t time.Time) string { return t.Format("2006-01-02") }
	switch {
	case jetzt.Sub(t) < 3*time.Minute:
		return "gerade eben"
	case tag(t) == tag(jetzt):
		return "heute " + t.Format("15:04")
	case tag(t) == tag(jetzt.AddDate(0, 0, -1)):
		return "gestern " + t.Format("15:04")
	case t.Year() == jetzt.Year():
		monate := []string{"Jan", "Feb", "Maerz", "April", "Mai", "Juni", "Juli", "Aug", "Sept", "Okt", "Nov", "Dez"}
		return fmt.Sprintf("am %d. %s", t.Day(), monate[t.Month()-1])
	}
	return "am " + t.Format("02.01.2006")
}

// ---------- Leeren ----------
// Die laufende Automatik hat die Liste im Speicher. Darum bekommt sie nur einen Zettel.

func leerzettel() string { return projektdatei() + ".leeren" }

func (p *projekte) leereAufWunsch(jetzt time.Time) {
	if os.Remove(p.datei+".leeren") != nil {
		return
	}
	p.Ab, p.Chats = jetzt.Unix(), map[string]*projekt{}
	p.speichere()
}

// pflege speichert ab und zu und haelt die Datei klein.
func (p *projekte) pflege(jetzt time.Time) {
	p.leereAufWunsch(jetzt)
	if !p.neu || jetzt.Sub(p.gespeichert) < 30*time.Second {
		return
	}
	alt := jetzt.AddDate(-1, 0, 0).Unix()
	for k, c := range p.Chats {
		if c.Zuletzt < alt || c.Sek < 60 && jetzt.Unix()-c.Zuletzt > 3600 {
			delete(p.Chats, k)
		}
	}
	for k, m := range p.Code {
		if m.Zuletzt > 0 && m.Zuletzt < alt {
			if d, _ := filepath.Glob(filepath.Join(p.quelle, "*", k+".jsonl")); d == nil {
				delete(p.Code, k)
			}
		}
	}
	p.speichere()
}

func zeigeProjekte(leeren bool) error {
	if leeren {
		if _, err := os.Stat(projektdatei()); errors.Is(err, os.ErrNotExist) {
			melde("Die Liste ist schon leer.", false)
			return nil
		}
		if err := os.WriteFile(leerzettel(), nil, 0o600); err != nil {
			return err
		}
		melde("Die Projekt-Liste wird in ein paar Sekunden geleert. Deine Gespraeche bleiben erhalten.", false)
		return nil
	}
	p := ladeProjekte()
	p.lies()
	jetzt, text := time.Now(), ""
	for _, e := range p.liste(jetzt) {
		text += fmt.Sprintf("%-16s %-14s %s\n", wannText(e.Zuletzt, jetzt), dauerText(e.Sek), e.Name)
	}
	if text == "" {
		text = "Noch keine Projekte.\n"
	}
	melde(strings.TrimRight(text, "\n"), false)
	return nil
}

func entferneProjekte() {
	os.Remove(leerzettel())
	os.Remove(projektdatei())
	os.Remove(filepath.Dir(projektdatei())) // nur, wenn sonst nichts darin liegt
}
