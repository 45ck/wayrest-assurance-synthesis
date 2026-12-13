#!/usr/bin/env sh
set -eu
ulimit -c 0 || :
DIR=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
: "${CXX:=c++}"
cp "$DIR/resource_ledger.hpp" "$DIR/signed_resource.hpp" \
   "$DIR/resource_ledger_test.cpp" "$DIR/signed_resource_test.cpp" "$BUILD/"
# Mutant M1: validation of the signature is skipped at the relying-party boundary.
sed -i 's/if(!verifier_\.verify(signed_ticket))return Result::Denied;/if(false)return Result::Denied;/' "$BUILD/signed_resource.hpp"
grep -q 'if(false)return Result::Denied;' "$BUILD/signed_resource.hpp"
"$CXX" -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -O2 -pthread \
 -o "$BUILD/signed-mutant" "$BUILD/signed_resource_test.cpp" -lsqlite3 -lcrypto
set +e
("$BUILD/signed-mutant" >"$BUILD/signed.log" 2>&1) 2>/dev/null
status=$?
set -e
if [ "$status" -eq 0 ] || ! grep -F 'r.apply(bad,11)==Result::Denied' "$BUILD/signed.log" >/dev/null; then
  echo 'FAIL mutation M1 was not detected by the expected signature-regression assertion' >&2
  cat "$BUILD/signed.log" >&2
  exit 1
fi
printf 'EXPECTED M1 FAIL: signature bypass rejected by wrong-digest regression; status=%s\n' "$status"
# Mutant M2: a signed, but revoked-epoch, request is treated as eligible.
cp "$DIR/resource_ledger.hpp" "$BUILD/resource_ledger.hpp"
sed -i 's/t.epoch!=s.epoch ||/false ||/' "$BUILD/resource_ledger.hpp"
grep -q 'false || t.revision' "$BUILD/resource_ledger.hpp"
"$CXX" -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -O2 -pthread \
 -o "$BUILD/epoch-mutant" "$BUILD/resource_ledger_test.cpp" -lsqlite3
set +e
("$BUILD/epoch-mutant" >"$BUILD/epoch.log" 2>&1) 2>/dev/null
status=$?
set -e
if [ "$status" -eq 0 ] || ! grep -F 'r.apply(ticket(),11)==Result::Denied' "$BUILD/epoch.log" >/dev/null; then
  echo 'FAIL mutation M2 was not detected by the expected revocation-regression assertion' >&2
  cat "$BUILD/epoch.log" >&2
  exit 1
fi
printf 'EXPECTED M2 FAIL: epoch-check bypass rejected by stale-ticket regression; status=%s\n' "$status"
