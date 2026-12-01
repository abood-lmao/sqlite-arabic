/* An application that links SQLite and the tokenizer into one executable.
   Build with `make static-example` or `build.ps1 -Shell`. */

#include "sqlite3.h"

#include <stdio.h>

int sqlite3_arabic_init(sqlite3 *db, char **pzErr,
                        const sqlite3_api_routines *pApi);

static int run(sqlite3 *db, const char *sql) {
  char *err = 0;
  if (sqlite3_exec(db, sql, 0, 0, &err) != SQLITE_OK) {
    fprintf(stderr, "%s\n", err ? err : "error");
    sqlite3_free(err);
    return 1;
  }
  return 0;
}

int main(void) {
  sqlite3 *db = 0;
  sqlite3_stmt *stmt = 0;
  int found = 0;

  /* Every connection opened after this call gets the tokenizer. The cast
     is the one the SQLite documentation uses for sqlite3_auto_extension. */
  if (sqlite3_auto_extension((void (*)(void))sqlite3_arabic_init) != SQLITE_OK) {
    return 1;
  }
  if (sqlite3_open(":memory:", &db) != SQLITE_OK) return 1;
  if (run(db, "CREATE VIRTUAL TABLE docs USING fts5(body, tokenize = 'arabic');") ||
      run(db, "INSERT INTO docs(body) VALUES ('ذهب الطالب إلى المدرسة');")) {
    sqlite3_close(db);
    return 1;
  }
  if (sqlite3_prepare_v2(db,
                         "SELECT highlight(docs, 0, '[', ']') FROM docs "
                         "WHERE docs MATCH 'الى المدرسه'",
                         -1, &stmt, 0) != SQLITE_OK) {
    sqlite3_close(db);
    return 1;
  }
  while (sqlite3_step(stmt) == SQLITE_ROW) {
    printf("%s\n", (const char *)sqlite3_column_text(stmt, 0));
    found++;
  }
  sqlite3_finalize(stmt);
  sqlite3_close(db);
  return found == 1 ? 0 : 1;
}
