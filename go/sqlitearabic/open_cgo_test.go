//go:build cgo

package sqlitearabic

import "testing"

func TestSearch(t *testing.T) {
	db, err := Open(":memory:")
	if err != nil {
		t.Fatal(err)
	}
	defer db.Close()
	if _, err := db.Exec(`CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic')`); err != nil {
		t.Fatal(err)
	}
	if _, err := db.Exec(`INSERT INTO docs(body) VALUES (?)`, "إلى المدرسة"); err != nil {
		t.Fatal(err)
	}
	var n int
	if err := db.QueryRow(`SELECT count(*) FROM docs WHERE docs MATCH ?`, "الى المدرسه").Scan(&n); err != nil {
		t.Fatal(err)
	}
	if n != 1 {
		t.Fatalf("matches = %d", n)
	}
	var norm string
	if err := db.QueryRow(`SELECT arabic_normalize(?)`, "القرآن").Scan(&norm); err != nil {
		t.Fatal(err)
	}
	if norm != "القران" {
		t.Fatalf("normalize = %q", norm)
	}
}
