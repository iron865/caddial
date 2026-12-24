<p align="center"><img src="docs/img/drehen.png" width="260" alt="CadDial-Display im Modus Drehen"></p>

# CadDial

Macht aus dem **Elecrow CrowPanel 1.46" ESP32 Rotary Display** einen Drehregler für CAD- und Grafikprogramme. Das Gerät meldet sich per USB als Maus und Tastatur an, am Computer ist kein Treiber nötig.

Belegt sind SolidCraft, alle 18 ArtCraft-Programme, Fusion, FreeCAD, Onshape und Tinkercad: [alle Tasten](TASTEN.md).

## Installieren

### Der einfache Weg: im Browser
Geht unter **Windows, Mac und Linux** mit Google Chrome oder Microsoft Edge.

1. CrowPanel mit dem USB-Kabel anstecken.
2. **[Installationsseite öffnen](https://iron865.github.io/caddial/)** und auf „Jetzt installieren“ klicken.
3. „USB JTAG/serial debug unit“ wählen und bestätigen. Danach das Kabel einmal ab- und wieder anstecken.

Auf dem Display steht jetzt „SolidCraft“. Fertig.

### Mit Skript
Für andere Browser, oder wenn du vorher die alte Software sichern willst. Zuerst oben auf **Code → Download ZIP** klicken und die Datei entpacken.

| System | So startest du |
|---|---|
| **Windows** | Im Ordner `install` die Datei `install.bat` doppelklicken. Warnt Windows: „Weitere Informationen“, dann „Trotzdem ausführen“. |
| **Mac** | Terminal öffnen, `bash ` tippen (mit Leerzeichen), `install.sh` aus dem Ordner `install` ins Fenster ziehen, Enter. |
| **Linux** | Terminal im Ordner `install` öffnen: `bash install.sh` |

Das Skript lädt das Flashprogramm von Espressif selbst herunter und fragt nach, bevor es etwas ändert.

> **Achtung:** Die bisherige Software auf dem Gerät wird überschrieben. Zieh andere ESP32-Boards vorher ab.

## Bedienung

| Eingabe | Wirkung |
|---|---|
| Ring drehen | Funktion des Modus: Zoom, Drehen, Schieben, Bild, Seite … |
| Knopf kurz drücken | nächster Modus |
| Knopf lang drücken | Programm wählen: drehen, dann drücken |
| In der Mitte wischen | Ansicht drehen, verschieben oder rollen |
| In die Mitte tippen | nächste Tastenseite |
| Am Rand tippen | Taste auslösen |

Der Mauszeiger muss über der Zeichenfläche stehen. CadDial erkennt nicht selbst, welches Programm offen ist.

| Zoom | Tastenseite | Programm wählen |
|---|---|---|
| ![Modus Zoom](docs/img/zoom.png) | ![Tastenseite Skizze](docs/img/skizze.png) | ![Programmauswahl](docs/img/menu1.png) |

## Gehäuse zum Drucken

[![Tischgehäuse](gehaeuse/vorschau.png)](gehaeuse/)

Schräges Tischgehäuse mit USB-C-Buchse als STEP, STL und 3MF: [Dateien und Bauanleitung](gehaeuse/). Es ist noch ein Entwurf und wurde noch nicht gedruckt.

## Hilfe

| Problem | Lösung |
|---|---|
| Gerät wird nicht gefunden | Datenkabel statt Ladekabel nehmen. Sonst BOOT halten, kurz RESET drücken, BOOT loslassen. |
| Linux: keine Berechtigung | `sudo usermod -aG dialout $USER`, dann ab- und wieder anmelden (Arch: Gruppe `uucp`) |
| Beim Aktualisieren bricht der Browser ab | Noch einmal auf „Jetzt installieren“ klicken und „USB JTAG/serial debug unit“ wählen |
| Bild steht schief | `ROTATION` in `CadDial.ino` ändern |
| Ring läuft verkehrt herum | `KNOB_DIR` auf `-1` |
| Zeiger landet nach dem Drehen versetzt | In Windows die „Zeigerbeschleunigung“ ausschalten |
| Y und Z vertauscht (englische Tastatur) | `KEY_LAYOUT` auf `KeyboardLayout_en_US` |
| Zurück zur alten Software | Sicherung aufspielen: `esptool --chip esp32s3 write-flash 0x0 backup_….bin`. Elecrows Software gibt es [hier](https://github.com/Elecrow-RD/CrowPanel-1.46inch-HMI-ESP32-Rotary-Display). |

## Selbst anpassen

Tasten und Programme stehen in [`profile.h`](firmware/CadDial/profile.h). Zum Übersetzen den Ordner `firmware/CadDial` in der Arduino IDE öffnen, dazu ESP32-Paket 3.3.8, LovyanGFX 1.3.2 und Adafruit NeoPixel 1.16.0 installieren.

| Werkzeuge | Wert |
|---|---|
| Board | ESP32S3 Dev Module |
| USB Mode | USB-OTG (TinyUSB) |
| USB CDC On Boot | Enabled |
| Flash Size | 16MB |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| PSRAM | OPI PSRAM |

## Lizenz

Der Code steht unter der [MIT-Lizenz](LICENSE). Verwendet werden [LovyanGFX](https://github.com/lovyan03/LovyanGFX), [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) (LGPL-3.0), [Arduino-ESP32](https://github.com/espressif/arduino-esp32) und [ESP Web Tools](https://github.com/esphome/esp-web-tools) (Apache-2.0). Die Startsequenz des Displays in `panel.h` stammt aus dem Beispielcode von Elecrow.

CadDial ist ein privates Projekt und gehört nicht zu Elecrow oder den Herstellern der genannten Programme.
