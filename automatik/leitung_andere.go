//go:build !linux

package main

import "errors"

// Unter Windows und macOS geht das Hilfsprogramm bisher nur ueber das USB-Kabel.
func funkPorts() []string { return nil }

func oeffneFunk(string) (leitung, error) {
	return nil, errors.New("ueber Bluetooth geht das Hilfsprogramm bisher nur unter Linux")
}
