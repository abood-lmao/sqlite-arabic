# Security

sqlite-arabic is a native library. Once a process loads it, a bug in the
tokenizer runs as that process. The extension does not open files, sockets, or
environment variables. It only reads the text SQLite passes in and writes
tokens back.

## Loading an extension

`sqlite3_load_extension` and Python's `enable_load_extension` turn off a
safety check. Any library loaded that way can run arbitrary code. Load this
extension only from a build you trust, and do not enable extension loading in
a process that evaluates SQL from untrusted people unless you have a separate
reason to trust every library those statements can name.

The SQL functions `arabic_normalize` and `arabic_tokens` do not execute their
input. Invalid UTF-8 is not decoded as a character: a bad byte is copied by
`arabic_normalize` and splits a token in the tokenizer. The decoder rejects
overlong encodings and UTF-16 surrogates.

## Reporting

If you believe you have found a vulnerability, open a private GitHub security
advisory on this repository, or email the address in the git history. Please
do not file a public issue for a crash or an out-of-bounds read until a fix
is released.

There is no bug bounty.
