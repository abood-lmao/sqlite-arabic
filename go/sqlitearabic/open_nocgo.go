//go:build !cgo

package sqlitearabic

import (
	"database/sql"
	"errors"
)

// Open needs cgo so it can link github.com/mattn/go-sqlite3 and call
// sqlite3_load_extension. ExtensionPath still works without cgo.
func Open(dsn string) (*sql.DB, error) {
	return nil, errors.New("sqlitearabic.Open requires cgo; the pure-Go SQLite drivers cannot load this C extension")
}
