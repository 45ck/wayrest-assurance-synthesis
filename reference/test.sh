#!/usr/bin/env sh
set -eu
c++ -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -O2 -pthread -o /tmp/wayrest-continuity-test reference/continuity_test.cpp
/tmp/wayrest-continuity-test
c++ -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -O2 -o /tmp/wayrest-continuity-model reference/modelcheck.cpp
/tmp/wayrest-continuity-model good
set +e
/tmp/wayrest-continuity-model broken
code=$?
set -e
if [ "$code" -ne 2 ]; then
  echo "ERROR: deliberately broken model must return invariant counterexample (exit=2), got $code" >&2
  exit 1
fi
