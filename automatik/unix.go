//go:build !windows

package main

import (
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
	"time"
)

func melde(text string, fehler bool) {
	if fehler {
		fmt.Fprintln(os.Stderr, text)
	} else {
		fmt.Println(text)
	}
}

func heim(teile ...string) string {
	h, err := os.UserHomeDir()
	if err != nil {
		h = "."
	}
	return filepath.Join(append([]string{h}, teile...)...)
}

func sperrdatei() string {
	c, err := os.UserCacheDir()
	if err != nil {
		c = os.TempDir()
	}
	os.MkdirAll(c, 0o700)
	return filepath.Join(c, "caddial-auto.pid")
}

var gesperrt *os.File // bleibt offen, solange das Programm laeuft

func sperre() bool {
	f, err := os.OpenFile(sperrdatei(), os.O_RDWR|os.O_CREATE, 0o600)
	if err != nil || syscall.Flock(int(f.Fd()), syscall.LOCK_EX|syscall.LOCK_NB) != nil {
		return false
	}
	f.Truncate(0)
	f.WriteAt([]byte(strconv.Itoa(os.Getpid())), 0)
	gesperrt = f
	return true
}

// beendeLaufende stoppt eine laufende Automatik. Nur wenn die Sperre belegt ist, stimmt die Nummer.
func beendeLaufende() {
	f, err := os.OpenFile(sperrdatei(), os.O_RDWR, 0o600)
	if err != nil {
		return
	}
	defer f.Close()
	for i := 0; i < 30; i++ {
		if syscall.Flock(int(f.Fd()), syscall.LOCK_EX|syscall.LOCK_NB) == nil {
			return
		}
		if i == 0 {
			b, _ := os.ReadFile(sperrdatei())
			if pid, err := strconv.Atoi(strings.TrimSpace(string(b))); err == nil && pid > 1 {
				syscall.Kill(pid, syscall.SIGTERM)
			}
		}
		time.Sleep(100 * time.Millisecond)
	}
}

func schreibe(datei, inhalt string) error {
	if err := os.MkdirAll(filepath.Dir(datei), 0o755); err != nil {
		return err
	}
	return os.WriteFile(datei, []byte(inhalt), 0o644)
}
