package main

import (
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"syscall"
	"time"
	"unsafe"

	"go.bug.st/serial/enumerator"
	"golang.org/x/sys/windows"
	"golang.org/x/sys/windows/registry"
)

const runKey = `Software\Microsoft\Windows\CurrentVersion\Run`

var (
	user32        = windows.NewLazySystemDLL("user32.dll")
	getWindowText = user32.NewProc("GetWindowTextW")
	getLastInput  = user32.NewProc("GetLastInputInfo")
	getKeyboard   = user32.NewProc("GetKeyboardLayout")
	getTickCount  = windows.NewLazySystemDLL("kernel32.dll").NewProc("GetTickCount")
)

func melde(text string, fehler bool) {
	art := uint32(windows.MB_OK | windows.MB_ICONINFORMATION)
	if fehler {
		art = windows.MB_OK | windows.MB_ICONERROR
	}
	t, _ := windows.UTF16PtrFromString(text)
	k, _ := windows.UTF16PtrFromString("CadDial Automatik")
	windows.MessageBox(0, t, k, art)
}

func usbPorts() []string {
	alle, err := enumerator.GetDetailedPortsList()
	if err != nil {
		return nil
	}
	var p []string
	for _, a := range alle {
		if a.IsUSB && strings.EqualFold(a.VID, "303A") {
			p = append(p, a.Name)
		}
	}
	return p
}

func aktiv() (Fenster, error) {
	w := windows.GetForegroundWindow()
	if w == 0 {
		return Fenster{}, nil
	}
	var pid uint32
	windows.GetWindowThreadProcessId(w, &pid)
	h, err := windows.OpenProcess(windows.PROCESS_QUERY_LIMITED_INFORMATION, false, pid)
	if err != nil {
		return Fenster{}, errors.New("Fenster gehoert einem Administrator")
	}
	defer windows.CloseHandle(h)
	buf := make([]uint16, 1024)
	n := uint32(len(buf))
	if err := windows.QueryFullProcessImageName(h, 0, &buf[0], &n); err != nil {
		return Fenster{}, err
	}
	f := Fenster{App: filepath.Base(windows.UTF16ToString(buf[:n]))}
	l, _, _ := getWindowText.Call(uintptr(w), uintptr(unsafe.Pointer(&buf[0])), uintptr(len(buf)))
	f.Titel = windows.UTF16ToString(buf[:l])
	return f, nil
}

func ordner() string       { return filepath.Join(os.Getenv("LOCALAPPDATA"), "CadDial") }
func programmpfad() string { return filepath.Join(ordner(), "caddial-auto.exe") }
func sperrdatei() string   { return filepath.Join(ordner(), "caddial-auto.pid") }

// Gesperrt wird ein Byte weit hinter dem Inhalt, damit die Nummer lesbar bleibt.
func sperren(f *os.File) bool {
	o := windows.Overlapped{Offset: 1 << 20}
	return windows.LockFileEx(windows.Handle(f.Fd()), windows.LOCKFILE_EXCLUSIVE_LOCK|windows.LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &o) == nil
}

var sperrHalter *os.File

func sperre() bool {
	os.MkdirAll(ordner(), 0o700)
	f, err := os.OpenFile(sperrdatei(), os.O_RDWR|os.O_CREATE, 0o600)
	if err != nil || !sperren(f) {
		return false
	}
	f.Truncate(0)
	f.WriteAt([]byte(strconv.Itoa(os.Getpid())), 0)
	sperrHalter = f
	return true
}

func beendeLaufende() {
	f, err := os.OpenFile(sperrdatei(), os.O_RDWR, 0o600)
	if err != nil {
		return
	}
	defer f.Close()
	for i := 0; i < 30; i++ {
		if sperren(f) {
			return
		}
		if i == 0 {
			b, _ := os.ReadFile(sperrdatei())
			if pid, err := strconv.Atoi(strings.TrimSpace(string(b))); err == nil && pid > 4 {
				if p, err := os.FindProcess(pid); err == nil {
					p.Kill()
				}
			}
		}
		time.Sleep(100 * time.Millisecond)
	}
}

func einrichten() (string, error) {
	beendeLaufende()
	ziel := programmpfad()
	if err := kopiere(ziel); err != nil {
		return "", err
	}
	k, _, err := registry.CreateKey(registry.CURRENT_USER, runKey, registry.SET_VALUE)
	if err != nil {
		return "", err
	}
	defer k.Close()
	if err := k.SetStringValue("CadDial", `"`+ziel+`" run`); err != nil {
		return "", err
	}
	c := exec.Command(ziel, "run")
	c.SysProcAttr = &syscall.SysProcAttr{CreationFlags: windows.DETACHED_PROCESS}
	return "Fertig. Die Automatik laeuft und startet ab jetzt von selbst.\n\nEntfernen: " + ziel + " uninstall", c.Start()
}

func entfernen() error {
	beendeLaufende()
	k, err := registry.OpenKey(registry.CURRENT_USER, runKey, registry.SET_VALUE)
	if err != nil {
		return err
	}
	defer k.Close()
	if err := k.DeleteValue("CadDial"); err != nil && err != registry.ErrNotExist {
		return err
	}
	os.Remove(sperrdatei())
	entferneProjekte()
	os.Remove(programmpfad()) // gelingt nicht, wenn es sich selbst entfernt: dann bleibt nur die Datei liegen
	return nil
}

func oeffne(url string) error {
	return exec.Command("rundll32", "url.dll,FileProtocolHandler", url).Start()
}

func untaetig() (time.Duration, bool) {
	i := struct{ groesse, um uint32 }{8, 0}
	if ok, _, _ := getLastInput.Call(uintptr(unsafe.Pointer(&i))); ok == 0 {
		return 0, false
	}
	jetzt, _, _ := getTickCount.Call()
	return time.Duration(uint32(jetzt)-i.um) * time.Millisecond, true
}

const rechnerArt = "pc"

// tastatur fragt nach der Belegung im Fenster, das vorne ist: Windows merkt sie sich je Programm.
func tastatur() string {
	var pid uint32
	faden, _ := windows.GetWindowThreadProcessId(windows.GetForegroundWindow(), &pid)
	h, _, _ := getKeyboard.Call(uintptr(faden))
	if k := uint16(h >> 16); k>>12 != 0xf { // die obere Haelfte nennt die Tastatur, 0xf... ist eine Sonderform
		if s := kuerzelWindows(k); s != "-" {
			return s
		}
	}
	return kuerzelWindows(uint16(h))
}
