#!/usr/bin/env sh
set -eu
DIR=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
BUILD=$(mktemp -d)
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
: "${CXX:=c++}"
"$CXX" -std=c++20 -UNDEBUG -Wall -Wextra -Werror -pedantic -O2 \
  -o "$BUILD/atomic_boundary_model" "$DIR/atomic_boundary_model.cpp"
"$BUILD/atomic_boundary_model" atomic
for bad in external-first external-last replicas; do
  set +e
  "$BUILD/atomic_boundary_model" "$bad"
  result=$?
  set -e
  if [ "$result" -ne 2 ]; then
    echo "FAIL: deliberately broken $bad returned $result instead of 2" >&2
    exit 1
  fi
done
