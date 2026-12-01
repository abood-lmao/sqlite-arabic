# Unix build. On Windows use build.ps1 (zig cc, no GNU make required).

CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra -Werror -Wno-unused-function -fPIC
CPPFLAGS += -Isrc -isystem include

CORE = src/arabic_utf8.c src/arabic_buf.c src/arabic_options.c \
       src/arabic_norm.c src/arabic_stem.c src/arabic_token.c
EXT = $(CORE) src/arabic_fts.c

UNAME := $(shell uname -s)
ifeq ($(UNAME),Darwin)
  LIB = build/arabic.dylib
  SHARED = -dynamiclib
else
  LIB = build/arabic.so
  SHARED = -shared
endif

PYTHON ?= python3
SQLITE_SRC = build/sqlite-src/sqlite-amalgamation-3540100
SQLITE_FLAGS = -O2 -DSQLITE_ENABLE_FTS5 -DSQLITE_THREADSAFE=0 -I$(SQLITE_SRC)
# libdl is part of libSystem on macOS; passing -ldl fails on some toolchains.
SYS_LIBS = -lm
ifneq ($(UNAME),Darwin)
  SYS_LIBS += -ldl
endif

.PHONY: all test fuzz static shell static-example clean

all: $(LIB)

build:
	mkdir -p build

$(LIB): $(EXT) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SHARED) -o $@ $(EXT)

build/libarabic.a: $(CORE) src/arabic_fts.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c src/arabic_utf8.c -o build/arabic_utf8.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -c src/arabic_buf.c -o build/arabic_buf.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -c src/arabic_options.c -o build/arabic_options.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -c src/arabic_norm.c -o build/arabic_norm.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -c src/arabic_stem.c -o build/arabic_stem.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -c src/arabic_token.c -o build/arabic_token.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -c src/arabic_fts.c -o build/arabic_fts.o
	ar rcs $@ build/arabic_utf8.o build/arabic_buf.o build/arabic_options.o \
	  build/arabic_norm.o build/arabic_stem.o build/arabic_token.o build/arabic_fts.o

static: build/libarabic.a

build/test_core: test/test_core.c test/check.c $(CORE) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ test/test_core.c test/check.c $(CORE)

build/fuzz_harness: test/fuzz.c test/check.c $(CORE) | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -o $@ test/fuzz.c test/check.c $(CORE)

test: build/test_core
	./build/test_core

fuzz: build/fuzz_harness
	./build/fuzz_harness 15

$(SQLITE_SRC)/sqlite3.c: tools/fetch_sqlite.py
	$(PYTHON) tools/fetch_sqlite.py

build/sqlite3: $(SQLITE_SRC)/sqlite3.c | build
	$(CC) $(SQLITE_FLAGS) -o $@ $(SQLITE_SRC)/shell.c $(SQLITE_SRC)/sqlite3.c $(SYS_LIBS)

shell: build/sqlite3

build/static_app: examples/static_app.c $(EXT) $(SQLITE_SRC)/sqlite3.c | build
	$(CC) $(SQLITE_FLAGS) -std=c99 -Isrc -o $@ examples/static_app.c $(SQLITE_SRC)/sqlite3.c $(EXT) $(SYS_LIBS)

static-example: build/static_app
	./build/static_app

clean:
	rm -rf build
