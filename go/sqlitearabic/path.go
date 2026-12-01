package sqlitearabic

import (
	"fmt"
	"os"
	"path/filepath"
	"runtime"
)

// ExtensionPath finds arabic.dll, arabic.so, or arabic.dylib.
// SQLITE_ARABIC_PATH wins. Otherwise the search walks up from this source
// file and from the working directory, looking in a build directory.
func ExtensionPath() (string, error) {
	if env := os.Getenv("SQLITE_ARABIC_PATH"); env != "" {
		info, err := os.Stat(env)
		if err != nil || info.IsDir() {
			return "", fmt.Errorf("SQLITE_ARABIC_PATH is not a file: %s", env)
		}
		return env, nil
	}
	names := []string{"arabic.dll", "arabic.so", "libarabic.so", "arabic.dylib", "libarabic.dylib"}
	var roots []string
	if _, file, _, ok := runtime.Caller(0); ok {
		dir := filepath.Dir(file)
		for i := 0; i < 6; i++ {
			roots = append(roots, dir)
			next := filepath.Dir(dir)
			if next == dir {
				break
			}
			dir = next
		}
	}
	if cwd, err := os.Getwd(); err == nil {
		dir := cwd
		for i := 0; i < 6; i++ {
			roots = append(roots, dir)
			next := filepath.Dir(dir)
			if next == dir {
				break
			}
			dir = next
		}
	}
	for _, root := range roots {
		for _, name := range names {
			candidate := filepath.Join(root, "build", name)
			info, err := os.Stat(candidate)
			if err == nil && !info.IsDir() {
				return candidate, nil
			}
		}
	}
	return "", fmt.Errorf("arabic extension not found; build it or set SQLITE_ARABIC_PATH")
}
