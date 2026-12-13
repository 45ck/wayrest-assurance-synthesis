#!/usr/bin/env sh
# A candidate must not certify itself. This script never returns release success.
set -eu
ROOT=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
sh "$ROOT/lint/local.sh"
if [ -z "${TLC_JAR:-}" ] || [ -z "${TLC_SHA256:-}" ]; then
  echo 'UNVERIFIED: official pinned TLC artifact missing; release decision blocked' >&2
  exit 3
fi
sh "$ROOT/reference/check-tla.sh"
echo 'UNVERIFIED: independent key/clock/witness, reviewer, physical outcome and supply chain qualification missing' >&2
exit 3
