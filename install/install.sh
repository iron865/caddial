#!/usr/bin/env bash
# CadDial installieren (Linux und macOS). Aufruf:  bash install.sh
set -euo pipefail

VER=v5.7.0
DIR="$(cd "$(dirname "$0")" && pwd)"
DOCS="$DIR/../docs"
CACHE="${XDG_CACHE_HOME:-$HOME/.cache}/caddial"

stop() { printf '\nFehler: %s\n' "$1" >&2; exit 1; }
[ -f "$DOCS/caddial.bin" ] && [ -f "$DOCS/caddial-start.bin" ] || stop "caddial.bin fehlt. Bitte das ganze Projekt herunterladen und entpacken."

case "$(uname -s)-$(uname -m)" in
  Linux-x86_64)          A=linux-amd64;   H=f35ac7ab299b1fcdcf2a583ef447705dcc2409c48ecf34178bb30587253b042b ;;
  Linux-aarch64)         A=linux-aarch64; H=fdfca2b662987d76c0c22acee8ef0f07cb57e2e3a54d374cf17409bc14778e07 ;;
  Darwin-arm64)          A=macos-arm64;   H=91ed98320f1f591ba9c2895bf3b85bdda1a64542447fc314547dbd67cd43623c ;;
  Darwin-x86_64)         A=macos-amd64;   H=a4774eb68d458e8159e3035fd0c4a18542b7fca5bd06482cf258b33f587a77a9 ;;
  *) stop "Dieses System wird nicht unterstuetzt: $(uname -s) $(uname -m)" ;;
esac

# Flashprogramm von Espressif einmalig laden und pruefen
TOOL="$CACHE/$VER/esptool-$A/esptool"
if [ ! -x "$TOOL" ]; then
  echo "Lade das Flashprogramm von Espressif ..."
  mkdir -p "$CACHE/$VER"
  TGZ="$CACHE/esptool-$A.tar.gz"
  curl -fL --progress-bar -o "$TGZ" "https://github.com/espressif/esptool/releases/download/$VER/esptool-$VER-$A.tar.gz" \
    || stop "Download fehlgeschlagen. Besteht eine Internetverbindung?"
  if command -v sha256sum >/dev/null; then S=$(sha256sum "$TGZ"); else S=$(shasum -a 256 "$TGZ"); fi
  [ "${S%% *}" = "$H" ] || { rm -f "$TGZ"; stop "Die heruntergeladene Datei ist beschaedigt. Bitte noch einmal starten."; }
  tar xzf "$TGZ" -C "$CACHE/$VER" && rm -f "$TGZ"
  chmod +x "$TOOL"
fi

ports() {
  shopt -s nullglob
  if [ "$(uname -s)" = Darwin ]; then PORTS=(/dev/cu.usbmodem*); else PORTS=(/dev/serial/by-id/usb-Espressif*); fi
  shopt -u nullglob
}
ports
if [ "${#PORTS[@]}" -eq 0 ]; then
  stop "Kein CrowPanel gefunden. USB-Kabel pruefen (es muss ein Datenkabel sein).
Hilft das nicht: BOOT gedrueckt halten, kurz RESET druecken, BOOT loslassen, neu starten."
fi
[ "${#PORTS[@]}" -eq 1 ] || stop "Mehrere passende Geraete gefunden. Bitte nur das CrowPanel angesteckt lassen."
PORT="${PORTS[0]}"
[ -w "$PORT" ] || stop "Keine Berechtigung fuer $PORT. Einmalig ausfuehren, dann ab- und wieder anmelden:
  sudo usermod -aG dialout $USER     (Arch Linux: uucp statt dialout)"

echo
echo "Gefunden: $PORT"
echo "Die bisherige Software auf diesem Geraet wird ueberschrieben."
read -r -p "Ist das dein CrowPanel 1.46\"? [j/N] " OK
[[ "$OK" =~ ^[jJyY] ]] || { echo "Abgebrochen, nichts geaendert."; exit 0; }
read -r -p "Vorher eine Sicherung anlegen? Dauert etwa 2 Minuten. [J/n] " SAVE

# Laeuft schon CadDial, das Geraet in den Installationsmodus schicken
case "$PORT" in
  *JTAG*) ;;
  *)
    if [ "$(uname -s)" = Darwin ]; then stty -f "$PORT" 1200 2>/dev/null || true
    else stty -F "$PORT" 1200 2>/dev/null || true; fi
    sleep 4; ports
    [ "${#PORTS[@]}" -eq 1 ] || stop "Geraet nicht wiedergefunden. Kabel neu einstecken und noch einmal starten."
    PORT="${PORTS[0]}" ;;
esac

if [[ ! "$SAVE" =~ ^[nN] ]]; then
  OUT="$DIR/backup_$(date +%Y%m%d_%H%M%S).bin"
  "$TOOL" --chip esp32s3 --port "$PORT" --after no-reset read-flash 0 0x1000000 "$OUT" \
    || stop "Sicherung fehlgeschlagen, nichts geaendert."
  echo "Sicherung: $OUT"
fi

# Der Bereich dazwischen (0x9000) enthaelt die Einstellungen und bleibt erhalten.
"$TOOL" --chip esp32s3 --port "$PORT" --after hard-reset write-flash 0x0 "$DOCS/caddial-start.bin" 0xe000 "$DOCS/caddial.bin" \
  || stop "Aufspielen fehlgeschlagen. BOOT halten, kurz RESET druecken, BOOT loslassen und noch einmal starten."
echo
echo "Fertig! Auf dem Display steht jetzt SolidCraft. Bleibt es dunkel, das Kabel einmal ab- und anstecken."

# Freiwillig: Hilfsprogramm fuer die Automatik und die Claude-Anzeige
case "$A" in
  linux-amd64) H=linux-amd64 ;; linux-aarch64) H=linux-arm64 ;;
  macos-arm64) H=darwin-arm64 ;; *) H=darwin-amd64 ;;
esac
[ -f "$DOCS/auto/caddial-auto-$H" ] || exit 0
echo
echo "Das kleine Hilfsprogramm schaltet CadDial auf das offene Programm um und zeigt,"
echo "was Claude Code gerade macht. Dafuer traegt es sich auch bei Claude Code ein."
read -r -p "Hilfsprogramm einrichten? [J/n] " HELP
[[ "$HELP" =~ ^[nN] ]] && exit 0
TMP="$(mktemp -d)"
cat "$DOCS/auto/caddial-auto-$H" > "$TMP/caddial-auto"
chmod +x "$TMP/caddial-auto"
"$TMP/caddial-auto" install
