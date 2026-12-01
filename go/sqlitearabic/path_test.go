package sqlitearabic

import (
	"os"
	"testing"
)

func TestExtensionPath(t *testing.T) {
	path, err := ExtensionPath()
	if err != nil {
		t.Fatal(err)
	}
	info, err := os.Stat(path)
	if err != nil {
		t.Fatal(err)
	}
	if info.IsDir() {
		t.Fatalf("%s is a directory", path)
	}
}
