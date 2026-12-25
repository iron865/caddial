package main

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"net/url"
	"os"
	"path"
	"path/filepath"
	"runtime"
	"strconv"
	"strings"
	"time"
)

// Claude Code ruft bei jedem Schritt "caddial-auto claude" auf. Dieser Aufruf haengt
// nur eine Zeile an eine Datei je Sitzung an. Das laufende caddial-auto liest sie und
// schickt den Stand per USB an das Geraet. Nichts davon geht ins Internet.

// Nur Ereignisse, die auch aeltere Fassungen von Claude Code kennen: Bei einem
// unbekannten Namen koennten sie die ganze Einstellungsdatei ablehnen.
var ereignisse = []string{"UserPromptSubmit", "PreToolUse", "PostToolUse", "Notification", "Stop", "SessionEnd"}

type hookEingabe struct {
	Sitzung    string `json:"session_id"`
	Mitschrift string `json:"transcript_path"`
	Ordner     string `json:"cwd"`
	Ereignis   string `json:"hook_event_name"`
	Art        string `json:"notification_type"`
	Werkzeug   string `json:"tool_name"`
	Angaben    struct {
		Datei        string `json:"file_path"`
		Heft         string `json:"notebook_path"`
		Befehl       string `json:"command"`
		Beschreibung string `json:"description"`
		Adresse      string `json:"url"`
		Suche        string `json:"query"`
	} `json:"tool_input"`
}

// deute uebersetzt ein Ereignis in Zustand und Text fuer das Geraet. "" = nichts melden.
func deute(e hookEingabe) (zustand, text string) {
	switch e.Ereignis {
	case "UserPromptSubmit", "PostToolUse":
		return "D", ""
	case "Stop":
		return "F", letzterTeil(e.Ordner)
	case "Notification":
		switch e.Art {
		case "permission_prompt":
			return "Q", "Erlaubnis noetig"
		case "elicitation_dialog", "elicitation_url_dialog", "agent_needs_input":
			return "Q", "Frage an dich"
		}
		return "", ""
	case "PreToolUse":
	default:
		return "", ""
	}
	a := e.Angaben
	switch e.Werkzeug {
	case "Read":
		return "L", letzterTeil(a.Datei)
	case "Edit", "Write", "MultiEdit", "NotebookEdit":
		return "E", letzterTeil(a.Datei + a.Heft)
	case "Glob", "Grep", "LSP", "ToolSearch":
		return "S", "in Dateien"
	case "WebSearch":
		return "S", a.Suche
	case "WebFetch":
		if u, err := url.Parse(a.Adresse); err == nil {
			return "S", u.Hostname()
		}
		return "S", "im Internet"
	case "Agent", "Task", "Workflow":
		return "A", a.Beschreibung
	case "AskUserQuestion", "ExitPlanMode":
		return "Q", "Frage an dich"
	case "Bash", "PowerShell":
		if a.Beschreibung != "" {
			return "C", a.Beschreibung
		}
		// Nur der Name des Befehls: Dahinter koennen Passwoerter stehen
		if f := strings.Fields(a.Befehl); len(f) > 0 && !strings.Contains(f[0], "=") {
			return "C", letzterTeil(f[0])
		}
		return "C", "Befehl"
	case "TodoWrite", "TaskCreate", "TaskUpdate", "TaskList", "TaskGet", "EnterPlanMode":
		return "D", "Plan"
	}
	if t := strings.Split(e.Werkzeug, "__"); len(t) > 2 && t[0] == "mcp" { // mcp__server__werkzeug
		return "C", strings.ReplaceAll(t[1], "_", " ")
	}
	return "C", e.Werkzeug
}

func letzterTeil(p string) string {
	p = path.Base(strings.ReplaceAll(p, `\`, "/"))
	if p == "." || p == "/" {
		return ""
	}
	return p
}

// schlicht: Die Schrift auf dem Geraet kennt keine Umlaute.
func schlicht(s string) string {
	s = strings.NewReplacer("ä", "ae", "ö", "oe", "ü", "ue", "Ä", "Ae", "Ö", "Oe", "Ü", "Ue", "ß", "ss",
		"é", "e", "è", "e", "à", "a", "–", "-", "—", "-", "„", "\"", "“", "\"", "’", "'").Replace(s)
	s = strings.Map(func(r rune) rune {
		if r == '\n' || r == '\t' || r == '\r' {
			return ' '
		}
		if r < 32 || r > 126 {
			return -1
		}
		return r
	}, s)
	s = strings.Join(strings.Fields(s), " ")
	if len(s) > 50 {
		s = s[:50]
	}
	return s
}

func claudeOrdner() string {
	c, err := os.UserCacheDir()
	if err != nil {
		c = os.TempDir()
	}
	return filepath.Join(c, "caddial-claude")
}

// claudeEreignis wird von Claude Code aufgerufen. Es darf nie etwas ausgeben und nie
// scheitern, sonst koennte es Claude Code stoeren.
func claudeEreignis(eingabe io.Reader, ordner string, jetzt time.Time) {
	defer func() { recover() }()
	var e hookEingabe
	if json.NewDecoder(io.LimitReader(eingabe, 64<<20)).Decode(&e) != nil {
		return
	}
	name := strings.Map(func(r rune) rune {
		if r >= 'a' && r <= 'z' || r >= 'A' && r <= 'Z' || r >= '0' && r <= '9' || r == '-' {
			return r
		}
		return -1
	}, e.Sitzung)
	if name == "" || len(name) > 100 {
		return
	}
	datei := filepath.Join(ordner, name)
	if e.Ereignis == "SessionEnd" {
		b, _ := os.ReadFile(datei)
		if s, _ := leseSitzung(string(b)); s.zustand != "F" { // "Fertig" soll noch zu sehen sein
			os.Remove(datei)
		}
		return
	}
	zustand, text := deute(e)
	if zustand == "" {
		return
	}
	modus := os.O_WRONLY | os.O_CREATE | os.O_APPEND
	if e.Ereignis == "UserPromptSubmit" { // neuer Auftrag: Uhr und Schritte beginnen von vorn
		modus = os.O_WRONLY | os.O_CREATE | os.O_TRUNC
	}
	if os.MkdirAll(ordner, 0o700) != nil {
		return
	}
	f, err := os.OpenFile(datei, modus, 0o600)
	if err != nil {
		return
	}
	defer f.Close()
	zeile := fmt.Sprintf("%d\t%s\t%s\t%s\n", jetzt.Unix(), zustand, e.Ereignis, schlicht(text))
	if e.Ereignis == "UserPromptSubmit" {
		zeile = "#\t" + e.Mitschrift + "\n" + zeile
	}
	f.WriteString(zeile) // ein einziger Schreibvorgang, damit gleichzeitige Aufrufe sich nicht mischen
}

type sitzung struct {
	zustand, text, mitschrift string
	beginn, zuletzt           int64
	schritte                  int
	werkzeug, werkzeugText    string // letzter Schritt und wann er begann
	werkzeugUm                int64
	imWerkzeug                bool
}

func leseSitzung(inhalt string) (s sitzung, ok bool) {
	for _, z := range strings.Split(inhalt, "\n") {
		t := strings.SplitN(z, "\t", 4)
		if t[0] == "#" && len(t) > 1 {
			s.mitschrift = strings.TrimPrefix(z, "#\t")
			continue
		}
		if len(t) != 4 {
			continue
		}
		zeit, err := strconv.ParseInt(t[0], 10, 64)
		if err != nil {
			continue
		}
		if s.beginn == 0 {
			s.beginn = zeit
		}
		s.zuletzt, s.zustand, s.text = zeit, t[1], t[3]
		s.imWerkzeug = t[2] == "PreToolUse" || s.imWerkzeug && t[2] == "PostToolUse"
		if t[2] == "PreToolUse" {
			s.schritte++
			s.werkzeug, s.werkzeugText, s.werkzeugUm = t[1], t[3], zeit
		}
	}
	return s, s.beginn != 0
}

func arbeitet(zustand string) bool { return zustand != "" && strings.Contains("DLECSA", zustand) }

// claudeStand sucht die Sitzung aus, die gerade am wichtigsten ist, und liefert die
// Meldung fuer das Geraet: Zustand, Sekunden, Schritte und Text.
func claudeStand(ordner string, jetzt time.Time) (zustand string, sek int64, schritte int, text string) {
	zustand = "B"
	rang, neueste := 0, int64(0)
	dateien, _ := os.ReadDir(ordner)
	for _, d := range dateien {
		datei := filepath.Join(ordner, d.Name())
		info, err := d.Info()
		if err != nil || !info.Mode().IsRegular() {
			continue
		}
		if jetzt.Sub(info.ModTime()) > 48*time.Hour { // laengst beendet
			os.Remove(datei)
			continue
		}
		b, err := os.ReadFile(datei)
		if err != nil {
			continue
		}
		s, ok := leseSitzung(string(b))
		if !ok {
			continue
		}
		if s.zustand == "D" && s.imWerkzeug && arbeitet(s.werkzeug) && jetzt.Unix()-s.werkzeugUm < 2 {
			s.zustand, s.text = s.werkzeug, s.werkzeugText // kurze Schritte wenigstens 2 s zeigen
		}
		alter := jetzt.Unix() - s.zuletzt
		r := 0
		switch {
		case (s.zustand == "Q" || arbeitet(s.zustand)) && abgebrochen(s.mitschrift, s.zuletzt):
		case s.zustand == "Q" && alter < 2*3600:
			r = 3
		case arbeitet(s.zustand) && alter < 15*60: // laenger ohne Meldung: vermutlich beendet
			r = 2
		case s.zustand == "F" && alter < 10*60:
			r = 1
		}
		if r == 0 || r < rang || r == rang && s.zuletzt < neueste {
			continue
		}
		rang, neueste = r, s.zuletzt
		zustand, schritte, text = s.zustand, s.schritte, s.text
		sek = jetzt.Unix() - s.beginn
		if s.zustand == "F" {
			sek = s.zuletzt - s.beginn
		}
	}
	return
}

// abgebrochen: Druckt man Esc, meldet Claude Code kein Ende. Es steht aber in der Mitschrift.
func abgebrochen(mitschrift string, zuletzt int64) bool {
	f, err := os.Open(mitschrift)
	if err != nil {
		return false
	}
	defer f.Close()
	info, err := f.Stat()
	if err != nil || info.ModTime().Unix() < zuletzt {
		return false
	}
	if n := info.Size() - 8192; n > 0 {
		f.Seek(n, io.SeekStart)
	}
	b, _ := io.ReadAll(io.LimitReader(f, 16384))
	zeilen := bytes.Split(bytes.TrimSpace(b), []byte("\n"))
	for i := len(zeilen) - 1; i >= 0; i-- {
		var z struct {
			Typ  string          `json:"type"`
			Zeit time.Time       `json:"timestamp"`
			Msg  json.RawMessage `json:"message"`
		}
		if json.Unmarshal(zeilen[i], &z) != nil || z.Typ != "user" && z.Typ != "assistant" {
			continue
		}
		return z.Typ == "user" && z.Zeit.Unix() >= zuletzt && bytes.Contains(z.Msg, []byte("[Request interrupted by user"))
	}
	return false
}

// ---------- Eintragen in Claude Code ----------

func claudeEinstellungen() string {
	if d := os.Getenv("CLAUDE_CONFIG_DIR"); d != "" {
		return filepath.Join(d, "settings.json")
	}
	h, _ := os.UserHomeDir()
	return filepath.Join(h, ".claude", "settings.json")
}

func hookEintrag(prog string) json.RawMessage {
	h := map[string]any{"type": "command", "timeout": 5}
	if runtime.GOOS == "windows" { // ohne Umweg ueber Git Bash oder PowerShell
		h["command"], h["args"] = prog, []string{"claude"}
	} else {
		h["command"] = "'" + strings.ReplaceAll(prog, "'", `'\''`) + "' claude"
	}
	return kodiere(map[string]any{"hooks": []any{h}})
}

func kodiere(v any) json.RawMessage {
	var b bytes.Buffer
	k := json.NewEncoder(&b)
	k.SetEscapeHTML(false)
	k.Encode(v)
	return bytes.TrimSpace(b.Bytes())
}

// aendereHooks traegt unsere Aufrufe ein (prog != "") oder entfernt sie. Alles andere bleibt stehen.
func aendereHooks(alt []byte, prog string) ([]byte, error) {
	alles := map[string]json.RawMessage{}
	if len(bytes.TrimSpace(alt)) > 0 {
		if err := json.Unmarshal(alt, &alles); err != nil {
			return nil, err
		}
	}
	hooks := map[string]json.RawMessage{}
	if h := alles["hooks"]; h != nil {
		if err := json.Unmarshal(h, &hooks); err != nil {
			return nil, err
		}
	}
	for name, roh := range hooks {
		var gruppen, bleibt []json.RawMessage
		if json.Unmarshal(roh, &gruppen) != nil {
			continue
		}
		for _, g := range gruppen {
			var k struct {
				Hooks []struct {
					Command string `json:"command"`
				} `json:"hooks"`
			}
			if json.Unmarshal(g, &k) == nil && len(k.Hooks) == 1 && strings.Contains(k.Hooks[0].Command, "caddial-auto") {
				continue
			}
			bleibt = append(bleibt, g)
		}
		if len(bleibt) == len(gruppen) {
			continue
		}
		if len(bleibt) == 0 {
			delete(hooks, name)
		} else {
			hooks[name] = kodiere(bleibt)
		}
	}
	if prog != "" {
		for _, name := range ereignisse {
			var gruppen []json.RawMessage
			if roh := hooks[name]; roh != nil {
				if err := json.Unmarshal(roh, &gruppen); err != nil {
					return nil, err
				}
			}
			hooks[name] = kodiere(append(gruppen, hookEintrag(prog)))
		}
	}
	if len(hooks) > 0 {
		alles["hooks"] = kodiere(hooks)
	} else {
		delete(alles, "hooks")
	}
	var b bytes.Buffer
	if err := json.Indent(&b, kodiere(alles), "", "  "); err != nil {
		return nil, err
	}
	b.WriteByte('\n')
	return b.Bytes(), nil
}

var errKeinClaude = errors.New("Claude Code ist hier nicht eingerichtet")

func claudeEintragen(prog string) error {
	datei := claudeEinstellungen()
	if _, err := os.Stat(filepath.Dir(datei)); err != nil {
		return errKeinClaude
	}
	if echt, err := filepath.EvalSymlinks(datei); err == nil {
		datei = echt
	}
	rechte := os.FileMode(0o600)
	alt, err := os.ReadFile(datei)
	if err == nil {
		if i, err := os.Stat(datei); err == nil {
			rechte = i.Mode().Perm()
		}
	} else if !os.IsNotExist(err) {
		return err
	} else if prog == "" {
		return nil
	}
	neu, err := aendereHooks(alt, prog)
	if err != nil {
		return fmt.Errorf("%s ist nicht lesbar, nichts geaendert: %w", datei, err)
	}
	if bytes.Equal(alt, neu) {
		return nil
	}
	if sicher := datei + ".vor-caddial"; alt != nil && prog != "" {
		if _, err := os.Stat(sicher); os.IsNotExist(err) {
			if err := os.WriteFile(sicher, alt, rechte); err != nil {
				return err
			}
		}
	}
	if err := os.WriteFile(datei+".neu", neu, rechte); err != nil {
		return err
	}
	return os.Rename(datei+".neu", datei)
}
