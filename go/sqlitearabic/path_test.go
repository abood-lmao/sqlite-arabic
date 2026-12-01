package sqlitearabic

import (
	"os"
	"runtime"
	"strings"
	"testing"
)

func TestLibraryNames(t *testing.T) {
	names := libraryNames()
	if len(names) == 0 {
		t.Fatal("no library names")
	}
	switch runtime.GOOS {
	case "windows":
		if names[0] != "arabic.dll" {
			t.Fatalf("first name = %s", names[0])
		}
	case "darwin":
		if !strings.HasSuffix(names[0], ".dylib") {
			t.Fatalf("first name = %s", names[0])
		}
	default:
		if !strings.HasSuffix(names[0], ".so") {
			t.Fatalf("first name = %s", names[0])
		}
	}
}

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
