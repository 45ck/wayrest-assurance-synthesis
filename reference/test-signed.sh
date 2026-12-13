#!/usr/bin/env sh
set -eu
DIR=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
: "${CXX:=c++}"
"$CXX" -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -O2 -pthread \
 -o "$BUILD/signed_resource_test" "$DIR/signed_resource_test.cpp" -lsqlite3 -lcrypto
"$BUILD/signed_resource_test"
