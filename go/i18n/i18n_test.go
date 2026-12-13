package i18n

import "testing"

func TestSameKeysInEveryLanguage(t *testing.T) {
	for lang, cat := range catalogs {
		for k := range catalogs["en"] {
			if _, ok := cat[k]; !ok {
				t.Errorf("%s: missing %q", lang, k)
			}
		}
		for k := range cat {
			if _, ok := catalogs["en"][k]; !ok {
				t.Errorf("%s: extra key %q", lang, k)
			}
		}
	}
}

func TestResolve(t *testing.T) {
	if Resolve("it") != "it" || Resolve("en") != "en" {
		t.Fatal("explicit choice not kept")
	}
	if l := Resolve("xx"); l != System() {
		t.Fatalf("unknown preference: got %q, want the system language", l)
	}
}

func TestBase(t *testing.T) {
	for in, want := range map[string]string{"it_IT.UTF-8": "it", "en-US": "en", "it": "it", "C": "", "POSIX": "", "de_DE@euro": "de"} {
		if got := base(in); got != want {
			t.Errorf("base(%q) = %q, want %q", in, got, want)
		}
	}
}

func TestT(t *testing.T) {
	if got := T("it", "summary", 3, 1, 0, "2 MB", 40.0); got != "3 ottimizzati, 1 saltati, 0 non riusciti — risparmiati 2 MB (40%)" {
		t.Fatalf("got %q", got)
	}
	if got := T("fr", "menu.help"); got != "Help" {
		t.Fatalf("fallback to English: got %q", got)
	}
}
