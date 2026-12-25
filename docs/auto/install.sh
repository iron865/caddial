#!/usr/bin/env bash
# CadDial Automatik einrichten (Linux und macOS):
#   curl -fsSL https://iron865.github.io/caddial/auto/install.sh | bash
# Wieder entfernen:
#   curl -fsSL https://iron865.github.io/caddial/auto/install.sh | bash -s uninstall
set -euo pipefail

main() {
  local url="${CADDIAL_URL:-https://iron865.github.io/caddial/auto}" art
  case "$(uname -s)-$(uname -m)" in
    Linux-x86_64)  art=linux-amd64 ;;
    Linux-aarch64) art=linux-arm64 ;;
    Darwin-arm64)  art=darwin-arm64 ;;
    Darwin-x86_64) art=darwin-amd64 ;;
    *) echo "Dieses System wird nicht unterstuetzt: $(uname -s) $(uname -m)" >&2; exit 1 ;;
  esac
  tmp="$(mktemp -d)"
  trap 'rm -rf "$tmp"' EXIT
  curl -fsSL -o "$tmp/caddial-auto" "$url/caddial-auto-$art" || { echo "Download fehlgeschlagen. Besteht eine Internetverbindung?" >&2; exit 1; }
  chmod +x "$tmp/caddial-auto"
  "$tmp/caddial-auto" "${1:-install}"
}
main "$@"
