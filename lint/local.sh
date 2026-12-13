#!/usr/bin/env sh
# Fully offline local code+evidence lint. It MUST NOT issue certificates.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
command -v go >/dev/null || { echo 'UNVERIFIED: Go toolchain absent' >&2;exit 3; }
command -v g++ >/dev/null || { echo 'UNVERIFIED: GCC toolchain absent' >&2;exit 3; }
command -v clang++ >/dev/null || { echo 'UNVERIFIED: Clang toolchain absent' >&2;exit 3; }
pkg-config --exists sqlite3 openssl || { echo 'UNVERIFIED: SQLite/OpenSSL development dependencies absent' >&2;exit 3; }
# Format and parse every Go source. No network dependencies are required.
if [ -n "$(gofmt -l lint)" ]; then echo 'FAIL unformatted Go source' >&2;gofmt -l lint >&2;exit 1;fi
go vet ./lint/...
go test -race -count=1 ./lint/...
# Syntax-check every tracked project script; shellcheck remains an external optional scanner.
for src in reference/*.sh lint/*.sh; do sh -n "$src";done
sh reference/test-all.sh
for suite in test.sh test-durable.sh test-signed.sh test-differential.sh test-atomicity.sh; do
  CXX=clang++ sh "reference/$suite"
done
# Separate sanitised and static-analyser builds, no runtime dependencies added.
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
g++ -std=c++20 -UNDEBUG -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer \
    -Wall -Wextra -Werror -pedantic -pthread reference/signed_resource_test.cpp -o "$BUILD/signed-sanitized" -lsqlite3 -lcrypto
"$BUILD/signed-sanitized"
g++ -std=c++20 -UNDEBUG -O1 -fanalyzer -Wall -Wextra -Werror -pedantic -pthread \
    reference/signed_resource_test.cpp -o "$BUILD/signed-analyzer" -lsqlite3 -lcrypto
"$BUILD/signed-analyzer"
go run ./lint/cmd/assurancelint -root .
printf 'PASS local lint: Go/JSON evidence, GCC+Clang, mutation, models, sanitizers, analyzer; external qualification still OPEN\n'
