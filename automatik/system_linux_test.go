package main

import "testing"

func TestGnomeListe(t *testing.T) {
	id := "'" + gnomeID + "'"
	for _, c := range []struct {
		vorher string
		an     bool
		soll   string
	}{
		{"@as []\n", true, "[" + id + "]"},
		{"['a@b', 'c@d']\n", true, "['a@b', 'c@d', " + id + "]"},
		{"['a@b', " + id + "]", true, "['a@b', " + id + "]"},
		{"['a@b', " + id + "]", false, "['a@b']"},
		{"[" + id + "]", false, "[]"},
	} {
		if ist := gnomeListe(c.vorher, c.an); ist != c.soll {
			t.Errorf("%q: %q statt %q", c.vorher, ist, c.soll)
		}
	}
}
