cmake_minimum_required(VERSION 3.16)
project(sqlite_arabic VERSION 0.1.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

# The tests spell Arabic with \u escapes in narrow strings; MSVC encodes
# those in the execution character set unless told to use UTF-8.
if(MSVC)
  add_compile_options(/utf-8)
endif()

add_library(arabic SHARED
  src/arabic_utf8.c
  src/arabic_buf.c
  src/arabic_options.c
  src/arabic_norm.c
  src/arabic_stem.c
  src/arabic_token.c
  src/arabic_fts.c
)
target_include_directories(arabic PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(arabic SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
set_target_properties(arabic PROPERTIES
  OUTPUT_NAME arabic
  PREFIX ""
)
if(NOT WIN32)
  target_compile_options(arabic PRIVATE -fPIC)
endif()
target_compile_options(arabic PRIVATE
  $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-Wall -Wextra -Werror -Wno-unused-function>
)

# Static archive for sqlite3_auto_extension. Do not define SQLITE_CORE for
# that use. Define SQLITE_CORE only when linking this file into the SQLite
# amalgamation itself. See docs/design.md.
add_library(arabic_static STATIC
  src/arabic_utf8.c
  src/arabic_buf.c
  src/arabic_options.c
  src/arabic_norm.c
  src/arabic_stem.c
  src/arabic_token.c
  src/arabic_fts.c
)
target_include_directories(arabic_static PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(arabic_static SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
# MSVC names the DLL import library arabic.lib, so the archive needs another name there.
if(MSVC)
  set_target_properties(arabic_static PROPERTIES OUTPUT_NAME arabic_static)
else()
  set_target_properties(arabic_static PROPERTIES OUTPUT_NAME arabic)
endif()

enable_testing()
add_executable(test_core test/test_core.c test/check.c
  src/arabic_utf8.c src/arabic_buf.c src/arabic_options.c
  src/arabic_norm.c src/arabic_stem.c src/arabic_token.c)
target_include_directories(test_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/test)
target_include_directories(test_core SYSTEM PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
add_test(NAME test_core COMMAND test_core)
