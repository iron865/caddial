package main

import (
	"io"
	"strings"
	"time"

	"go.bug.st/serial"
)

// Eine Leitung zum Geraet: das USB-Kabel oder die Bluetooth-Verbindung.
type leitung interface {
	io.ReadWriteCloser
	SetReadTimeout(time.Duration) error
}

const funkVorsatz = "bluetooth:" // so beginnt der Name eines Anschlusses ueber Bluetooth

func istFunk(port string) bool { return strings.HasPrefix(port, funkVorsatz) }

func oeffneLeitung(port string) (leitung, error) {
	if istFunk(port) {
		return oeffneFunk(strings.TrimPrefix(port, funkVorsatz))
	}
	return serial.Open(port, &serial.Mode{BaudRate: 115200})
}

// ports: Steckt das Kabel, gilt nur das Kabel. Sonst das per Bluetooth verbundene Geraet.
func ports() []string {
	if p := usbPorts(); len(p) > 0 {
		return p
	}
	return funkPorts()
}
