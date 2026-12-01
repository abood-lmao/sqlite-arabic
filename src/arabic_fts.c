/*
   Loadable FTS5 tokenizer "arabic" plus the scalar functions
   arabic_normalize(), arabic_tokens() and arabic_version(), and the
   eponymous table-valued function arabic_tokens().

   Registered with the legacy fts5_tokenizer object, not fts5_tokenizer_v2.
   SQLite 3.47 added fts5_tokenizer_v2 and the fts5_api methods behind
   iVersion >= 3. The legacy xCreateTokenizer is still accepted there, and
   it is the only registration call in older libraries (Ubuntu 24.04 ships
   3.45). One binary therefore loads in 3.45, in the 3.49 that Python 3.13
   on Windows bundles, and in 3.54. This tokenizer does not use locales.
*/

#include "sqlite3ext.h"
SQLITE_EXTENSION_INIT1

#include "arabic.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct ArabicTok {
  ArabicOptions opt;
} ArabicTok;

static int tok_create(void *unused, const char **azArg, int nArg,
                      Fts5Tokenizer **ppOut) {
  ArabicTok *t;
  ArabicOptions opt;
  char err[128];
  (void)unused;
  *ppOut = 0;
  arabic_options_default(&opt);
  if (arabic_options_parse_argv(&opt, nArg, azArg, err, (int)sizeof err) !=
      ARABIC_OK) {
    return SQLITE_ERROR;
  }
  t = (ArabicTok *)sqlite3_malloc(sizeof(*t));
  if (!t) return SQLITE_NOMEM;
  t->opt = opt;
  *ppOut = (Fts5Tokenizer *)t;
  return SQLITE_OK;
}

static void tok_delete(Fts5Tokenizer *p) { sqlite3_free(p); }

typedef struct Bridge {
  int (*xToken)(void *, int, const char *, int, int, int);
  void *ctx;
  int rc;
} Bridge;

static int bridge_emit(void *ctx, const unsigned char *tok, int nTok,
                       int start, int end) {
  Bridge *b = (Bridge *)ctx;
  int rc = b->xToken(b->ctx, 0, (const char *)tok, nTok, start, end);
  if (rc != SQLITE_OK) {
    b->rc = rc;
    return 1;
  }
  return 0;
}

static int tok_tokenize(Fts5Tokenizer *p, void *ctx, int flags,
                        const char *pText, int nText,
                        int (*xToken)(void *, int, const char *, int, int, int)) {
  ArabicTok *t = (ArabicTok *)p;
  Bridge b;
  int rc;
  b.xToken = xToken;
  b.ctx = ctx;
  b.rc = SQLITE_OK;
  if (nText < 0) nText = 0;
  if (nText > 0 && !pText) return SQLITE_MISUSE;
  rc = arabic_tokenize(&t->opt, (const unsigned char *)pText, nText, flags,
                       bridge_emit, &b);
  if (b.rc != SQLITE_OK) return b.rc;
  if (rc == ARABIC_OK || rc == ARABIC_ABORT) return SQLITE_OK;
  if (rc == ARABIC_NOMEM) return SQLITE_NOMEM;
  if (rc == ARABIC_TOOBIG) return SQLITE_TOOBIG;
  return SQLITE_ERROR;
}

static void fail_rc(sqlite3_context *ctx, int rc, const char *msg) {
  if (rc == ARABIC_NOMEM) sqlite3_result_error_nomem(ctx);
  else if (rc == ARABIC_TOOBIG) sqlite3_result_error_toobig(ctx);
  else sqlite3_result_error(ctx, msg, -1);
}

static int read_options(sqlite3_value *v, ArabicOptions *opt, char *err, int nerr) {
  const unsigned char *s;
  arabic_options_default(opt);
  if (!v || sqlite3_value_type(v) == SQLITE_NULL) return ARABIC_OK;
  s = sqlite3_value_text(v);
  if (!s) return ARABIC_OK;
  return arabic_options_parse(opt, (const char *)s, err, nerr);
}

static void norm_sql(sqlite3_context *ctx, int argc, sqlite3_value **argv) {
  ArabicOptions opt;
  char err[128];
  ArabicBuf buf;
  const unsigned char *in;
  int n, rc;
  if (sqlite3_value_type(argv[0]) == SQLITE_NULL) {
    sqlite3_result_null(ctx);
    return;
  }
  if (read_options(argc > 1 ? argv[1] : 0, &opt, err, (int)sizeof err) !=
      ARABIC_OK) {
    sqlite3_result_error(ctx, err[0] ? err : "invalid options", -1);
    return;
  }
  in = sqlite3_value_text(argv[0]);
  n = sqlite3_value_bytes(argv[0]);
  if (!in) {
    sqlite3_result_null(ctx);
    return;
  }
  arabic_buf_init(&buf);
  rc = arabic_normalize(&opt, in, n, &buf);
  if (rc != ARABIC_OK) {
    arabic_buf_free(&buf);
    fail_rc(ctx, rc, "arabic_normalize failed");
    return;
  }
  if (buf.n == 0 || !buf.p) {
    arabic_buf_free(&buf);
    sqlite3_result_text(ctx, "", 0, SQLITE_STATIC);
    return;
  }
  sqlite3_result_text(ctx, (char *)buf.p, buf.n, free);
}

static int json_append(ArabicBuf *b, const char *s) {
  return arabic_buf_append(b, (const unsigned char *)s, (int)strlen(s));
}

static int json_string(ArabicBuf *b, const unsigned char *s, int n) {
  int i, rc;
  if ((rc = json_append(b, "\"")) != ARABIC_OK) return rc;
  for (i = 0; i < n; i++) {
    unsigned char c = s[i];
    char esc[8];
    if (c == '"' || c == '\\') {
      esc[0] = '\\';
      esc[1] = (char)c;
      if ((rc = arabic_buf_append(b, (unsigned char *)esc, 2)) != ARABIC_OK)
        return rc;
    } else if (c < 0x20) {
      int k = snprintf(esc, sizeof esc, "\\u%04x", c);
      if (k < 0 || k >= (int)sizeof esc) return ARABIC_BADARG;
      if ((rc = arabic_buf_append(b, (unsigned char *)esc, k)) != ARABIC_OK)
        return rc;
    } else if ((rc = arabic_buf_append(b, &c, 1)) != ARABIC_OK) {
      return rc;
    }
  }
  return json_append(b, "\"");
}

typedef struct JsonCollect {
  ArabicBuf buf;
  int first;
  int rc;
} JsonCollect;

static int json_emit(void *ctx, const unsigned char *tok, int nTok, int start,
                     int end) {
  JsonCollect *c = (JsonCollect *)ctx;
  char nums[64];
  int rc;
  if (c->rc != ARABIC_OK) return 1;
  if (!c->first) {
    rc = json_append(&c->buf, ",");
    if (rc != ARABIC_OK) {
      c->rc = rc;
      return 1;
    }
  }
  c->first = 0;
  rc = json_append(&c->buf, "{\"token\":");
  if (rc == ARABIC_OK) rc = json_string(&c->buf, tok, nTok);
  if (rc != ARABIC_OK) {
    c->rc = rc;
    return 1;
  }
  snprintf(nums, sizeof nums, ",\"start\":%d,\"end\":%d}", start, end);
  rc = json_append(&c->buf, nums);
  if (rc != ARABIC_OK) {
    c->rc = rc;
    return 1;
  }
  return 0;
}

static void tokens_sql(sqlite3_context *ctx, int argc, sqlite3_value **argv) {
  ArabicOptions opt;
  char err[128];
  JsonCollect c;
  const unsigned char *in;
  int n, rc;
  if (sqlite3_value_type(argv[0]) == SQLITE_NULL) {
    sqlite3_result_null(ctx);
    return;
  }
  if (read_options(argc > 1 ? argv[1] : 0, &opt, err, (int)sizeof err) !=
      ARABIC_OK) {
    sqlite3_result_error(ctx, err[0] ? err : "invalid options", -1);
    return;
  }
  in = sqlite3_value_text(argv[0]);
  n = sqlite3_value_bytes(argv[0]);
  if (!in) {
    sqlite3_result_null(ctx);
    return;
  }
  memset(&c, 0, sizeof c);
  arabic_buf_init(&c.buf);
  c.first = 1;
  c.rc = json_append(&c.buf, "[");
  if (c.rc == ARABIC_OK) {
    rc = arabic_tokenize(&opt, in, n, ARABIC_TOKENIZE_DOCUMENT, json_emit, &c);
    if (c.rc != ARABIC_OK) rc = c.rc;
    else if (rc == ARABIC_ABORT) rc = ARABIC_OK;
    if (rc == ARABIC_OK) c.rc = json_append(&c.buf, "]");
  } else {
    rc = c.rc;
  }
  if (rc != ARABIC_OK) {
    arabic_buf_free(&c.buf);
    fail_rc(ctx, rc, "arabic_tokens failed");
    return;
  }
  sqlite3_result_text(ctx, (char *)c.buf.p, c.buf.n, free);
}

static void version_sql(sqlite3_context *ctx, int argc, sqlite3_value **argv) {
  (void)argc;
  (void)argv;
  sqlite3_result_text(ctx, arabic_version(), -1, SQLITE_STATIC);
}

typedef struct TokRow {
  int start;
  int end;
  int off;
  int len;
} TokRow;

typedef struct TokVtab {
  sqlite3_vtab base;
} TokVtab;

typedef struct TokCur {
  sqlite3_vtab_cursor base;
  unsigned char *blob;
  TokRow *rows;
  int n;
  int i;
} TokCur;

typedef struct RowCollect {
  ArabicBuf blob;
  TokRow *rows;
  int n;
  int cap;
  int rc;
} RowCollect;

static int row_emit(void *ctx, const unsigned char *tok, int nTok, int start,
                    int end) {
  RowCollect *c = (RowCollect *)ctx;
  TokRow *grown;
  int off;
  if (c->rc != ARABIC_OK) return 1;
  off = c->blob.n;
  c->rc = arabic_buf_append(&c->blob, tok, nTok);
  if (c->rc != ARABIC_OK) return 1;
  if (c->n >= c->cap) {
    int cap;
    /* Same ceiling as ArabicBuf: the row table is not allowed to pass 512 MiB. */
    if (c->cap <= 0) {
      cap = 16;
    } else if (c->cap > (1024 * 1024 * 256) / (int)sizeof(TokRow)) {
      c->rc = ARABIC_TOOBIG;
      return 1;
    } else {
      cap = c->cap * 2;
    }
    grown = (TokRow *)realloc(c->rows, (size_t)cap * sizeof(TokRow));
    if (!grown) {
      c->rc = ARABIC_NOMEM;
      return 1;
    }
    c->rows = grown;
    c->cap = cap;
  }
  c->rows[c->n].start = start;
  c->rows[c->n].end = end;
  c->rows[c->n].off = off;
  c->rows[c->n].len = nTok;
  c->n++;
  return 0;
}

static int tokens_connect(sqlite3 *db, void *aux, int argc,
                          const char *const *argv, sqlite3_vtab **pp,
                          char **pzErr) {
  TokVtab *v;
  int rc;
  (void)aux;
  (void)argc;
  (void)argv;
  (void)pzErr;
  v = (TokVtab *)sqlite3_malloc(sizeof(*v));
  if (!v) return SQLITE_NOMEM;
  memset(v, 0, sizeof(*v));
  rc = sqlite3_declare_vtab(
      db,
      "CREATE TABLE x(token TEXT, start INTEGER, end_offset INTEGER, "
      "input HIDDEN, options HIDDEN)");
  if (rc != SQLITE_OK) {
    sqlite3_free(v);
    return rc;
  }
  *pp = &v->base;
  return SQLITE_OK;
}

static int tokens_disconnect(sqlite3_vtab *p) {
  sqlite3_free(p);
  return SQLITE_OK;
}

static int tokens_best_index(sqlite3_vtab *tab, sqlite3_index_info *info) {
  int i;
  int iInput = -1;
  int iOpt = -1;
  (void)tab;
  for (i = 0; i < info->nConstraint; i++) {
    if (!info->aConstraint[i].usable) continue;
    if (info->aConstraint[i].op != SQLITE_INDEX_CONSTRAINT_EQ) continue;
    if (info->aConstraint[i].iColumn == 3 && iInput < 0) iInput = i;
    if (info->aConstraint[i].iColumn == 4 && iOpt < 0) iOpt = i;
  }
  if (iInput < 0) {
    info->estimatedCost = 1e18;
    info->estimatedRows = 1;
    info->idxNum = 0;
    return SQLITE_OK;
  }
  info->aConstraintUsage[iInput].argvIndex = 1;
  info->aConstraintUsage[iInput].omit = 1;
  if (iOpt >= 0) {
    info->aConstraintUsage[iOpt].argvIndex = 2;
    info->aConstraintUsage[iOpt].omit = 1;
    info->idxNum = 2;
  } else {
    info->idxNum = 1;
  }
  info->estimatedCost = 8;
  info->estimatedRows = 8;
  return SQLITE_OK;
}

static int tokens_open(sqlite3_vtab *tab, sqlite3_vtab_cursor **pp) {
  TokCur *c;
  (void)tab;
  c = (TokCur *)sqlite3_malloc(sizeof(*c));
  if (!c) return SQLITE_NOMEM;
  memset(c, 0, sizeof(*c));
  *pp = &c->base;
  return SQLITE_OK;
}

static int tokens_close(sqlite3_vtab_cursor *cur) {
  TokCur *c = (TokCur *)cur;
  free(c->blob);
  free(c->rows);
  sqlite3_free(c);
  return SQLITE_OK;
}

static void cur_reset(TokCur *c) {
  free(c->blob);
  free(c->rows);
  c->blob = 0;
  c->rows = 0;
  c->n = 0;
  c->i = 0;
}

static int tokens_filter(sqlite3_vtab_cursor *cur, int idxNum, const char *idxStr,
                         int argc, sqlite3_value **argv) {
  TokCur *c = (TokCur *)cur;
  ArabicOptions opt;
  char err[128];
  RowCollect col;
  const unsigned char *in = 0;
  int n = 0;
  int rc;
  (void)idxStr;
  cur_reset(c);
  if (idxNum == 0 || argc < 1 || sqlite3_value_type(argv[0]) == SQLITE_NULL) {
    return SQLITE_OK;
  }
  if (read_options(idxNum >= 2 && argc >= 2 ? argv[1] : 0, &opt, err,
                   (int)sizeof err) != ARABIC_OK) {
    sqlite3_free(cur->pVtab->zErrMsg);
    cur->pVtab->zErrMsg = sqlite3_mprintf("%s", err[0] ? err : "invalid options");
    return SQLITE_ERROR;
  }
  in = sqlite3_value_text(argv[0]);
  n = sqlite3_value_bytes(argv[0]);
  if (!in) return SQLITE_OK;
  memset(&col, 0, sizeof col);
  arabic_buf_init(&col.blob);
  rc = arabic_tokenize(&opt, in, n, ARABIC_TOKENIZE_DOCUMENT, row_emit, &col);
  if (col.rc != ARABIC_OK) rc = col.rc;
  else if (rc == ARABIC_ABORT) rc = ARABIC_OK;
  if (rc != ARABIC_OK) {
    arabic_buf_free(&col.blob);
    free(col.rows);
    if (rc == ARABIC_NOMEM) return SQLITE_NOMEM;
    if (rc == ARABIC_TOOBIG) return SQLITE_TOOBIG;
    return SQLITE_ERROR;
  }
  c->blob = col.blob.p;
  c->rows = col.rows;
  c->n = col.n;
  c->i = 0;
  return SQLITE_OK;
}

static int tokens_next(sqlite3_vtab_cursor *cur) {
  ((TokCur *)cur)->i++;
  return SQLITE_OK;
}

static int tokens_eof(sqlite3_vtab_cursor *cur) {
  TokCur *c = (TokCur *)cur;
  return c->i >= c->n;
}

static int tokens_column(sqlite3_vtab_cursor *cur, sqlite3_context *ctx, int i) {
  TokCur *c = (TokCur *)cur;
  TokRow *r;
  if (c->i < 0 || c->i >= c->n) return SQLITE_OK;
  r = &c->rows[c->i];
  if (i == 0) {
    sqlite3_result_text(ctx, (char *)c->blob + r->off, r->len, SQLITE_TRANSIENT);
  } else if (i == 1) {
    sqlite3_result_int(ctx, r->start);
  } else if (i == 2) {
    sqlite3_result_int(ctx, r->end);
  }
  return SQLITE_OK;
}

static int tokens_rowid(sqlite3_vtab_cursor *cur, sqlite3_int64 *pRowid) {
  *pRowid = (sqlite3_int64)((TokCur *)cur)->i + 1;
  return SQLITE_OK;
}

static sqlite3_module tokens_module = {
    0,
    0,
    tokens_connect,
    tokens_best_index,
    tokens_disconnect,
    tokens_disconnect,
    tokens_open,
    tokens_close,
    tokens_filter,
    tokens_next,
    tokens_eof,
    tokens_column,
    tokens_rowid,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

static int create_fn(sqlite3 *db, const char *name, int nArg,
                     void (*x)(sqlite3_context *, int, sqlite3_value **)) {
  int flags = SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_INNOCUOUS;
  int rc = sqlite3_create_function(db, name, nArg, flags, 0, x, 0, 0);
  if (rc != SQLITE_OK) {
    flags = SQLITE_UTF8 | SQLITE_DETERMINISTIC;
    rc = sqlite3_create_function(db, name, nArg, flags, 0, x, 0, 0);
  }
  return rc;
}

static fts5_api *fts5_api_from_db(sqlite3 *db) {
  fts5_api *api = 0;
  sqlite3_stmt *stmt = 0;
  if (sqlite3_prepare_v2(db, "SELECT fts5(?1)", -1, &stmt, 0) != SQLITE_OK) {
    return 0;
  }
  sqlite3_bind_pointer(stmt, 1, (void *)&api, "fts5_api_ptr", 0);
  sqlite3_step(stmt);
  sqlite3_finalize(stmt);
  return api;
}

#if defined(_WIN32) && !defined(SQLITE_CORE)
__declspec(dllexport)
#endif
int sqlite3_arabic_init(sqlite3 *db, char **pzErr,
                        const sqlite3_api_routines *pApi) {
  fts5_api *fts;
  fts5_tokenizer tok;
  int rc;
  SQLITE_EXTENSION_INIT2(pApi);
  (void)pzErr;
  rc = create_fn(db, "arabic_normalize", 1, norm_sql);
  if (rc == SQLITE_OK) rc = create_fn(db, "arabic_normalize", 2, norm_sql);
  if (rc == SQLITE_OK) rc = create_fn(db, "arabic_tokens", 1, tokens_sql);
  if (rc == SQLITE_OK) rc = create_fn(db, "arabic_tokens", 2, tokens_sql);
  if (rc == SQLITE_OK) rc = create_fn(db, "arabic_version", 0, version_sql);
  if (rc == SQLITE_OK) {
    rc = sqlite3_create_module(db, "arabic_tokens", &tokens_module, 0);
  }
  if (rc != SQLITE_OK) return rc;

  fts = fts5_api_from_db(db);
  if (!fts || fts->iVersion < 2) {
    /* Scalar functions still work. CREATE VIRTUAL TABLE ... tokenize=arabic
       will fail later with "no such tokenizer". */
    return SQLITE_OK;
  }
  memset(&tok, 0, sizeof tok);
  tok.xCreate = tok_create;
  tok.xDelete = tok_delete;
  tok.xTokenize = tok_tokenize;
  rc = fts->xCreateTokenizer(fts, "arabic", 0, &tok, 0);
  if (rc != SQLITE_OK) {
    fts5_tokenizer existing;
    void *user = 0;
    memset(&existing, 0, sizeof existing);
    if (fts->xFindTokenizer &&
        fts->xFindTokenizer(fts, "arabic", &user, &existing) == SQLITE_OK) {
      return SQLITE_OK;
    }
    if (pzErr) *pzErr = sqlite3_mprintf("could not register the arabic tokenizer");
    return rc;
  }
  return SQLITE_OK;
}
