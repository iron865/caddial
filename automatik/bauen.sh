#!/usr/bin/env bash
# Baut das Hilfsprogramm fuer alle Systeme (braucht nur Go).
set -euo pipefail
cd "$(dirname "$0")"
go test .
cp web/tasten.html ../docs/tasten.html
export CGO_ENABLED=0
for z in linux/amd64 linux/arm64 darwin/amd64 darwin/arm64; do
  GOOS=${z%/*} GOARCH=${z#*/} go build -trimpath -ldflags="-s -w" -o "../docs/auto/caddial-auto-${z%/*}-${z#*/}" .
done
GOOS=windows GOARCH=amd64 go build -trimpath -ldflags="-s -w -H windowsgui" -o ../docs/auto/caddial-auto-windows.exe .
ls -la ../docs/auto
