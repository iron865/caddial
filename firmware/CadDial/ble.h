#pragma once
// Maus und Tastatur ueber Bluetooth. Eigene Uebersetzungseinheit, damit sich die Kuerzel
// aus profile.h nicht mit der Bluetooth-Bibliothek beissen.
#include <Arduino.h>
#include <stdint.h>

enum BleState { BLE_OFF, BLE_WAIT, BLE_LINK, BLE_READY };   // aus, sucht, verbunden, darf senden

void bleStart(bool dbNew = false);      // schaltet Bluetooth ein und macht das Geraet sichtbar. dbNew: Dienste haben sich geaendert
static constexpr int BLE_DB = 2;        // hochzaehlen, wenn sich die Dienste in ble.cpp aendern
void bleStop();                         // trennt und macht das Geraet unsichtbar
void bleEnd();                          // Funk ganz aus, danach hilft nur ein Neustart
BleState bleState();
void bleTick(uint32_t now);             // in loop() aufrufen: sendet gesammelte Mauswege
void bleMove(int x, int y);
void bleWheel(int steps, int side);
void bleButtons(uint8_t set, uint8_t clear);
void bleKeyDown(uint8_t k, const uint8_t* map);   // k und map wie bei USBHIDKeyboard
void bleKeyUp(uint8_t k, const uint8_t* map);
void bleReleaseAll();
// Textzeilen vom Hilfsprogramm und zurueck, wie sonst ueber das USB-Kabel
class BleText : public Stream {
 public:
  int available() override;
  int read() override;
  int peek() override { return -1; }
  size_t write(uint8_t c) override;
  void flush() override;                // schickt ab, was noch im Puffer liegt
  void drop();                          // verwirft Empfangenes
};
extern BleText bleText;
uint32_t bleSent();                     // nur zum Pruefen
uint32_t bleFailed();
void bleInfo();
