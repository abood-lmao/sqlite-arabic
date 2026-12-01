// Package sqlitearabic loads the sqlite-arabic FTS5 extension.
//
// The extension is a C library. Open uses github.com/mattn/go-sqlite3, which
// needs cgo and a C compiler, and calls sqlite3_load_extension. A pure-Go
// SQLite driver such as modernc.org/sqlite cannot load a C extension, because
// it does not link the C SQLite library. Use this package, the Python helper,
// or the sqlite3 shell for those builds.
//
// go-sqlite3 compiles FTS5 only with the sqlite_fts5 build tag:
//
//	go test -tags sqlite_fts5 ./...
//
//	db, err := sqlitearabic.Open(":memory:")
//	_, err = db.Exec(`CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic')`)
package sqlitearabic
