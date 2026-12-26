#!/usr/bin/env bash
# Prueft CadDial (ab 1.4) mit Claude-Anzeige (Linux) und zeigt danach alle Bilder einmal.
# Aufruf:  bash test.sh
P="$HOME/.local/bin/caddial-auto"
ok()   { echo "  OK      $1"; }
nein() { echo "  FEHLT   $1"; echo "          -> $2"; FEHLER=1; }
FEHLER=0

echo "CadDial-Test"
if [ -x "$P" ]; then ok "Hilfsprogramm ist da"
else nein "Hilfsprogramm" "Bitte install.sh noch einmal starten und bei 'Hilfsprogramm einrichten?' j druecken."; exit 1; fi

if pgrep -x caddial-auto >/dev/null; then ok "Hilfsprogramm laeuft"
else nein "Hilfsprogramm laeuft nicht" "Einmal ab- und wieder anmelden."; fi

shopt -s nullglob
G=(/dev/serial/by-id/usb-*CadDial*)
if [ "${#G[@]}" -eq 0 ]; then
  nein "CrowPanel mit CadDial" "Kabel pruefen. Ist es ausgeschaltet, den Knopf druecken. Sonst install.sh starten."
elif [ ! -w "${G[0]}" ]; then
  nein "Berechtigung fuer den Anschluss" "sudo usermod -aG dialout $USER   danach ab- und wieder anmelden"
else
  for _ in 1 2 3; do
    A="$(timeout 3 "$P" test 2>/dev/null | grep -o 'CadDial [0-9.]*' | head -n 1)"
    [ -n "$A" ] && break
  done
  case "$A" in
    "") nein "Das Geraet antwortet nicht" "Kabel ab- und anstecken und noch einmal testen." ;;
    "CadDial 1.0."*|"CadDial 1.1."*|"CadDial 1.2."*|"CadDial 1.3."*) nein "Auf dem Geraet ist noch $A" "install.sh aus dem neuen Paket starten." ;;
    *) ok "Geraet antwortet: $A" ;;
  esac
fi

S="${CLAUDE_CONFIG_DIR:-$HOME/.claude}/settings.json"
if grep -q "caddial-auto" "$S" 2>/dev/null; then ok "In Claude Code eingetragen"
else nein "Eintrag in Claude Code" "Claude Code einmal starten und schliessen, dann: $P install"; fi

[ "$FEHLER" = 0 ] || { echo; echo "Bitte erst beheben, was oben fehlt, dann noch einmal testen."; exit 1; }

echo
read -r -p "Tippe jetzt 3-mal schnell in die Mitte vom Display. Ist der Roboter da, druecke Enter. "
schritt() { # Ereignis, Werkzeug, Angaben, was zu sehen sein soll
  echo "  Display zeigt: $4"
  printf '{"session_id":"caddial-test","cwd":"/Test bestanden","hook_event_name":"%s","tool_name":"%s","notification_type":"%s","tool_input":{%s}}' \
    "$1" "$2" "$2" "$3" | "$P" claude
  sleep 5
}
schritt UserPromptSubmit "" ""                                    "Denkt nach"
schritt PreToolUse Read '"file_path":"/x/Gehaeuse.step"'          "Liest, Gehaeuse.step"
schritt PreToolUse WebSearch '"query":"Schrauben M3"'             "Sucht, Schrauben M3"
schritt PreToolUse Edit '"file_path":"/x/Deckel.scad"'            "Schreibt, Deckel.scad"
schritt PreToolUse Bash '"description":"Modell berechnen"'        "Fuehrt aus, Modell berechnen"
schritt PreToolUse Agent '"description":"Masse pruefen"'          "Schickt Helfer, Masse pruefen"
schritt Notification permission_prompt ""                         "Wartet auf dich (Lichtring blinkt)"
schritt Stop "" ""                                                "Fertig, Test bestanden"
printf '{"session_id":"caddial-test","hook_event_name":"UserPromptSubmit"}' | "$P" claude
printf '{"session_id":"caddial-test","hook_event_name":"SessionEnd"}' | "$P" claude
echo
echo "Fertig. Hat das Display alles so gezeigt? Dann tippe wieder 3-mal, und du bist zurueck."
