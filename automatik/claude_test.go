package main

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"reflect"
	"strings"
	"testing"
	"time"
)

func TestClaudeStand(t *testing.T) {
	d := filepath.Join(t.TempDir(), "x")
	t0 := time.Now().Truncate(time.Second)
	mit := filepath.Join(t.TempDir(), "mitschrift.jsonl")
	ruf := func(sek int, sitzung, ereignis, rest string) {
		if rest != "" {
			rest = "," + rest
		}
		m, _ := json.Marshal(mit)
		claudeEreignis(strings.NewReader(fmt.Sprintf(`{"session_id":%q,"transcript_path":%s,"cwd":"/home/nutzer/Projekt","hook_event_name":%q%s}`, sitzung, m, ereignis, rest)), d, t0.Add(time.Duration(sek)*time.Second))
	}
	soll := func(sek int, s string) {
		t.Helper()
		z, a, b, x := claudeStand(d, t0.Add(time.Duration(sek)*time.Second))
		if ist := strings.TrimSpace(fmt.Sprintf("%s %d %d %s", z, a, b, x)); ist != s {
			t.Errorf("nach %d s: %q statt %q", sek, ist, s)
		}
	}
	soll(0, "B 0 0")
	ruf(0, "a-1", "UserPromptSubmit", "")
	soll(3, "D 3 0")
	ruf(4, "a-1", "PreToolUse", `"tool_name":"Read","tool_input":{"file_path":"/x/Gehäuse.scad"}`)
	soll(5, "L 5 1 Gehaeuse.scad")
	ruf(6, "a-1", "PostToolUse", `"tool_name":"Read","tool_input":{"file_path":"/x/y"},"tool_response":{"a":[1]}`)
	soll(5, "L 5 1 Gehaeuse.scad") // bleibt mindestens 2 s stehen
	soll(7, "D 7 1")
	ruf(8, "a-1", "PreToolUse", `"tool_name":"Bash","tool_input":{"command":"TOKEN=geheim curl x"}`)
	soll(8, "C 8 2 Befehl")
	ruf(9, "a-1", "PreToolUse", `"tool_name":"Bash","tool_input":{"command":"/usr/bin/curl -u geheim"}`)
	soll(9, "C 9 3 curl")
	ruf(10, "a-1", "Notification", `"notification_type":"permission_prompt"`)
	soll(10, "Q 10 3 Erlaubnis noetig")
	ruf(11, "b-2", "UserPromptSubmit", "")
	soll(12, "Q 12 3 Erlaubnis noetig") // Warten geht vor
	ruf(13, "a-1", "PostToolUse", "")
	ruf(14, "a-1", "Stop", "")
	soll(15, "D 4 0") // die zweite Sitzung arbeitet noch
	ruf(16, "b-2", "SessionEnd", "")
	soll(60, "F 14 3 Projekt")
	ruf(61, "a-1", "Notification", `"notification_type":"idle_prompt"`)
	soll(61, "F 14 3 Projekt")
	ruf(62, "a-1", "SessionEnd", "")
	soll(62, "F 14 3 Projekt")
	soll(14+601, "B 0 0")
	ruf(700, "a-1", "UserPromptSubmit", "")
	soll(701, "D 1 0")
	soll(700+901, "B 0 0")
	// Abbruch mit Esc
	os.WriteFile(mit, []byte(fmt.Sprintf(`{"type":"user","timestamp":%q,"message":{"role":"user","content":[{"type":"text","text":"[Request interrupted by user]"}]}}`+"\n"+`{"type":"mode"}`+"\n", t0.Add(703*time.Second).UTC().Format(time.RFC3339Nano))), 0o600)
	os.Chtimes(mit, t0.Add(703*time.Second), t0.Add(703*time.Second))
	soll(704, "B 0 0")
	ruf(710, "a-1", "UserPromptSubmit", "") // der naechste Auftrag gilt wieder
	soll(711, "D 1 0")
	// Muell stoert nicht
	ruf(712, "../../boese", "UserPromptSubmit", "")
	claudeEreignis(strings.NewReader("kein json"), d, t0)
	if _, err := os.Stat(filepath.Join(d, "boese")); err != nil {
		t.Error("Sitzungsname nicht gesaeubert")
	}
}

func TestSchlicht(t *testing.T) {
	if s := schlicht("Über\tGröße\n„x“ 😀"); s != `Ueber Groesse "x"` {
		t.Error(s)
	}
	if len(schlicht(strings.Repeat("ab", 90))) != 50 {
		t.Error("zu lang")
	}
}

func TestHooks(t *testing.T) {
	alt := `{"model":"opus","permissions":{"allow":["Bash(a && b > c)"]},"hooks":{"Stop":[{"hooks":[{"type":"command","command":"meins.sh"}]}],"SessionStart":[{"hooks":[{"type":"command","command":"x"}]}]}}`
	eins, err := aendereHooks([]byte(alt), "/home/nutzer/Mein Ordner/caddial-auto")
	if err != nil {
		t.Fatal(err)
	}
	if !strings.Contains(string(eins), "a && b > c") || !strings.Contains(string(eins), "meins.sh") {
		t.Error("fremde Eintraege veraendert:", string(eins))
	}
	zwei, _ := aendereHooks(eins, "/home/nutzer/Mein Ordner/caddial-auto")
	if string(eins) != string(zwei) {
		t.Error("zweites Einrichten aendert etwas")
	}
	if n := strings.Count(string(eins), "caddial-auto"); n != len(ereignisse) {
		t.Error("Anzahl", n)
	}
	weg, _ := aendereHooks(zwei, "")
	var a, b any
	json.Unmarshal([]byte(alt), &a)
	json.Unmarshal(weg, &b)
	if !reflect.DeepEqual(a, b) {
		t.Error("Entfernen stellt den alten Stand nicht her:", string(weg))
	}
	if _, err := aendereHooks([]byte(`{"a":1,}`), "x"); err == nil {
		t.Error("kaputte Datei muss abgelehnt werden")
	}
	leer, _ := aendereHooks(nil, "")
	if string(leer) != "{}\n" {
		t.Error(string(leer))
	}
}

func TestFassung(t *testing.T) {
	for s, soll := range map[string]bool{"CadDial 1.3.0 X": false, "CadDial 1.4.0 X": true, "CadDial 1.10.0 X": true, "CadDial 2.0.0 X": true, "": false} {
		if abFassung(s, 1, 4) != soll {
			t.Error(s)
		}
	}
}
