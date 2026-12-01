//go:build !cgo

package sqlitearabic

import "testing"

func TestOpenWithoutCgo(t *testing.T) {
	db, err := Open(":memory:")
	if err == nil {
		db.Close()
		t.Fatal("Open without cgo returned a database")
	}
}
