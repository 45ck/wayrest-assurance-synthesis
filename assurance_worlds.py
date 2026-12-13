"""Finite, static Boolean assurance model. No authentication or execution authority."""
from itertools import combinations
from math import comb
import json


def integer(x):
    if type(x) is not int or not 0 <= x <= 2**63 - 1:
        raise ValueError('expected bounded nonnegative integer')
    return x


def ident(x):
    if type(x) is not str or not x or len(x) > 256 or not x.isascii() or any(ord(c) < 33 or ord(c) > 126 for c in x):
        raise ValueError('invalid identifier')
    return x


def ids(x, nonempty=False):
    if type(x) is not list or (nonempty and not x):
        raise ValueError('expected identifier array')
    v = [ident(y) for y in x]
    if len(v) != len(set(v)):
        raise ValueError('duplicate identifier')
    return set(v)


def obj(x, keys):
    if type(x) is not dict or set(x) != set(keys.split()):
        raise ValueError('unexpected fields')


def load(text):
    if type(text) is not str or len(text.encode('utf-8')) > 100_000:
        raise ValueError('input size')
    def pairs(items):
        d = {}
        for k, v in items:
            if k in d:
                raise ValueError('duplicate JSON key')
            d[k] = v
        return d
    def invalid(_):
        raise ValueError('nonfinite JSON')
    return json.loads(text, object_pairs_hook=pairs, parse_constant=invalid)


def subsets(items, bound):
    for k in range(bound + 1):
        yield from map(frozenset, combinations(sorted(items), k))


def policy(p):
    obj(p, 'subject revision claims goals domains bound witnesses')
    ident(p['subject']); ident(p['revision'])
    cs = ids(p['claims'], True); gs = ids(p['goals'], True); ds = ids(p['domains'])
    b = integer(p['bound'])
    if not gs <= cs or b > len(ds) or len(ds) > 12 or len(cs) > 32:
        raise ValueError('policy bounds')
    if type(p['witnesses']) is not list or len(p['witnesses']) > 20:
        raise ValueError('witness limit')
    ws = {}
    for w in p['witnesses']:
        obj(w, 'id claim domains cost')
        i = ident(w['id']); c = ident(w['claim']); d = ids(w['domains'], True)
        if i in ws or c not in cs or not d <= ds:
            raise ValueError('invalid witness declaration')
        ws[i] = (c, frozenset(d), integer(w['cost']))
    return cs, gs, ds, b, ws


def assess(p, evidence, as_of):
    """Policy and as_of must originate outside the evidence producer."""
    cs, gs, ds, b, ws = policy(p); integer(as_of)
    if type(evidence) is not list or len(evidence) > len(ws):
        raise ValueError('observation limit')
    seen = set(); reports = []
    for e in evidence:
        obj(e, 'witness subject revision observed expires value')
        i = ident(e['witness'])
        if i not in ws or i in seen or e['subject'] != p['subject'] or e['revision'] != p['revision']:
            raise ValueError('observation binding')
        if not integer(e['observed']) <= as_of < integer(e['expires']) or type(e['value']) is not bool:
            raise ValueError('observation validity')
        seen.add(i); c, d, _ = ws[i]; reports.append((c, d, e['value']))
    yes = no = None; feasible = 0
    for f in subsets(ds, b):
        fixed = {}; conflict = False
        for c, d, v in reports:
            if d & f:
                continue
            if c in fixed and fixed[c] != v:
                conflict = True; break
            fixed[c] = v
        if conflict:
            continue
        feasible += 1
        if yes is None and all(fixed.get(g, True) for g in gs):
            yes = {'faults': sorted(f), 'truth': {c: fixed.get(c, c in gs) for c in sorted(cs)}}
        if no is None and any(not fixed.get(g, False) for g in gs):
            no = {'faults': sorted(f), 'truth': {c: fixed.get(c, False) for c in sorted(cs)}}
    status = ('UNKNOWN' if no is not None else 'SUPPORTED') if yes is not None else ('REFUTED' if no is not None else 'INCONSISTENT')
    return {'status': status, 'true_world': yes, 'false_world': no, 'feasible_fault_sets': feasible}


def plan(p, mode, max_checks=200_000):
    """Exact small-instance plan for *complete* reports of independent static facts.
    Known removal needs a surviving witness for each goal; unknown-fault
    decisiveness needs no union of two allowed fault sets to cover every witness
    of any goal. No guarantee about withholding, hidden dependencies, or truth.
    """
    _, gs, ds, b, ws = policy(p); integer(max_checks)
    if mode not in ('known_removal', 'unknown_fault'):
        raise ValueError('unknown plan mode')
    bound = min(len(ds), b if mode == 'known_removal' else 2 * b)
    count = (1 << len(ws)) * sum(comb(len(ds), j) for j in range(bound + 1)) * len(gs) * max(1, len(ws))
    if count > min(max_checks, 5_000_000):
        return {'status': 'UNKNOWN', 'reason': 'work_bound'}
    scenarios = tuple(subsets(ds, bound)); best = None
    for s in subsets(ws, len(ws)):
        key = (sum(ws[i][2] for i in s), len(s), tuple(sorted(s)))
        if best is not None and key >= best:
            continue
        if all(any(ws[i][0] == g and not ws[i][1] & f for i in s) for g in gs for f in scenarios):
            best = key
    return {'status': 'INFEASIBLE'} if best is None else {'status': 'PLAN', 'cost': best[0], 'witnesses': list(best[2])}
