package main

import "strings"

// Damit Y und Z und die Sonderzeichen stimmen, muss CadDial wissen, welche Tastatur am
// Computer eingestellt ist. Kuerzel wie LAYOUTS in settings.h, "-" = unbekannt.

func systemZeile() string {
	return "SYSTEM\t" + rechnerArt + "\t" + tastatur()
}

// kuerzel uebersetzt die Laenderkuerzel von Linux ("de", "gb", "ch(fr)", "us+intl").
func kuerzel(xkb string) string {
	xkb = strings.ToLower(strings.TrimSpace(xkb))
	if i := strings.IndexAny(xkb, "+(,:"); i >= 0 {
		xkb = xkb[:i]
	}
	switch xkb {
	case "de", "at", "hr", "si", "ba", "rs", "sk", "cz": // Y und Z liegen dort wie bei uns
		return "de"
	case "us", "gb", "en", "ie", "au", "nz", "za", "in", "pl", "nl", "ph", "sg":
		return "en"
	case "es", "latam":
		return "es"
	case "ch":
		return "ch"
	case "fr", "be":
		return "fr"
	case "it", "pt", "hu", "br":
		return xkb
	case "se", "fi":
		return "sv"
	case "dk", "no":
		return "da"
	}
	return "-"
}

// Windows: Nummer der Tastaturbelegung, z. B. 0x0407 = Deutsch (Deutschland)
func kuerzelWindows(id uint16) string {
	switch id {
	case 0x0807, 0x100c, 0x0810:
		return "ch"
	case 0x0416:
		return "br"
	}
	switch id & 0x3ff {
	case 0x07, 0x1a, 0x24, 0x1b, 0x05: // auch Kroatisch, Slowenisch, Slowakisch, Tschechisch
		return "de"
	case 0x09, 0x13, 0x15:
		return "en"
	case 0x0a:
		return "es"
	case 0x0c:
		return "fr"
	case 0x10:
		return "it"
	case 0x16:
		return "pt"
	case 0x1d, 0x0b:
		return "sv"
	case 0x06, 0x14:
		return "da"
	case 0x0e:
		return "hu"
	}
	return "-"
}

// Mac: "com.apple.keylayout.German", "com.apple.keylayout.SwissGerman", "com.apple.keylayout.US"
func kuerzelMac(name string) string {
	name = strings.ToLower(strings.TrimSpace(name))
	name = name[strings.LastIndex(name, ".")+1:]
	for _, p := range []struct{ teil, k string }{
		{"swiss", "ch"}, {"brazil", "br"}, {"abnt", "br"}, {"german", "de"}, {"austrian", "de"}, {"croatian", "de"}, {"slovenian", "de"}, {"czech", "de"}, {"slovak", "de"},
		{"spanish", "es"}, {"french", "fr"}, {"belgian", "fr"}, {"azerty", "fr"}, {"italian", "it"}, {"portuguese", "pt"},
		{"swedish", "sv"}, {"finnish", "sv"}, {"danish", "da"}, {"norwegian", "da"}, {"hungarian", "hu"},
		{"abc-qwertz", "de"}, {"abc-azerty", "fr"}, {"british", "en"}, {"abc", "en"}, {"australian", "en"}, {"irish", "en"}, {"canadian", "en"}, {"dutch", "en"}, {"polish", "en"},
	} {
		if strings.Contains(name, p.teil) {
			return p.k
		}
	}
	if strings.HasPrefix(name, "us") {
		return "en"
	}
	return "-"
}
