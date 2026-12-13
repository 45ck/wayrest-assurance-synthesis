#!/usr/bin/env sh
# TLC is NOT bundled or silently downloaded. Provide a trusted pinned jar and SHA-256.
# A passing abstract model is not a proof of its implementation.
set -eu
DIR=$(CDPATH='' cd -- "$(dirname -- "$0")" && pwd)
if [ -z "${TLC_JAR:-}" ] || [ -z "${TLC_SHA256:-}" ] || [ ! -f "${TLC_JAR:-/dev/null}" ]; then
  echo 'UNVERIFIED: set TLC_JAR and the independently approved TLC_SHA256 to run the official checker' >&2
  exit 3
fi
printf '%s  %s\n' "$TLC_SHA256" "$TLC_JAR" | sha256sum -c -
command -v java >/dev/null
cd "$DIR"
java -cp "$TLC_JAR" tlc2.TLC -workers 1 -config AuthorityContinuity.cfg AuthorityContinuity.tla
set +e
java -cp "$TLC_JAR" tlc2.TLC -workers 1 -config AuthorityContinuityBroken.cfg AuthorityContinuity.tla > /tmp/wayrest-tc12-tlc-bad.txt 2>&1
status=$?
set -e
if [ "$status" -eq 0 ] || ! grep -q 'Invariant NoDuplicateEffects is violated' /tmp/wayrest-tc12-tlc-bad.txt; then
  cat /tmp/wayrest-tc12-tlc-bad.txt >&2
  echo 'FAIL: broken model did not show expected invariant failure' >&2
  exit 1
fi
cat /tmp/wayrest-tc12-tlc-bad.txt
printf 'PASS: official TLC checked both positive and negative configurations\n'
