# Version 1: Tischgehäuse mit Kabel

[Beide Versionen im Vergleich](../README.md) · [Version 2 mit Akku und Bluetooth](../version-2/)

![Gehäuse von vorn und von hinten](vorschau.png)

Hält das CrowPanel 1.46" um 35° geneigt auf dem Tisch, mit USB-C-Buchse hinten.

> **Noch ein Entwurf:** Das Gehäuse passt am CAD-Modell von Elecrow, wurde aber noch nicht gedruckt. Miss vor dem Druck deine USB-C-Buchse nach.

| Datei | Wofür |
|---|---|
| [`CadDial_Gehaeuse.3mf`](CadDial_Gehaeuse.3mf) | beide Teile fertig angeordnet, direkt im Slicer öffnen |
| [`gehaeuse.stl`](gehaeuse.stl), [`boden.stl`](boden.stl) | einzeln, schon richtig herum gelegt |
| [`gehaeuse.step`](gehaeuse.step), [`boden.step`](boden.step) | zum Ändern im CAD-Programm |

## Drucken
- PETG oder PLA, etwa 30 g, 3 Wände, 0,2 mm Schichthöhe
- Füllung: 20 % beim Gehäuse, 25 % beim Boden
- Das Rohr steht mit der Displayseite auf dem Druckbett.
- Stützen: Nur zwei kleine Stellen innen im Rohr hängen mit etwa 55° über. Die 3MF-Datei schaltet dort Stützen ein. Der Boden braucht keine.

## Zusätzlich nötig
- 2 Senkkopfschrauben M3 × 10
- 5 Gummifüße, 8 mm
- USB-C-Buchse zum Anschrauben: 17 mm Lochabstand, Öffnung 10,4 × 5,6 mm. Für C-auf-C-Kabel mit 5,1-kΩ-Widerständen an CC1 und CC2.
- 4-poliger MX1.25-Stecker

## Zusammenbauen
1. **Zuerst CadDial aufspielen.** BOOT und RESET sind danach nur bei abgenommenem Boden erreichbar.
2. Den originalen Rückdeckel des CrowPanel abschrauben. Die drei M2-Schrauben aufheben.
3. Das Gehäuse an seine Stelle setzen und mit denselben drei Schrauben befestigen.
4. Die USB-C-Buchse in die Rückwand schrauben und verdrahten: 5 V, GND, D+ und D−.
5. Den Boden vorn einhaken, hinten mit den zwei M3-Schrauben festschrauben und die Gummifüße aufkleben.

> **Achtung:** Vergleiche die Adern vor dem Anschließen mit dem [Schaltplan von Elecrow](https://github.com/Elecrow-RD/CrowPanel-1.46inch-HMI-ESP32-Rotary-Display). Vertauschte Adern können das Board beschädigen.
