#!/usr/bin/env bash
set -euo pipefail

receipt='conformance/evidence/science-compiler-v0.3.json'
verifier='conformance/python/verify_frontier_v03_evidence.sh'
workflow='.github/workflows/science-compiler-frontier-v03.yml'
go_workflow='.github/workflows/science-compiler-conformance.yml'
oracle='conformance/python/frontier_v03_oracle.py'
gate='conformance/python/verify_frontier_v03.sh'
fixture='fixtures/science-compiler/frontier-v0.3.json'
fixture_schema='schemas/science-frontier-fixture-v0.3.schema.json'
result_schema='schemas/science-frontier-result-v0.3.schema.json'
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
binding_file="$work/binding"

semantic_paths=(
  "$oracle"
  "$gate"
  "$fixture"
  "$fixture_schema"
  "$result_schema"
  'spec/science-compiler/frontier-v0.3.md'
  'spec/science-compiler/interval-pomdp-v0.3.md'
  'spec/science-compiler/adaptive-calibration-v0.3.md'
  'spec/science-compiler/hybrid-mechanism-v0.3.md'
  'spec/science-compiler/provenance-transfer-v0.3.md'
)
release_scope=(
  "${semantic_paths[@]}"
  "$receipt"
  "$verifier"
  "$workflow"
)

for path in "${release_scope[@]}" "$go_workflow"; do
  test -f "$path"
done

python3 - "$receipt" >"$binding_file" <<'PY'
import json
import pathlib
import re
import sys

path = pathlib.Path(sys.argv[1])
evidence = json.loads(path.read_text(encoding='utf-8'))

assert evidence['schemaVersion'] == 'wayrest.science.public.frontier.evidence.v0.3'
assert evidence['release'] == 'science-compiler-public-frontier-v0.3'
assert evidence['authority'] == 'RESEARCH_ONLY'
assert evidence['source']['receiptIsSelfReferential'] is False
assert evidence['source']['repository'] == '45ck/wayrest-assurance-synthesis'
source = evidence['source']['revision']
tree = evidence['source']['tree']
assert re.fullmatch(r'[0-9a-f]{40}', source)
assert re.fullmatch(r'[0-9a-f]{40}', tree)

for gate_name in ('frontierGate', 'legacyGoGate'):
    gate = evidence[gate_name]
    assert gate['revision'] == source, (gate_name, gate['revision'], source)
    assert gate['conclusion'] == 'SUCCESS', (gate_name, gate['conclusion'])
    assert isinstance(gate['workflowRun'], int) and gate['workflowRun'] > 0
    assert isinstance(gate['job'], int) and gate['job'] > 0

frontier = evidence['frontierGate']
assert frontier['negativeControl']['observed'] is True
assert frontier['caseCount'] == 7
assert len(frontier['profiles']) == 7
assert frontier['checks']['allSevenProfiles'] == 'PASS'
assert frontier['checks']['authority'] == 'RESEARCH_ONLY'

observed = evidence['observedFrontierControls']
assert observed['interval']['midpointMutant'] == '1/2'
assert observed['interval']['maximum'] == '1'
assert observed['pomdp']['hiddenStateLeakMutantRisk'] == '0'
assert observed['pomdp']['oneStepBeliefRisk'] == '1/2'
assert observed['adaptiveExperiment']['oneStageChoice'] == 'A-immediate'
assert observed['adaptiveExperiment']['twoStageChoice'] == 'B-branch'
assert observed['adaptiveExperiment']['twoStageLoss'] == '0'
assert observed['conformal']['pooledCoverage'] == '19/20'
assert observed['conformal']['minorityCoverage'] == '0'
assert observed['conformal']['minorityConditionalRadius'] == 'UNBOUNDED'
assert observed['hybridEnvelope']['midpointMutant'] == 'SAFE'
assert observed['hybridEnvelope']['envelope'] == 'UNKNOWN'
assert observed['mechanism']['trainingOnlyMutant'] == 'a-overfit'
assert observed['mechanism']['selected'] == 'c-transfer'
assert observed['provenanceTransfer']['oneByteTamper'] == 'DETECTED'
assert observed['provenanceTransfer']['semanticDrift'] == 'DETECTED'

assert evidence['claimBoundary']['notEstablished']
assert 'authority to perform an experiment or execute an action' in evidence['claimBoundary']['notEstablished']

hashes = frontier['hashes']
for name, value in hashes.items():
    assert re.fullmatch(r'[0-9a-f]{64}', value), (name, value)

print(source)
print(tree)
print(evidence['authority'])
print(hashes['oracleSha256'])
print(hashes['fixtureSha256'])
print(hashes['fixtureSchemaSha256'])
print(hashes['resultSchemaSha256'])
PY

mapfile -t binding < "$binding_file"
test "${#binding[@]}" -eq 7
source_revision=${binding[0]}
expected_tree=${binding[1]}
authority=${binding[2]}
expected_oracle_sha=${binding[3]}
expected_fixture_sha=${binding[4]}
expected_fixture_schema_sha=${binding[5]}
expected_result_schema_sha=${binding[6]}

git cat-file -e "${source_revision}^{commit}"
actual_tree=$(git show -s --format=%T "$source_revision")
test "$actual_tree" = "$expected_tree"

# A squash merge does not preserve topic-branch ancestry. Compare the public
# v0.3 release content directly. Only the receipt, this verifier and the
# read-only workflow invocation can differ from the tested source tree.
declare -A allowed_release_layer=(
  ["$receipt"]=1
  ["$verifier"]=1
  ["$workflow"]=1
)
mapfile -t changed_paths < <(git diff --name-only "$source_revision" HEAD -- "${release_scope[@]}")
for path in "${changed_paths[@]}"; do
  if [[ -z "${allowed_release_layer[$path]:-}" ]]; then
    echo "untested public frontier path differs from the bound source: $path" >&2
    exit 1
  fi
done
for required in "$receipt" "$verifier" "$workflow"; do
  if ! printf '%s\n' "${changed_paths[@]}" | grep -Fxq "$required"; then
    echo "required public release-layer path is not distinct from the bound source: $required" >&2
    exit 1
  fi
done

git diff --quiet "$source_revision" HEAD -- "${semantic_paths[@]}"

if git cat-file -e "$source_revision:$receipt" 2>/dev/null; then
  echo 'public receipt is self-referential' >&2
  exit 1
fi

# Both public compiler workflows must remain read-only. The v0.3 workflow must
# verify this receipt before it runs the failure-first conformance suite.
for candidate in "$workflow" "$go_workflow"; do
  grep -Fq 'contents: read' "$candidate"
  if grep -Eq 'contents:[[:space:]]*write|pull_request_target' "$candidate"; then
    echo "public compiler workflow is not read-only: $candidate" >&2
    exit 1
  fi
done
grep -Fq 'fetch-depth: 0' "$workflow"
grep -Fq 'bash conformance/python/verify_frontier_v03_evidence.sh' "$workflow"
grep -Fq 'bash conformance/python/verify_frontier_v03.sh' "$workflow"

actual_oracle_sha=$(sha256sum "$oracle" | cut -d' ' -f1)
actual_fixture_sha=$(sha256sum "$fixture" | cut -d' ' -f1)
actual_fixture_schema_sha=$(sha256sum "$fixture_schema" | cut -d' ' -f1)
actual_result_schema_sha=$(sha256sum "$result_schema" | cut -d' ' -f1)
test "$actual_oracle_sha" = "$expected_oracle_sha"
test "$actual_fixture_sha" = "$expected_fixture_sha"
test "$actual_fixture_schema_sha" = "$expected_fixture_schema_sha"
test "$actual_result_schema_sha" = "$expected_result_schema_sha"

printf 'source_revision=%s\n' "$source_revision"
printf 'source_tree=%s\n' "$actual_tree"
printf 'authority=%s\n' "$authority"
printf 'release_revision=%s\n' "$(git rev-parse HEAD)"
printf 'allowed_release_layer=%s\n' "${changed_paths[*]}"
printf 'oracle_sha256=%s\n' "$actual_oracle_sha"
printf 'fixture_sha256=%s\n' "$actual_fixture_sha"
printf 'receipt_sha256='; sha256sum "$receipt" | cut -d' ' -f1
echo 'PASS: public v0.3 evidence is valid, source-tree equivalent, squash-safe and non-self-referential.'
