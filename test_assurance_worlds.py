import itertools
import random
import unittest
from assurance_worlds import assess, load, plan


def fixture(deps, b=1):
    return {'subject': 'demo', 'revision': 'v1', 'claims': ['q'], 'goals': ['q'],
            'domains': sorted(set().union(*map(set, deps))), 'bound': b,
            'witnesses': [{'id': str(i), 'claim': 'q', 'domains': d, 'cost': 1} for i, d in enumerate(deps)]}


def reports(bits):
    return [{'witness': str(i), 'subject': 'demo', 'revision': 'v1', 'observed': 0, 'expires': 2, 'value': v} for i, v in enumerate(bits)]


def oracle(p, es):
    outcomes = set(); ws = {w['id']: w for w in p['witnesses']}
    for bits in itertools.product((False, True), repeat=len(p['claims'])):
        truth = dict(zip(p['claims'], bits))
        for mask in range(1 << len(p['domains'])):
            if mask.bit_count() > p['bound']:
                continue
            bad = {d for i, d in enumerate(p['domains']) if mask >> i & 1}
            if all(truth[ws[e['witness']]['claim']] == e['value'] or bad.intersection(ws[e['witness']]['domains']) for e in es):
                outcomes.add(all(truth[g] for g in p['goals']))
    return {frozenset(): 'INCONSISTENT', frozenset([True]): 'SUPPORTED', frozenset([False]): 'REFUTED', frozenset([True, False]): 'UNKNOWN'}[frozenset(outcomes)]


class AssuranceWorlds(unittest.TestCase):
    def test_known_removal_is_not_truth(self):
        p = fixture([['a'], ['b']]); es = reports([True, False])
        self.assertEqual(plan(p, 'known_removal')['status'], 'PLAN')
        self.assertEqual(plan(p, 'unknown_fault')['status'], 'INFEASIBLE')
        self.assertEqual(assess(p, es, 1)['status'], 'UNKNOWN')
        # Deliberately weak positive-support baseline would accept a false claim.
        self.assertTrue(any(e['value'] for e in es))

    def test_majority_and_shared_root(self):
        self.assertEqual(assess(fixture([['a'], ['b'], ['c']]), reports([True, True, False]), 1)['status'], 'SUPPORTED')
        p = fixture([['a', 'root'], ['b', 'root'], ['c', 'root']])
        self.assertEqual(assess(p, reports([True, True, True]), 1)['status'], 'UNKNOWN')
        self.assertEqual(plan(p, 'known_removal')['status'], 'INFEASIBLE')

    def test_no_evidence_and_contradiction(self):
        p = fixture([['a'], ['b']], 0)
        self.assertEqual(assess(p, [], 1)['status'], 'UNKNOWN')
        self.assertEqual(assess(p, reports([True, False]), 1)['status'], 'INCONSISTENT')

    def test_strict_admission(self):
        p = fixture([['a'], ['b']]); es = reports([True, False])
        for change in ({'revision': 'old'}, {'expires': 1}, {'witness': 'fake'}, {'value': 1}, {'domains': ['a']}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                assess(p, [dict(es[0], **change)], 1)
        with self.assertRaises(ValueError): assess(p, [es[0], es[0]], 1)
        with self.assertRaises(ValueError): assess(dict(p, bound=True), es, 1)
        with self.assertRaises(ValueError): load('{"x":1,"x":2}')
        with self.assertRaises(ValueError): load('{"x":NaN}')
        self.assertEqual(plan(p, 'known_removal', 0)['status'], 'UNKNOWN')

    def test_generated_worlds_and_optimum(self):
        rng = random.Random(20261214)
        for _ in range(240):
            ds = list('abcd')[:rng.randint(1, 4)]
            deps = [rng.sample(ds, rng.randint(1, len(ds))) for _ in range(rng.randint(1, 5))]
            p = fixture(deps, 0); p['bound'] = rng.randint(0, len(p['domains']))
            for w in p['witnesses']: w['cost'] = rng.randint(0, 5)
            for bits in itertools.product((False, True), repeat=len(deps)):
                es = reports(bits); self.assertEqual(assess(p, es, 1)['status'], oracle(p, es))
            # Independent objective oracle: enumerate subsets and possible full reports.
            best = None
            for mask in range(1 << len(deps)):
                ws = [w for i,w in enumerate(p['witnesses']) if mask >> i & 1]
                cand = dict(p, witnesses=ws)
                if all(oracle(cand, [dict(e, witness=w['id']) for e,w in zip(reports(bits),ws)]) != 'UNKNOWN' for bits in itertools.product((False,True), repeat=len(ws))):
                    key = (sum(w['cost'] for w in ws), len(ws), sorted(w['id'] for w in ws))
                    if best is None or key < best: best = key
            got = plan(p, 'unknown_fault')
            self.assertEqual(got, {'status':'INFEASIBLE'} if best is None else {'status':'PLAN','cost':best[0],'witnesses':best[2]})


if __name__ == '__main__': unittest.main()
