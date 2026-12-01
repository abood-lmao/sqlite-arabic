param(
    [switch]$Test,
    [switch]$Cross,
    [switch]$Fuzz,
    [switch]$Shell
)

$ErrorActionPreference = "Stop"
$Root = $PSScriptRoot
Set-Location $Root
$Build = Join-Path $Root "build"
New-Item -ItemType Directory -Force -Path $Build | Out-Null

$cflags = @(
    "-std=c99", "-O2", "-Wall", "-Wextra", "-Werror",
    "-Wno-unused-function",
    "-Isrc", "-isystem", "include"
)
$core = @(
    "src/arabic_utf8.c",
    "src/arabic_buf.c",
    "src/arabic_options.c",
    "src/arabic_norm.c",
    "src/arabic_stem.c",
    "src/arabic_token.c"
)
$ext = $core + @("src/arabic_fts.c")

function Invoke-Cc {
    param([string[]]$CcArgs)
    & python -m ziglang cc @CcArgs
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Invoke-Cc ($cflags + @("-shared", "-o", (Join-Path $Build "arabic.dll")) + $ext)
Write-Output "built build/arabic.dll"

if ($Test -or $Fuzz) {
    Invoke-Cc ($cflags + @(
        "-o", (Join-Path $Build "test_core.exe"),
        "test/test_core.c", "test/check.c"
    ) + $core)
    & (Join-Path $Build "test_core.exe")
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($Fuzz) {
    Invoke-Cc ($cflags + @(
        "-o", (Join-Path $Build "fuzz_harness.exe"),
        "test/fuzz.c", "test/check.c"
    ) + $core)
    & (Join-Path $Build "fuzz_harness.exe") "5"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if ($Shell) {
    $src = (& python tools/fetch_sqlite.py)
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $sqliteFlags = @("-O2", "-DSQLITE_ENABLE_FTS5", "-DSQLITE_THREADSAFE=0", "-I$src")
    Invoke-Cc ($sqliteFlags + @(
        "-o", (Join-Path $Build "sqlite3.exe"),
        "$src/shell.c", "$src/sqlite3.c"
    ))
    Write-Output "built build/sqlite3.exe"
    Invoke-Cc ($sqliteFlags + @(
        "-std=c99", "-Isrc",
        "-o", (Join-Path $Build "static_app.exe"),
        "examples/static_app.c", "$src/sqlite3.c"
    ) + $ext)
    & (Join-Path $Build "static_app.exe") | Out-Null
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    Write-Output "built and ran build/static_app.exe"
}

if ($Cross) {
    Invoke-Cc ($cflags + @(
        "-target", "x86_64-linux-gnu", "-shared", "-fPIC",
        "-o", (Join-Path $Build "arabic.so")
    ) + $ext)
    Write-Output "built build/arabic.so"
    Invoke-Cc ($cflags + @(
        "-target", "x86_64-linux-musl", "-static",
        "-o", (Join-Path $Build "test_core_linux"),
        "test/test_core.c", "test/check.c"
    ) + $core)
    Write-Output "built build/test_core_linux"
    Invoke-Cc ($cflags + @(
        "-target", "aarch64-macos", "-shared",
        "-o", (Join-Path $Build "arabic.dylib")
    ) + $ext)
    Write-Output "built build/arabic.dylib"
}
