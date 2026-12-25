package main

import "strings"

// Fenster beschreibt das gerade aktive Fenster: Kennung des Programms und Titel.
type Fenster struct{ App, Titel string }

// Kennung (klein geschrieben, ohne Leer- und Sonderzeichen) -> Name auf dem CadDial
var programme = map[string]string{
	"solidcraft": "SolidCraft", "cadcraft": "CADCraft", "photocraft": "PhotoCraft",
	"vectorcraft": "VectorCraft", "filmcraft": "FilmCraft", "lightcraft": "LightCraft",
	"effectcraft": "EffectCraft", "anicraft": "AniCraft", "designcraft": "DesignCraft",
	"figcraft": "FigCraft", "texturecraft": "TextureCraft", "materialcraft": "MaterialCraft",
	"soundcraft": "SoundCraft", "wordcraft": "WordCraft", "deckcraft": "DeckCraft",
	"gridcraft": "GridCraft", "pdfcraft": "PdfCraft", "stencilcraft": "StencilCraft",
	"craftanything": "CraftAnything", "fusion": "Fusion", "fusion360": "Fusion",
	"autodeskfusion": "Fusion", "autodeskfusion360": "Fusion", "freecad": "FreeCAD",
	"onshape": "Onshape", "tinkercad": "Tinkercad",
}

var browser = []string{"firefox", "chrom", "brave", "edge", "opera", "vivaldi", "safari", "zen", "librewolf", "arc"}

func glatt(s string) string {
	return strings.Map(func(r rune) rune {
		if r >= 'a' && r <= 'z' || r >= '0' && r <= '9' {
			return r
		}
		return -1
	}, strings.ToLower(s))
}

func istBrowser(app string) bool {
	for _, teil := range strings.FieldsFunc(strings.ToLower(app), func(r rune) bool { return strings.ContainsRune(". -_", r) }) {
		for _, b := range browser {
			if teil == b || (len(b) > 4 || b == "edge") && strings.HasPrefix(teil, b) || teil == "msedge" {
				return true
			}
		}
	}
	return false
}

// erkenne liefert den Namen des Programms oder "", wenn CadDial es nicht kennt.
func erkenne(f Fenster) string {
	if istBrowser(f.App) {
		// Im Browser zaehlt nur ein eigenstaendiger Titelteil ("Teil 1 | Onshape"),
		// damit eine Webseite ueber SolidCraft nicht umschaltet.
		t := f.Titel
		for _, trenner := range []string{" | ", " - ", " — ", " – ", " · "} {
			t = strings.ReplaceAll(t, trenner, "\x00")
		}
		for _, teil := range strings.Split(t, "\x00") {
			if p := programme[glatt(teil)]; p != "" {
				return p
			}
		}
		return ""
	}
	// "ai.storyteller.photocraft", "Fusion360.exe", "photocraft-0.24.6-linux.AppImage", "freecad_freecad"
	app := strings.ToLower(f.App)
	if p := programme[glatt(strings.TrimSuffix(app, ".exe"))]; p != "" {
		return p
	}
	app = strings.NewReplacer("craft-anything", "craftanything", "craft_anything", "craftanything", "craft anything", "craftanything").Replace(app)
	for _, teil := range strings.FieldsFunc(app, func(r rune) bool { return strings.ContainsRune("._- /", r) }) {
		if p := programme[teil]; p != "" {
			return p
		}
	}
	return ""
}
