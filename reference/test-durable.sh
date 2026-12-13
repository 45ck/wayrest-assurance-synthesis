#!/usr/bin/env sh
set -eu
DIR=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
BUILD="$(mktemp -d)"
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
: "${CXX:=c++}"
"$CXX" -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -O2 -pthread \
 -o "$BUILD/resource_ledger_test" "$DIR/resource_ledger_test.cpp" -lsqlite3
"$BUILD/resource_ledger_test"
