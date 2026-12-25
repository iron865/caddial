# CadDial installieren (Windows). Bitte install.bat doppelklicken.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$ver  = 'v5.7.0'
$hash = 'c97911246149141eab535b3a6dd5367cd3c16ba17098bce27ac6af780708c9e9'
$bin  = Join-Path $PSScriptRoot '..\docs\caddial.bin'
$boot = Join-Path $PSScriptRoot '..\docs\caddial-start.bin'
$dir  = Join-Path $env:LOCALAPPDATA "CadDial\$ver"
$tool = Join-Path $dir 'esptool-windows-amd64\esptool.exe'

function Stop-Install($msg) { Write-Host "`nFehler: $msg" -ForegroundColor Red; exit 1 }

# Espressif-Geraete am USB: liefert Objekte mit Port und Jtag
function Get-Panel {
  @(Get-CimInstance Win32_PnPEntity | Where-Object { $_.DeviceID -like 'USB\VID_303A&PID_1001*' -and $_.Name -match '\((COM\d+)\)' } |
    ForEach-Object { [pscustomobject]@{ Port = [regex]::Match($_.Name, 'COM\d+').Value; Name = $_.Name } })
}

if (-not ((Test-Path $bin) -and (Test-Path $boot))) { Stop-Install 'caddial.bin fehlt. Bitte die ZIP-Datei erst vollstaendig entpacken.' }

if (-not (Test-Path $tool)) {
  Write-Host 'Lade das Flashprogramm von Espressif ...'
  New-Item -ItemType Directory -Force $dir | Out-Null
  $zip = Join-Path $dir 'esptool.zip'
  try {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest "https://github.com/espressif/esptool/releases/download/$ver/esptool-$ver-windows-amd64.zip" -OutFile $zip -UseBasicParsing
  } catch { Stop-Install 'Download fehlgeschlagen. Besteht eine Internetverbindung?' }
  if ((Get-FileHash $zip -Algorithm SHA256).Hash -ne $hash) { Remove-Item $zip; Stop-Install 'Die heruntergeladene Datei ist beschaedigt. Bitte noch einmal starten.' }
  Expand-Archive $zip $dir -Force
  Remove-Item $zip
}

$found = @(Get-Panel)
if ($found.Count -eq 0) { Stop-Install "Kein CrowPanel gefunden. USB-Kabel pruefen (es muss ein Datenkabel sein).`nHilft das nicht: BOOT gedrueckt halten, kurz RESET druecken, BOOT loslassen, neu starten." }
if ($found.Count -gt 1) { Stop-Install 'Mehrere passende Geraete gefunden. Bitte nur das CrowPanel angesteckt lassen.' }
$port = $found[0].Port

Write-Host "`nGefunden: $port"
Write-Host 'Die bisherige Software auf diesem Geraet wird ueberschrieben.'
if ((Read-Host 'Ist das dein CrowPanel 1.46"? [j/N]') -notmatch '^[jJyY]') { Write-Host 'Abgebrochen, nichts geaendert.'; exit 0 }
$save = Read-Host 'Vorher eine Sicherung anlegen? Dauert etwa 2 Minuten. [J/n]'

# Laeuft schon CadDial, das Geraet in den Installationsmodus schicken.
# Im Installationsmodus schadet es nicht, der Anschluss wird danach neu gesucht.
try { $s = New-Object System.IO.Ports.SerialPort $port, 1200; $s.DtrEnable = $true; $s.Open(); Start-Sleep -Milliseconds 200; $s.DtrEnable = $false; $s.Close() } catch { }
Start-Sleep -Seconds 4
$found = @(Get-Panel)
if ($found.Count -ne 1) { Stop-Install 'Geraet nicht wiedergefunden. Kabel neu einstecken und noch einmal starten.' }
$port = $found[0].Port

if ($save -notmatch '^[nN]') {
  $out = Join-Path $PSScriptRoot ('backup_{0:yyyyMMdd_HHmmss}.bin' -f (Get-Date))
  & $tool --chip esp32s3 --port $port --after no-reset read-flash 0 0x1000000 $out
  if ($LASTEXITCODE -ne 0) { Stop-Install 'Sicherung fehlgeschlagen, nichts geaendert.' }
  Write-Host "Sicherung: $out"
}

# Der Bereich dazwischen (0x9000) enthaelt die Einstellungen und bleibt erhalten.
& $tool --chip esp32s3 --port $port --after hard-reset write-flash 0x0 $boot 0xe000 $bin
if ($LASTEXITCODE -ne 0) { Stop-Install 'Aufspielen fehlgeschlagen. BOOT halten, kurz RESET druecken, BOOT loslassen und noch einmal starten.' }
Write-Host "`nFertig! Auf dem Display steht jetzt SolidCraft. Bleibt es dunkel, das Kabel einmal ab- und anstecken." -ForegroundColor Green

# Freiwillig: Hilfsprogramm fuer die Automatik und die Claude-Anzeige
$auto = Join-Path $PSScriptRoot '..\docs\auto\caddial-auto-windows.exe'
if (-not (Test-Path $auto)) { exit 0 }
Write-Host "`nDas kleine Hilfsprogramm schaltet CadDial auf das offene Programm um und zeigt,"
Write-Host 'was Claude Code gerade macht. Dafuer traegt es sich auch bei Claude Code ein.'
if ((Read-Host 'Hilfsprogramm einrichten? [J/n]') -match '^[nN]') { exit 0 }
Start-Process -FilePath $auto -ArgumentList 'install' -Wait
