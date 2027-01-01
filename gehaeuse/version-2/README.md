# Version 2: CadDial mit Akku und Bluetooth

[Beide Versionen im Vergleich](../README.md) · [Allgemeine Anleitung](../../README.md)

![Gehäuse von vorn und von hinten](vorschau.png)

Ein CadDial ohne Kabel: Der Akku sitzt im Gehäuse, die Verbindung zum Computer läuft über Bluetooth. Gelötet wird nichts.

> **Noch ein Entwurf:** Bluetooth ist am echten Gerät mit Linux getestet. Das Gehäuse passt im CAD-Modell, wurde aber noch nicht gedruckt, und der Betrieb mit Akku ist noch nicht ausprobiert. Wie lange eine Ladung hält, ist deshalb nicht bekannt. Lass den Aufbau vor dem ersten Einschalten von jemandem prüfen, der sich mit LiPo-Akkus auskennt.

**Inhalt:** [Teile](#1-teile-besorgen) · [Drucken](#2-drucken) · [Software](#3-software-aufspielen) · [Vorher prüfen](#4-vor-dem-zusammenbauen-prüfen) · [Schaltplan](#5-schaltplan) · [Zusammenbauen](#6-zusammenbauen) · [Erstes Laden](#7-das-erste-laden) · [Bluetooth](#8-mit-bluetooth-verbinden) · [Hilfe](#9-hilfe)

## 1. Teile besorgen

| Anzahl | Teil | Hinweis |
|---|---|---|
| 1 | Elecrow CrowPanel 1.46" | mit dem 4-poligen Kabel MX1.25 auf Dupont und dem USB-Kabel, die laut Elecrow beiliegen |
| 1 | Adafruit 6106 | Lademodul bq25185 mit 5-V-Ausgang und Schraubklemme |
| 1 | LiPo-Akku 3,7 V, 1100 mAh, eine Zelle | **mit Schutzschaltung (PCM)** und JST-PH-Stecker (2,0 mm), höchstens 10 mm dick, 36 mm breit und 52 mm lang |
| 4 | Senkkopfschrauben M3 × 10 | für Boden und Träger |
| 4 | Schrauben M2,5 × 5 | für das Modul, **nicht länger als 5 mm**, darunter liegt der Akku |
| 5 | Gummifüße, 8 mm | selbstklebend |
| etwas | weiches Schaumklebeband, höchstens 1 mm dick | hält den Akku |
| etwas | Isolierband | |
| 60 g | PETG | kein PLA, es wird in der Wärme zu früh weich |

Werkzeug: kleiner Schlitz- und Kreuzschraubendreher, 2-mm-Innensechskant, Messer, **Multimeter** und ein Thermometer mit Fühler.

## 2. Drucken

| Datei | Wofür |
|---|---|
| [`CadDial_Akku-Gehaeuse.3mf`](CadDial_Akku-Gehaeuse.3mf) | alle drei Teile fertig angeordnet, direkt im Slicer öffnen |
| [`gehaeuse.stl`](gehaeuse.stl), [`boden.stl`](boden.stl), [`traeger.stl`](traeger.stl) | einzeln, schon richtig herum gelegt |
| [`gehaeuse.step`](gehaeuse.step), [`boden.step`](boden.step), [`traeger.step`](traeger.step) | zum Ändern im CAD-Programm |

- PETG, 3 Wände, 0,2 mm Schichthöhe
- Füllung: Gehäuse 20 %, Boden 25 %, Träger 40 %
- Stützen braucht nur das Gehäuse. In der 3MF-Datei sind sie schon eingeschaltet.

## 3. Software aufspielen

Nimm **CadDial 1.15.1** oder neuer. Spiel sie auf, bevor du etwas anschließt: am einfachsten über die [Installationsseite](https://iron865.github.io/caddial/). Danach sind die Knöpfe BOOT und RESET nur noch bei offenem Gehäuse erreichbar.

Ältere Fassungen sind für den Akku-Umbau nicht geeignet: Erst ab 1.14.0 bleibt der 5-V-Ausgang der Buchse UART ausgeschaltet, damit der Computer über das USB-Kabel keinen Strom in das Lademodul drückt.

## 4. Vor dem Zusammenbauen prüfen

> **Achtung, Brandgefahr:** Ein falsch gepolter, beschädigter oder überladener LiPo-Akku kann Feuer fangen. Nimm keinen dicken, verbeulten oder beschädigten Akku. Schneide am Akku keine Adern durch.

1. **Akku prüfen, noch nichts einstecken.** Auf dem Akku oder im Datenblatt müssen 3,7 V, höchstens 4,2 V Ladespannung und eine Schutzschaltung (PCM) stehen.
2. **Plus und Minus messen.** Multimeter auf 20 V Gleichspannung, die Messspitzen dürfen sich nicht berühren. Zeigt es etwa +3,7 V, liegt Plus an der roten Spitze.
3. **Mit dem Modul vergleichen.** Liegt am Modul die USB-C-Buchse links, gehört in der weißen Akkubuchse Minus nach links und Plus nach rechts, wie − und + auf der Platine. Ist der Stecker andersherum oder passt er nicht: **nicht einstecken**, sondern einen passenden Akku nehmen.
4. **Ladestrom auf 500 mA stellen.** Ab Werk lädt das Modul mit 1 A, das ist für diesen Akku zu viel. Trenne auf der Rückseite die dünne Leiterbahn der Brücke „Cut jumper for 0.5A“ mit dem Messer durch. Dabei darf nichts angeschlossen sein.
5. **Auf dem Tisch testen, noch ohne Akku.** Modul über USB-C an ein Netzteil: An der Schraubklemme müssen etwa 5 V anliegen. Netzteil abziehen, CrowPanel nach dem Schaltplan anschließen, wieder einstecken. Das Display muss angehen. Bleibt es dunkel oder startet immer neu, hör hier auf.

## 5. Schaltplan

![Schaltplan](schaltplan.svg)

| Von | Nach |
|---|---|
| Akku | weiße Buchse BATT am Modul |
| Klemme **+** am Modul | **Pin 3 (5 V)** der Buchse UART am CrowPanel |
| Klemme **−** am Modul | **Pin 4 (GND)** der Buchse UART am CrowPanel |
| Pin 1 und 2 der Buchse UART | nirgends, beide Adern einzeln isolieren |
| Buchse USB am CrowPanel | nur, wenn du CadDial auch mit Kabel am Computer nutzen willst |

Welche Ader zu welchem Pin gehört, misst du mit dem Multimeter durch. Geh nicht nach der Farbe. Hat dein CrowPanel eine Buchse „BAT“, bleibt sie immer leer.

## 6. Zusammenbauen

![Vier Schritte beim Zusammenbauen](zusammenbau.png)

1. **Gehäuse anschrauben.** Den originalen Rückdeckel des CrowPanel abnehmen und das Gehäuse mit denselben drei M2-Schrauben befestigen.
2. **Modul auf den Träger schrauben**, mit den vier Schrauben M2,5 × 5. Nur handfest.
3. **Akku auf den Boden kleben**, mit einem Streifen Schaumklebeband. Das Kabel zeigt nach vorn zur schrägen Lippe. Der Stecker bleibt noch lose.
4. **Träger über den Akku setzen.** Etwas weiter vorn aufsetzen und nach hinten schieben, bis die USB-C-Buchse in der Öffnung sitzt. Zwei M3-Schrauben von unten eindrehen. Der Träger darf den Akku nicht drücken.
5. **Strom an die Klemme:** Pin 3 an Plus, Pin 4 an Minus. Hat das Kabel Buchsen am Ende, steck je einen Stift der Stiftleiste vom Modul hinein und klemm den fest. Blankes Metall isolieren und an jeder Ader leicht ziehen, sie muss festsitzen.
6. **Kabel ins CrowPanel stecken.** Vorher noch einmal nachmessen, dann das 4-polige Kabel in die Buchse UART. Es geht nur in einer Richtung hinein. Willst du auch USB nutzen, kommt das USB-Kabel in die Buchse USB und später in die Kerbe im Gehäuse.
7. **Akku einstecken**, nur wenn Plus und Minus geprüft sind. Das Display muss angehen. Wird etwas warm oder riecht es, sofort wieder abziehen.
8. **Gehäuse schließen.** Die Kabel neben oder über den Akku legen und nichts einklemmen. Den Boden schräg von hinten unten einschieben, zwei M3-Schrauben eindrehen, Gummifüße aufkleben.

So liegt alles im Gehäuse:

<img src="schnitt.png" width="560" alt="Schnitt durch das fertige Gehäuse: unten der Akku, darüber das Lademodul">

## 7. Das erste Laden

Nimm ein normales 5-V-Netzteil, stell das Gerät auf eine nicht brennbare Unterlage und bleib dabei. Lade beim ersten Mal noch mit offenem Gehäuse und kleb den Fühler vom Thermometer an den Akku. **Ab 40 °C abbrechen.**

Orange am Modul heißt Laden, Rot heißt Fehler. Bei Rot, Hitze, Geruch oder einem dicken Akku sofort das USB-C-Kabel abziehen und das Gerät auf eine nicht brennbare Unterlage stellen.

Auch später gilt: nicht unbeaufsichtigt laden.

## 8. Mit Bluetooth verbinden

<img src="../../docs/img/bluetooth.png" width="220" align="right" alt="Display mit dem Wort Bluetooth unten in der Mitte">

Ist kein Computer am USB-Kabel, steht unten im Display „**BT wartet**“. Dann lässt sich CadDial koppeln, ein Code ist nicht nötig:

| System | So geht es |
|---|---|
| **Windows** | Einstellungen → Bluetooth und Geräte → Gerät hinzufügen → Bluetooth → **CadDial** |
| **Mac** | Systemeinstellungen → Bluetooth → bei **CadDial** auf „Verbinden“ |
| **Linux** | Einstellungen → Bluetooth → **CadDial** |

Steht unten in Blau „**Bluetooth**“, ist CadDial verbunden. Beim nächsten Einschalten verbindet es sich von selbst. Getestet ist das bisher nur mit Linux.

<br clear="right">

- **Kabel geht vor:** Steckt das USB-Kabel an einem Computer, läuft alles über USB. Ziehst du es ab, übernimmt Bluetooth.
- **Anderer Computer:** CadDial ist immer nur mit einem Computer verbunden. Schalte am ersten Bluetooth aus oder trenne dort CadDial, dann kannst du es am zweiten koppeln.
- **Ausschalten:** am Gerät unter Einstellungen → Bluetooth.

### Was über Bluetooth geht

| | Bluetooth mit Linux | Bluetooth mit Windows oder Mac | USB |
|---|---|---|---|
| Zoom, Drehen, Schieben, Bewegen, Kippen | ja | ja | ja |
| Alle Tasten am Rand, auch eigene | ja | ja | ja |
| **Auto-Pause**, von selbst zum Programm wechseln | ja, mit Hilfsprogramm | nein | ja, mit Hilfsprogramm |
| Claude-Anzeige, Projekte, PC-Anzeige | ja, mit Hilfsprogramm | nein | ja, mit Hilfsprogramm |
| Tasten-Editor | ja, über „CadDial Tasten“ im Startmenü | nein | ja |
| CadDial aktualisieren | nein | nein | ja |

Das **Hilfsprogramm** richtest du unter Linux einmal mit diesem Befehl ein. Hast du schon eine ältere Fassung, führ ihn noch einmal aus:

```
curl -fsSL https://iron865.github.io/caddial/auto/install.sh | bash
```

Unter Windows und Mac wählst du das Programm über Bluetooth von Hand: Knopf lang drücken, drehen, drücken. Am Mac stellst du einmal Einstellungen → Computer auf „Mac“. **Ohne Auto-Pause wirkt CadDial in jedem Fenster**, auch im Browser.

### Strom sparen

„Ausschalten“ im Menü ist ein Schlafmodus: Display, Lichtring und Bluetooth sind aus, aber der Akku wird langsam weiter leer. Einschalten: Knopf einmal drücken.

## 9. Hilfe

| Problem | Lösung |
|---|---|
| CadDial taucht in der Bluetooth-Liste nicht auf | Einstellungen → Bluetooth muss „an“ sein. Ist schon ein anderer Computer verbunden, trenne ihn zuerst. |
| Verbunden, aber nichts passiert | Steckt noch ein USB-Kabel am Computer? Dann geht alles über USB. Steht „Pause“ im Display, ist das gewählte Programm nicht vorne. |
| Keine Auto-Pause | Geht über Bluetooth nur unter Linux. Das Hilfsprogramm mit dem Befehl oben aktualisieren. |
| Nach dem Aktualisieren verbindet es sich nicht mehr | CadDial in den Bluetooth-Einstellungen des Computers entfernen und neu koppeln |
| In den Einstellungen steht „Fehler: aus und an“ | Bluetooth ist beim Start abgestürzt und wurde zur Sicherheit ausgelassen. Die Zeile Bluetooth auf „aus“ stellen, drücken, dann wieder auf „an“. |
| Display bleibt mit Akku dunkel | Akku laden. Danach Klemme und Pin 3 und 4 nachmessen. |
| Gerät startet immer neu | Akku fast leer oder eine Ader an der Klemme locker |
| Y und Z oder Zeichen vertauscht | Einstellungen → Tastatur |

Alles Weitere zu Bedienung und Tasten steht in der [allgemeinen Anleitung](../../README.md).
