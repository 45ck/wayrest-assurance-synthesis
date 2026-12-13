#!/usr/bin/env sh
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
command -v "${CXX:-c++}" >/dev/null
pkg-config --exists sqlite3 openssl
sh reference/test.sh
sh reference/test-durable.sh
sh reference/test-signed.sh
sh reference/test-differential.sh
sh reference/test-atomicity.sh
sh reference/test-negative-controls.sh
printf 'PASS: TC11 and TC12 local reference gates complete (TLC, hardware and off-host checks not included)\n'
