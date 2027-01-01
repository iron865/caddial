<p align="center"><img src="docs/img/drehen.png" width="260" alt="CadDial-Display im Modus Drehen"></p>

# CadDial

Macht aus dem **Elecrow CrowPanel 1.46" ESP32 Rotary Display** einen Drehregler für CAD- und Grafikprogramme. Das Gerät meldet sich per USB oder Bluetooth als Maus und Tastatur an, am Computer ist kein Treiber nötig.

Belegt sind SolidCraft, alle 18 ArtCraft-Programme, Fusion, FreeCAD, Onshape und Tinkercad: [alle Tasten](TASTEN.md).

## Zwei Versionen

| | Strom und Verbindung | Anleitung |
|---|---|---|
| **Version 1** | USB-Kabel | diese Seite, dazu das [Gehäuse mit USB-C-Buchse](gehaeuse/version-1/) |
| **Version 2** | Akku und Bluetooth, ohne Kabel | [eigene Anleitung mit Schaltplan und Druckdateien](gehaeuse/version-2/) |

Die Software ist für beide dieselbe. Installieren und Bedienung stehen hier.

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

Das Skript lädt das Flashprogramm von Espressif selbst herunter und fragt nach, bevor es etwas ändert. Beim Aktualisieren ab Version 1.1 bleiben deine Einstellungen erhalten.

> **Achtung:** Die bisherige Software auf dem Gerät wird überschrieben. Zieh andere ESP32-Boards vorher ab.

## Läuft das auch bei mir?

CadDial meldet sich als normale Maus und Tastatur an. Zoom, Drehen, Tasten und Einstellungen gehen darum an **jedem** Computer mit USB, ganz ohne Hilfsprogramm. Mit dem Hilfsprogramm kommt mehr dazu:

| | Windows 10/11 | Mac | Linux |
|---|---|---|---|
| Maus, Tasten, Zoom | ja | ja | ja |
| Mac-Taste und Tastatur von selbst richtig | ja | ja | ja |
| Wechselt zum Programm, das vorne ist | ja | ja, aber keine Browserseiten | ja, mit X11 überall, mit Wayland in GNOME ab 40, KDE, Sway und Hyprland |
| Claude-Anzeige und Projekte | ja | ja, Chats im Fenster zählen nicht mit | ja |
| PC-Anzeige: CPU und RAM | ja | ja | ja |
| PC-Anzeige: Grafikkarte | jede Marke | jede | AMD, Intel, NVIDIA (mit `nvidia-smi`) |
| Temperaturen | Grafikkarte | nein | CPU und Grafikkarte |

Ohne Hilfsprogramm stellst du **Mac** und eine andere **Tastatur-Sprache** einmal am Gerät ein: Einstellungen → Computer und Tastatur.

Am echten Gerät ausprobiert ist bisher Linux mit GNOME und AMD-Karte. Unter Windows und macOS besteht das Hilfsprogramm die automatische Prüfung auf echten Rechnern, aber ohne angeschlossenes CadDial und ohne Grafikkarte. KDE und Sway liefen in einer nachgebauten Umgebung, Hyprland noch gar nicht. Klappt etwas nicht, schreib bitte ein [Issue](https://github.com/iron865/caddial/issues).

## Bluetooth

Ab Version 1.14.0 geht CadDial auch ohne USB-Verbindung, es braucht dann nur Strom, zum Beispiel aus einem USB-Netzteil oder dem [Akku der Version 2](gehaeuse/version-2/).

1. Kabel vom Computer abziehen und CadDial anders mit Strom versorgen. Unten im Display steht „BT wartet“.
2. Am Computer in den Bluetooth-Einstellungen „CadDial“ koppeln. Ein Code ist nicht nötig.
3. Steht unten in Blau „Bluetooth“, ist es verbunden. Danach verbindet es sich von selbst.

Steckt das Kabel an einem Computer, geht alles über USB. Maus, Ring, Touchscreen und alle Tasten gehen auch über Bluetooth. Unter **Linux** gilt das ab Version 1.15.0 auch für alles, was das Hilfsprogramm kann: automatisches Umschalten, Auto-Pause, Claude-Anzeige, PC-Anzeige und Tasten-Editor. Unter Windows und Mac braucht das Hilfsprogramm noch das USB-Kabel. Getestet ist Bluetooth bisher nur mit Linux. [Genaue Schritte für Windows, Mac und Linux](gehaeuse/version-2/README.md#8-mit-bluetooth-verbinden)

## Automatisch umschalten (freiwillig)

Mit einem kleinen Hilfsprogramm am Computer wechselt CadDial von selbst zum Programm, das gerade vorne ist.

| System | So richtest du es ein |
|---|---|
| **Linux** | Im Terminal: `curl -fsSL https://iron865.github.io/caddial/auto/install.sh \| bash` |
| **Mac** | Derselbe Befehl im Terminal |
| **Windows** | [caddial-auto-windows.exe](https://iron865.github.io/caddial/auto/caddial-auto-windows.exe) laden und doppelklicken. Warnt Windows: „Weitere Informationen“, dann „Trotzdem ausführen“. |

Es startet danach bei jeder Anmeldung mit. **Linux mit GNOME (Ubuntu, Zorin, Fedora): nach dem Einrichten einmal ab- und wieder anmelden.**

- **Pause:** Ist ein anderes Fenster vorne, zum Beispiel der Browser, zeigt CadDial „Pause“, und Ring, Wischen und Tasten bewirken nichts. So verstellst du nirgends aus Versehen etwas. Sobald das Programm wieder vorne ist, geht es weiter. Abschalten: Einstellungen → Auto-Pause.
- Es schickt nur den Programmnamen, den Stand von Claude Code, die Projekt-Liste und die Auslastung des PCs über das USB-Kabel oder (unter Linux) über Bluetooth an CadDial, nichts geht ins Internet.
- Wählst du am Gerät ein Programm von Hand, gilt das bis zum nächsten Fensterwechsel. Willst du CadDial in einem Programm benutzen, das es nicht kennt, schalte die Auto-Pause aus.
- Onshape, Tinkercad und die Webversionen im Browser erkennt es unter Windows und Linux, auf dem Mac nicht.
- Linux: Unter Wayland geht es mit GNOME ab Version 40, KDE, Sway und Hyprland, mit X11 auf jeder Oberfläche.
- Abschalten: am Gerät unter Einstellungen → Automatik. Entfernen (Linux, Mac): den Befehl oben mit `bash -s uninstall` statt `bash`. Windows: `%LOCALAPPDATA%\CadDial\caddial-auto.exe uninstall`

## Claude-Anzeige

Dreimal schnell hintereinander in die Mitte tippen (oder dreimal den Knopf drücken): Ein kleiner Roboter zeigt, was [Claude Code](https://code.claude.com/docs/en/overview) am Computer gerade macht, also denken, lesen, schreiben, suchen oder einen Befehl ausführen. Er zeigt auch, wie lange es dauert, wann Claude auf dich wartet und wann es fertig ist. Noch einmal dreimal tippen, und du bist zurück.

Arbeitest du gerade in einem anderen Programm, blinkt nur der Lichtring dreimal: **gelb**, wenn Claude auf dich wartet, **grün**, wenn es nach mehr als 15 Sekunden fertig ist. Abschalten: Einstellungen → Claude blinkt.

<img src="docs/img/claude_schreibt.png" width="200" alt="Claude schreibt"> <img src="docs/img/claude_wartet.png" width="200" alt="Claude wartet auf dich"> <img src="docs/img/claude_fertig.png" width="200" alt="Claude ist fertig">

- Dafür muss das Hilfsprogramm aus dem Abschnitt oben eingerichtet sein. Starte Claude Code danach einmal neu.
- Es geht mit Claude Code im Terminal, in VS Code und JetBrains und im Code-Tab der Desktop-App, solange die Sitzung auf diesem Computer läuft. Normale Chats und Sitzungen in der Cloud sieht es nicht.
- Das Hilfsprogramm trägt sich als „Hook“ in `~/.claude/settings.json` ein. Die alte Datei bleibt als `settings.json.vor-caddial` liegen, beim Entfernen wird der Eintrag wieder gelöscht.
- Angezeigt werden Dateiname, Suchbegriff oder die kurze Beschreibung des Schritts, nie der ganze Befehl. Alles bleibt auf deinem Computer.
- Nach einer erteilten Erlaubnis steht „Wartet auf dich“ noch da, bis der Schritt fertig ist. Claude Code meldet die Freigabe nicht.

### Projekt-Übersicht

<img src="docs/img/claude_projekte.png" width="200" align="right" alt="Liste der letzten Projekte">

In der Claude-Anzeige am **Ring drehen**: Es erscheint eine Liste, woran du mit Claude gearbeitet hast. Das neueste Projekt steht vorne, darunter siehst du, wann das zuletzt war und wie lange es ungefähr gedauert hat. Weiterdrehen oder wischen blättert, einmal drücken oder tippen führt zurück.

- **Claude Code** (Terminal, VS Code, Code-Tab): Auch ältere Gespräche sind gleich dabei. Hat ein Projekt einen eigenen Ordner, zählt der Ordner, sonst der Titel des Gesprächs.
- **Chats und Aufgaben in der Desktop-App oder im Browser:** Sie kommen dazu, sobald das Gespräch eine Minute vorne war. Gezählt wird die Zeit, in der das Fenster vorne ist und jemand am Computer sitzt. Auf dem Mac geht dieser Teil nicht.
- Die Liste liegt nur auf deinem Computer und enthält Titel, Ordner und Zeiten, nie den Inhalt der Gespräche. Ansehen: `~/.local/bin/caddial-auto projekte`, leeren: `~/.local/bin/caddial-auto projekte leeren`

<br clear="right">

## PC-Anzeige

<img src="docs/img/pc.png" width="200" align="right" alt="Auslastung von CPU, Grafikkarte und Arbeitsspeicher">

**Fünfmal** schnell in die Mitte tippen (oder fünfmal den Knopf drücken): Drei Bögen zeigen, wie viel CPU, Grafikkarte und Arbeitsspeicher gerade zu tun haben, dazu Temperatur und belegter Speicher. Noch einmal fünfmal, und du bist zurück.

Der Lichtring zeigt den Zustand: **grün** ist ruhig, **gelb** heißt viel zu tun oder ab 80 Grad, **rot** am Anschlag oder ab 90 Grad.

Auch dafür muss das Hilfsprogramm laufen. Was dein System hergibt, steht in der [Tabelle oben](#läuft-das-auch-bei-mir).

<br clear="right">

## Eigene Tasten

Was auf den sechs Feldern am Rand liegt, änderst du auf einer Seite im Browser. Programmieren musst du dafür nicht.

<img src="docs/img/tasten.png" width="640" alt="Tasten-Editor im Browser">

| System | So öffnest du sie |
|---|---|
| **Linux** | Im Startmenü „CadDial Tasten“ (kommt mit dem Hilfsprogramm) oder wie unten |
| **Windows, Mac** | [Tasten-Editor](https://iron865.github.io/caddial/tasten.html) in Chrome oder Edge öffnen, auf „Mit CadDial verbinden“ klicken und das Gerät wählen |

1. Programm und Tastenseite wählen, dann auf ein Feld klicken.
2. Name eintippen, auf den gestrichelten Kasten klicken und die gewünschte Taste drücken.
3. „Speichern“. Das Feld geht sofort.

- Ein Feld kann auch einen kurzen Text tippen oder leer bleiben. „Zurück auf Original“ holt die alte Taste wieder.
- Strg+W, Strg+T und Strg+N fängt der Browser selbst ab. Wähle sie über die Kästchen und die Liste.
- Gespeichert wird im Gerät. Beim Aktualisieren bleiben die Tasten erhalten.

## Bedienung

| Eingabe | Wirkung |
|---|---|
| Ring drehen | Funktion des Modus: Kippen (bei Bewegen), Zoom, Drehen, Schieben, Bild, Seite … |
| Knopf kurz drücken | nächster Modus |
| Knopf lang drücken | Programm, Einstellungen oder Ausschalten wählen: drehen, dann drücken |
| Modus **Bewegen**: Finger in der Mitte bewegen | bewegt den Mauszeiger wie ein Touchpad |
| Modus **Bewegen**: Ring drehen | kippt das Modell nach oben oder unten. In Programmen ohne 3D-Ansicht: Zoom oder die erste Funktion des Programms |
| Modus **Bewegen**: oben in die Mitte tippen | Linksklick. Zum nächsten Modus geht es hier mit dem Knopf. |
| Oben in die Mitte tippen, auf den Namen des Modus | nächster Modus |
| Unten in die Mitte tippen | nächste Tastenseite |
| In den anderen Modi in der Mitte wischen | nichts, damit sich beim Antippen nie die Ansicht bewegt. Mit Einstellungen → Wischen „an“: Ansicht drehen, verschieben oder rollen |
| 3-mal schnell in die Mitte tippen oder den Knopf drücken | Claude-Anzeige an und aus |
| In der Claude-Anzeige den Ring drehen | Projekt-Übersicht |
| 5-mal schnell in die Mitte tippen oder den Knopf drücken | PC-Anzeige an und aus |
| Am Rand tippen | Taste auslösen |

Der **Lichtring** leuchtet in der Farbe vom Logo des Programms, zum Beispiel blau bei SolidCraft oder orange bei Fusion. Im Programm-Menü siehst du die Farbe schon beim Drehen. Welcher Modus gerade an ist, zeigt der farbige Kreis im Display.

![Farben im Lichtring](docs/img/farben.png)

Wechselst du das Programm und wieder zurück, sind Modus und Tastenseite noch so wie vorher. Nach dem Ausschalten beginnt jedes Programm wieder vorne.

Der Mauszeiger muss über der Zeichenfläche stehen.

| Bewegen | Zoom | Tastenseite | Programm wählen |
|---|---|---|---|
| ![Modus Bewegen](docs/img/bewegen.png) | ![Modus Zoom](docs/img/zoom.png) | ![Tastenseite Skizze](docs/img/skizze.png) | ![Programmauswahl](docs/img/menu1.png) |

### Einstellungen

Knopf lang drücken und nach oben auf „Einstellungen“ drehen. Drücken öffnet eine Zeile, drehen ändert den Wert, noch einmal drücken speichert.

| Zeile | Werte |
|---|---|
| Tempo | 1 bis 10, für Drehen und Schieben, auch beim Wischen, für jedes Programm einzeln |
| Bewegen | Geschwindigkeit vom Mauszeiger im Modus Bewegen, 1 bis 10 |
| Zoom, Drehen, Schieben | Empfindlichkeit vom Drehring („Drehen“ gilt auch fürs Kippen), für jede der drei Funktionen einzeln: 1 (einfach) bis 10 (5,5-fach). Gilt in allen Programmen. |
| Wischen | aus: Der Touchscreen ist nur zum Antippen da. an: Wischen in der Mitte bewegt die Ansicht. |
| Richtung | Drehring normal oder umgekehrt |
| Helligkeit | 1 bis 10, Display und Lichtring |
| Bild | 0, 90, 180 oder 270 Grad |
| Automatik | an oder aus |
| Auto-Pause | an oder aus: Das Hauptbild wirkt nur, wenn das Programm am Computer vorne ist (mit Hilfsprogramm) |
| Claude blinkt | an oder aus |
| Computer | auto, PC oder Mac. Am Mac schickt CadDial Cmd statt Strg. |
| Tastatur | auto oder eine von 11 Sprachen, damit Y, Z und Sonderzeichen stimmen |
| Bluetooth | an oder aus. Wird nur benutzt, wenn kein Computer am USB-Kabel hängt. |

<img src="docs/img/einstellungen.png" width="240" alt="Einstellungsmenü"> <img src="docs/img/helligkeit.png" width="240" alt="Helligkeit ändern">

### Ausschalten

Knopf lang drücken, ganz nach oben auf „Ausschalten“ drehen und drücken. Display und Lichtring gehen aus, und CadDial meldet sich am Computer ab. **Einschalten: Knopf einmal drücken.** Es ist ein Schlafmodus, ein kleiner Rest Strom wird weiter verbraucht.

<img src="docs/img/ausschalten.png" width="240" alt="Menüpunkt Ausschalten">

## Gehäuse zum Drucken

| [Version 1: mit Kabel](gehaeuse/version-1/) | [Version 2: mit Akku und Bluetooth](gehaeuse/version-2/) |
|---|---|
| [![Gehäuse mit USB-C-Buchse](gehaeuse/version-1/vorschau.png)](gehaeuse/version-1/) | [![Gehäuse mit Akku](gehaeuse/version-2/vorschau.png)](gehaeuse/version-2/) |

Druckdateien als 3MF, STL und STEP mit Bauanleitung, [beide im Vergleich](gehaeuse/). Beide sind noch Entwürfe und wurden noch nicht gedruckt.

## Hilfe

| Problem | Lösung |
|---|---|
| Gerät wird nicht gefunden | Ist es ausgeschaltet, zuerst den Knopf drücken. Datenkabel statt Ladekabel nehmen. Sonst BOOT halten, kurz RESET drücken, BOOT loslassen. |
| Linux: keine Berechtigung | `sudo usermod -aG dialout $USER`, dann ab- und wieder anmelden (Arch: Gruppe `uucp`) |
| Beim Aktualisieren bricht der Browser ab | Noch einmal auf „Jetzt installieren“ klicken und „USB JTAG/serial debug unit“ wählen |
| Bild steht schief | Einstellungen → Bild |
| Ring läuft verkehrt herum | Einstellungen → Richtung |
| Auf dem Display steht „Pause“ | Das gewählte Programm ist am Computer nicht vorne. Klick in sein Fenster oder schalte Einstellungen → Auto-Pause aus. |
| Es schaltet nicht von selbst um | Einstellungen → Automatik muss an sein. Linux: `~/.local/bin/caddial-auto test` zeigt, was erkannt wird. |
| Keine Auto-Pause über Bluetooth | Geht nur unter Linux, mit CadDial ab 1.15.0 und dem aktuellen Hilfsprogramm: den Befehl aus [Automatisch umschalten](#automatisch-umschalten-freiwillig) noch einmal ausführen. |
| Claude-Anzeige meldet „Kein Kontakt“ | Hilfsprogramm einrichten und CadDial aktualisieren (beides ab Version 1.4) oder das Kabel neu einstecken. |
| Nach dem Wiedereinschalten startet CadDial beim ersten Knopfdruck neu | Fehler bis 1.15.0. Auf 1.15.1 aktualisieren. |
| Claude-Anzeige bleibt auf „Bereit“ | Claude Code neu starten. Es muss schon einmal gelaufen sein, bevor du das Hilfsprogramm einrichtest. |
| Zeiger landet nach dem Drehen versetzt | In Windows die „Zeigerbeschleunigung“ ausschalten |
| Y und Z oder Zeichen vertauscht | Einstellungen → Tastatur auf die Sprache stellen, die am Computer eingestellt ist |
| Bluetooth verbindet nicht | Einstellungen → Bluetooth muss an sein, und kein Computer darf am USB-Kabel hängen. Sonst CadDial am Computer entfernen und neu koppeln. |
| Am Mac tun die Tasten nichts | Einstellungen → Computer auf „Mac“ |
| Zurück zur alten Software | Sicherung aufspielen: `esptool --chip esp32s3 write-flash 0x0 backup_….bin`. Elecrows Software gibt es [hier](https://github.com/Elecrow-RD/CrowPanel-1.46inch-HMI-ESP32-Rotary-Display). |

## Selbst anpassen

Einzelne Tasten änderst du am einfachsten im [Tasten-Editor](#eigene-tasten). Programme, Modi und Ringfarben stehen in [`profile.h`](firmware/CadDial/profile.h). Zum Übersetzen den Ordner `firmware/CadDial` in der Arduino IDE öffnen, dazu ESP32-Paket 3.3.8, LovyanGFX 1.3.2 und Adafruit NeoPixel 1.16.0 installieren.

| Werkzeuge | Wert |
|---|---|
| Board | ESP32S3 Dev Module |
| USB Mode | USB-OTG (TinyUSB) |
| USB CDC On Boot | Enabled |
| Flash Size | 16MB |
| Partition Scheme | 16M Flash (3MB APP/9.9MB FATFS) |
| PSRAM | OPI PSRAM |

Das Hilfsprogramm liegt in [`automatik`](automatik/), `bash automatik/bauen.sh` baut es für alle Systeme (braucht Go). Neue Programme trägst du dort in `apps.go` ein. Bei jeder Änderung prüft GitHub es auf Rechnern mit Windows, macOS und Linux.

## Lizenz

Der Code steht unter der [MIT-Lizenz](LICENSE). Verwendet werden [LovyanGFX](https://github.com/lovyan03/LovyanGFX), [Adafruit NeoPixel](https://github.com/adafruit/Adafruit_NeoPixel) (LGPL-3.0), [Arduino-ESP32](https://github.com/espressif/arduino-esp32) und [ESP Web Tools](https://github.com/esphome/esp-web-tools) (Apache-2.0), im Hilfsprogramm [go.bug.st/serial](https://github.com/bugst/go-serial), [xgb](https://github.com/jezek/xgb) und [dbus](https://github.com/godbus/dbus) (BSD). Die Startsequenz des Displays in `panel.h` stammt aus dem Beispielcode von Elecrow.

CadDial ist ein privates Projekt und gehört nicht zu Elecrow oder den Herstellern der genannten Programme.
