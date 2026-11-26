package config

import "testing"

func TestSaveLoad(t *testing.T) {
	t.Setenv("DLUMINA_CONFIG_DIR", t.TempDir())
	s, err := Load()
	if err != nil || s.Options.Level != 1 {
		t.Fatal(err, s)
	}
	s.Language = "it"
	s.Automations = append(s.Automations, Automation{ID: "a", Name: "Camera", Folder: "/in", Photos: true,
		Output: Output{Mode: OutputFolder, Folder: "/out"}})
	if err := Save(s); err != nil {
		t.Fatal(err)
	}
	s2, err := Load()
	if err != nil || s2.Language != "it" || len(s2.Automations) != 1 {
		t.Fatal(err, s2)
	}
}

func TestAutomationValidation(t *testing.T) {
	bad := Automation{Folder: "/in", Photos: true, Recursive: true, Output: Output{Mode: OutputFolder, Folder: "/in/out"}}
	if bad.Validate() == nil {
		t.Fatal("output inside watched folder must fail")
	}
	same := Automation{Folder: "/in", Photos: true, Output: Output{Mode: OutputFolder, Folder: "/in"}}
	if same.Validate() == nil {
		t.Fatal("same folder must fail")
	}
	none := Automation{Folder: "/in", Output: Output{Mode: OutputReplace}}
	if none.Validate() == nil {
		t.Fatal("no file types must fail")
	}
}
