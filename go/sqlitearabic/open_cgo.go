//go:build cgo

package sqlitearabic

import (
	"database/sql"
	"sync"

	sqlite3 "github.com/mattn/go-sqlite3"
)

const driverName = "sqlite3_arabic"

var registerOnce sync.Once
var registerErr error

func register() error {
	registerOnce.Do(func() {
		path, err := ExtensionPath()
		if err != nil {
			registerErr = err
			return
		}
		sql.Register(driverName, &sqlite3.SQLiteDriver{
			ConnectHook: func(conn *sqlite3.SQLiteConn) error {
				return conn.LoadExtension(path, "sqlite3_arabic_init")
			},
		})
	})
	return registerErr
}

// Open opens a SQLite database and loads the arabic tokenizer.
func Open(dsn string) (*sql.DB, error) {
	if err := register(); err != nil {
		return nil, err
	}
	return sql.Open(driverName, dsn)
}
