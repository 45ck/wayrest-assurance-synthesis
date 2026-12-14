#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
oracle="$root/conformance/python/frontier_v03_oracle.py"
fixture="$root/fixtures/science-compiler/frontier-v0.3.json"
fixture_schema="$root/schemas/science-frontier-fixture-v0.3.schema.json"
result_schema="$root/schemas/science-frontier-result-v0.3.schema.json"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

python3 --version
python3 -m py_compile "$oracle"
for document in "$fixture" "$fixture_schema" "$result_schema"; do
  python3 -m json.tool "$document" >/dev/null
done

cp "$fixture" "$work/mutant.json"
python3 - "$work/mutant.json" <<'PY'
import json
import pathlib
import sys

path = pathlib.Path(sys.argv[1])
data = json.loads(path.read_text())
case = next(case for case in data['cases'] if case['id'] == 'interval-midpoint-optimism')
case['expected']['maximum'] = '1/2'
path.write_text(json.dumps(data, indent=2) + '\n')
PY

echo 'NEGATIVE CONTROL: midpoint optimism must not satisfy the robust maximum'
set +e
python3 -I "$oracle" "$work/mutant.json" >"$work/mutant.out" 2>"$work/mutant.err"
rc=$?
set -e
cat "$work/mutant.err"
test "$rc" -ne 0
grep -F 'interval-midpoint-optimism' "$work/mutant.err"
grep -F "'maximum': '1/2'" "$work/mutant.err"

echo 'FIXED: replay every public frontier v0.3 profile'
python3 -I "$oracle" "$fixture" --output "$work/result.json" | tee "$work/result.stdout.json"

python3 - "$work/result.json" <<'PY'
import json
import pathlib
import re
import sys

path = pathlib.Path(sys.argv[1])
report = json.loads(path.read_text())
assert report['profile'] == 'science-compiler-public-frontier-v0.3'
assert report['fixtureVersion'] == '0.3'
assert re.fullmatch(r'[0-9a-f]{64}', report['fixtureSha256'])
assert report['authority'] == 'RESEARCH_ONLY'
assert report['caseCount'] == 7
assert report['status'] == 'PASS'
assert len(report['results']) == 7
assert all(result['status'] == 'PASS' for result in report['results'])
assert {result['profile'] for result in report['results']} == {
    'INTERVAL_MDP',
    'POMDP',
    'ADAPTIVE_EXPERIMENT',
    'CONFORMAL',
    'HYBRID_ENVELOPE',
    'MECHANISM',
    'PROVENANCE_TRANSFER',
}
observed = {result['id']: result['observed'] for result in report['results']}
assert observed['interval-midpoint-optimism']['midpointMutant'] == '1/2'
assert observed['interval-midpoint-optimism']['maximum'] == '1'
assert observed['pomdp-hidden-state-leak']['hiddenStateLeakMutantRisk'] == '0'
assert observed['pomdp-hidden-state-leak']['oneStepBeliefRisk'] == '1/2'
assert observed['adaptive-greedy-reversal']['oneStageChoice'] == 'A-immediate'
assert observed['adaptive-greedy-reversal']['twoStageChoice'] == 'B-branch'
assert observed['adaptive-greedy-reversal']['twoStageLoss'] == '0'
assert observed['conformal-worst-group']['pooledCoverage'] == '19/20'
assert observed['conformal-worst-group']['minorityCoverage'] == '0'
assert observed['conformal-worst-group']['minorityConditionalRadius'] == 'UNBOUNDED'
assert observed['hybrid-envelope-overlap']['midpointMutant'] == 'SAFE'
assert observed['hybrid-envelope-overlap']['envelope'] == 'UNKNOWN'
assert observed['mechanism-transfer-gates']['trainingOnlyMutant'] == 'a-overfit'
assert observed['mechanism-transfer-gates']['selected'] == 'c-transfer'
assert observed['provenance-and-transfer-drift']['oneByteTamper'] == 'DETECTED'
assert observed['provenance-and-transfer-drift']['semanticDrift'] == 'DETECTED'
print('schema_subset=PASS')
print('seven_profiles=PASS')
print('authority=RESEARCH_ONLY')
PY

cmp "$work/result.json" "$work/result.stdout.json"
sha256sum "$oracle" "$fixture" "$fixture_schema" "$result_schema" "$work/result.json"
echo 'PASS: public frontier v0.3 negative control failed and all repaired profiles passed.'
