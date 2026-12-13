#!/usr/bin/env sh
# Mutation gates intentionally compile broken copies and require the *named* regression to fail.
set -eu
ulimit -c 0 || :
DIR=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
: "${CXX:=c++}"
for mutant in signature epoch signer-pin expiry revoke; do
  cp "$DIR/resource_ledger.hpp" "$DIR/signed_resource.hpp" \
     "$DIR/resource_ledger_test.cpp" "$DIR/signed_resource_test.cpp" "$BUILD/"
  case "$mutant" in
    signature)
      sed -i 's/if(!approver_\.verify(signed_ticket))return Result::Denied;/if(false)return Result::Denied;/' "$BUILD/signed_resource.hpp"
      grep -Fq 'if(false)return Result::Denied;' "$BUILD/signed_resource.hpp"
      test_file='signed_resource_test.cpp'; expected='r.apply(bad)==Result::Denied' ;;
    epoch)
      sed -i 's/t.epoch!=s.epoch ||/false ||/' "$BUILD/resource_ledger.hpp"
      grep -Fq 'false || t.revision' "$BUILD/resource_ledger.hpp"
      test_file='resource_ledger_test.cpp'; expected='r.apply(ticket(),11)==Result::Denied' ;;
    signer-pin)
      sed -i 's/if(q.s(0)!=encoded)throw std::invalid_argument("signing key substitution");/if(false)throw std::invalid_argument("signing key substitution");/' "$BUILD/resource_ledger.hpp"
      grep -Fq 'if(false)throw std::invalid_argument("signing key substitution")' "$BUILD/resource_ledger.hpp"
      test_file='signed_resource_test.cpp'; expected='rejected' ;;
    expiry)
      sed -i 's/t->latest>=expires ||/(t->latest>=expires \&\& false) ||/' "$BUILD/signed_resource.hpp"
      sed -i 's/now>=t.expires){/false){/' "$BUILD/resource_ledger.hpp"
      grep -Fq 't->latest>=expires && false' "$BUILD/signed_resource.hpp"
      grep -Fq '|| false){' "$BUILD/resource_ledger.hpp"
      test_file='signed_resource_test.cpp'; expected='r.apply(good)==Result::Denied' ;;
    revoke)
      sed -i 's/if(!revoker_\.verify(signed_revocation))return false;/if(false)return false;/' "$BUILD/signed_resource.hpp"
      grep -Fq 'if(false)return false;' "$BUILD/signed_resource.hpp"
      test_file='signed_resource_test.cpp'; expected='!r.revoke(forged)' ;;
  esac
  "$CXX" -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -O0 -pthread \
    -o "$BUILD/$mutant" "$BUILD/$test_file" -lsqlite3 -lcrypto
  set +e
  ("$BUILD/$mutant" >"$BUILD/$mutant.log" 2>&1) 2>/dev/null
  status=$?
  set -e
  if [ "$status" -eq 0 ] || ! grep -Fq "$expected" "$BUILD/$mutant.log"; then
    printf 'FAIL: mutation %s did not fail its named regression (exit %s)\n' "$mutant" "$status" >&2
    cat "$BUILD/$mutant.log" >&2
    exit 1
  fi
  printf 'EXPECTED MUTANT REJECTED: %s; exit=%s; assertion=%s\n' "$mutant" "$status" "$expected"
done
