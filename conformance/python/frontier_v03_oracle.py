#!/usr/bin/env python3
"""Independent public oracle for Science Compiler frontier v0.3.

The implementation uses only the Python standard library. It replays synthetic
fixtures for exact interval bounds, partial observation, adaptive experiments,
conformal coverage, hybrid envelopes, mechanism gates and evidence integrity.
It establishes bounded software semantics only.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import pathlib
import sys
from fractions import Fraction
from typing import Any, Dict, Iterable, Mapping, MutableMapping, Sequence, Tuple


class ConformanceError(RuntimeError):
    """Raised when a fixture or observed result violates the public profile."""


def rational(value: Any) -> Fraction:
    if isinstance(value, int):
        return Fraction(value)
    if not isinstance(value, Mapping):
        raise ConformanceError(f"expected rational object, got {value!r}")
    numerator = value.get("n")
    denominator = value.get("d")
    if not isinstance(numerator, int) or not isinstance(denominator, int):
        raise ConformanceError(f"invalid rational fields: {value!r}")
    if denominator <= 0:
        raise ConformanceError(f"rational denominator must be positive: {value!r}")
    return Fraction(numerator, denominator)


def render(value: Fraction) -> str:
    if value.denominator == 1:
        return str(value.numerator)
    return f"{value.numerator}/{value.denominator}"


def require_equal(actual: Any, expected: Any, label: str) -> None:
    if actual != expected:
        raise ConformanceError(f"{label}: got {actual!r}, expected {expected!r}")


def validate_probability(value: Fraction, label: str) -> None:
    if value < 0 or value > 1:
        raise ConformanceError(f"{label} is outside [0,1]: {render(value)}")


def extremal_interval_expectation(
    lower: Sequence[Fraction],
    upper: Sequence[Fraction],
    values: Sequence[Fraction],
    maximise: bool,
) -> Fraction:
    if not (len(lower) == len(upper) == len(values)) or not lower:
        raise ConformanceError("interval vectors must have the same non-zero length")
    for index, (low, high) in enumerate(zip(lower, upper)):
        validate_probability(low, f"lower[{index}]")
        validate_probability(high, f"upper[{index}]")
        if low > high:
            raise ConformanceError(f"lower[{index}] exceeds upper[{index}]")
    if sum(lower, Fraction()) > 1 or sum(upper, Fraction()) < 1:
        raise ConformanceError("probability intervals are infeasible")

    mass = list(lower)
    remaining = Fraction(1) - sum(mass, Fraction())
    order = sorted(
        range(len(values)),
        key=lambda index: (values[index], -index),
        reverse=maximise,
    )
    for index in order:
        assigned = min(remaining, upper[index] - mass[index])
        mass[index] += assigned
        remaining -= assigned
    if remaining != 0:
        raise ConformanceError(f"unassigned probability mass: {render(remaining)}")
    return sum(
        (probability * value for probability, value in zip(mass, values)),
        Fraction(),
    )


def check_interval(case: Mapping[str, Any]) -> Dict[str, Any]:
    source = case["input"]
    lower = [rational(value) for value in source["lower"]]
    upper = [rational(value) for value in source["upper"]]
    values = [rational(value) for value in source["continuationValues"]]
    midpoints = [(low + high) / 2 for low, high in zip(lower, upper)]
    midpoint_total = sum(midpoints, Fraction())
    if midpoint_total == 0:
        raise ConformanceError("midpoint mutant has zero probability mass")
    midpoint_mutant = sum(
        (
            midpoint / midpoint_total * value
            for midpoint, value in zip(midpoints, values)
        ),
        Fraction(),
    )
    minimum = extremal_interval_expectation(lower, upper, values, False)
    maximum = extremal_interval_expectation(lower, upper, values, True)
    observed = {
        "midpointMutant": render(midpoint_mutant),
        "minimum": render(minimum),
        "maximum": render(maximum),
        "status": "ROBUST_BOUND",
    }
    require_equal(observed, case["expected"], case["id"])
    if midpoint_mutant == maximum:
        raise ConformanceError("midpoint negative control did not differ from the robust maximum")
    return observed


def expected_action_loss(
    prior: Sequence[Fraction], action_losses: Sequence[int]
) -> Fraction:
    if len(prior) != len(action_losses):
        raise ConformanceError("action loss vector does not match the belief")
    return sum(
        (probability * loss for probability, loss in zip(prior, action_losses)),
        Fraction(),
    )


def check_pomdp(case: Mapping[str, Any]) -> Dict[str, Any]:
    source = case["input"]
    prior = [rational(value) for value in source["prior"]]
    if sum(prior, Fraction()) != 1:
        raise ConformanceError("POMDP prior does not sum to one")
    actions = source["actions"]
    action_risks = {
        action: expected_action_loss(prior, losses)
        for action, losses in actions.items()
    }
    one_step = min(action_risks.values())

    hidden_state_leak = sum(
        (
            probability
            * min(losses[state] for losses in actions.values())
            for state, probability in enumerate(prior)
        ),
        Fraction(),
    )

    probe = source["probe"]
    observations = probe["observations"]
    likelihoods = probe["likelihoods"]
    if len(likelihoods) != len(prior):
        raise ConformanceError("probe likelihood rows do not match the hidden states")
    probe_risk = Fraction(probe["cost"])
    for observation_index, _observation in enumerate(observations):
        joint = [
            prior[state] * Fraction(likelihoods[state][observation_index])
            for state in range(len(prior))
        ]
        probability = sum(joint, Fraction())
        if probability == 0:
            continue
        posterior = [value / probability for value in joint]
        branch_risk = min(
            expected_action_loss(posterior, losses)
            for losses in actions.values()
        )
        probe_risk += probability * branch_risk

    observed = {
        "hiddenStateLeakMutantRisk": render(hidden_state_leak),
        "oneStepBeliefRisk": render(one_step),
        "twoStepProbeRisk": render(probe_risk),
        "firstAction": "probe" if probe_risk < one_step else min(action_risks),
    }
    require_equal(observed, case["expected"], case["id"])
    if hidden_state_leak >= one_step:
        raise ConformanceError("hidden-state leak negative control was not optimistic")
    return observed


def terminal_classification_loss(
    prior: Sequence[Fraction], wrong_decision_loss: int
) -> Fraction:
    if not prior or sum(prior, Fraction()) != 1:
        raise ConformanceError("adaptive posterior must be non-empty and sum to one")
    return Fraction(wrong_decision_loss) * (1 - max(prior))


def posterior_for_deterministic_outcome(
    hypotheses: Sequence[str],
    prior: Sequence[Fraction],
    mapping: Sequence[str],
    outcome: str,
) -> Tuple[Fraction, Tuple[Fraction, ...]]:
    if not (len(hypotheses) == len(prior) == len(mapping)):
        raise ConformanceError("adaptive experiment vectors have different lengths")
    joint = [
        probability if mapped == outcome else Fraction()
        for probability, mapped in zip(prior, mapping)
    ]
    probability = sum(joint, Fraction())
    if probability == 0:
        return probability, tuple(Fraction() for _ in joint)
    return probability, tuple(value / probability for value in joint)


def solve_adaptive(
    hypotheses: Sequence[str],
    prior: Sequence[Fraction],
    experiments: Mapping[str, Mapping[str, Any]],
    available: Tuple[str, ...],
    depth: int,
    wrong_decision_loss: int,
) -> Tuple[Fraction, str, Dict[str, Any]]:
    best_loss = terminal_classification_loss(prior, wrong_decision_loss)
    best_choice = "STOP"
    best_branches: Dict[str, Any] = {}
    if depth == 0:
        return best_loss, best_choice, best_branches

    for experiment_id in sorted(available):
        experiment = experiments[experiment_id]
        mapping = experiment["outcomes"]
        expected_loss = Fraction(experiment["cost"])
        branches: Dict[str, Any] = {}
        remaining = tuple(value for value in available if value != experiment_id)
        for outcome in sorted(set(mapping)):
            probability, next_prior = posterior_for_deterministic_outcome(
                hypotheses, prior, mapping, outcome
            )
            if probability == 0:
                continue
            branch_loss, branch_choice, branch_children = solve_adaptive(
                hypotheses,
                next_prior,
                experiments,
                remaining,
                depth - 1,
                wrong_decision_loss,
            )
            expected_loss += probability * branch_loss
            branches[outcome] = {
                "loss": render(branch_loss),
                "choice": branch_choice,
                "branches": branch_children,
            }
        if expected_loss < best_loss or (
            expected_loss == best_loss
            and best_choice != "STOP"
            and experiment_id < best_choice
        ):
            best_loss = expected_loss
            best_choice = experiment_id
            best_branches = branches
    return best_loss, best_choice, best_branches


def check_adaptive(case: Mapping[str, Any]) -> Dict[str, Any]:
    source = case["input"]
    hypotheses = source["hypotheses"]
    prior = tuple(rational(value) for value in source["prior"])
    if sum(prior, Fraction()) != 1:
        raise ConformanceError("adaptive prior does not sum to one")
    experiments = source["experiments"]
    available = tuple(experiments)
    one_loss, one_choice, _ = solve_adaptive(
        hypotheses,
        prior,
        experiments,
        available,
        1,
        source["wrongDecisionLoss"],
    )
    two_loss, two_choice, branches = solve_adaptive(
        hypotheses,
        prior,
        experiments,
        available,
        2,
        source["wrongDecisionLoss"],
    )
    observed = {
        "oneStageChoice": one_choice,
        "oneStageLoss": render(one_loss),
        "twoStageChoice": two_choice,
        "twoStageLoss": render(two_loss),
        "leftBranch": branches["left"]["choice"],
        "rightBranch": branches["right"]["choice"],
    }
    require_equal(observed, case["expected"], case["id"])
    if one_choice == two_choice or two_loss >= one_loss:
        raise ConformanceError("adaptive negative control did not reverse the one-stage ranking")
    return observed


def conformal_radius(scores: Sequence[Fraction], alpha: Fraction) -> Fraction | None:
    if not scores:
        raise ConformanceError("conformal score set is empty")
    if alpha <= 0 or alpha >= 1:
        raise ConformanceError("conformal alpha must be in (0,1)")
    rank = math.ceil((len(scores) + 1) * (1 - alpha))
    if rank > len(scores):
        return None
    return sorted(scores)[rank - 1]


def check_conformal(case: Mapping[str, Any]) -> Dict[str, Any]:
    source = case["input"]
    alpha = rational(source["alpha"])
    scores = [Fraction(value["value"]) for value in source["scores"]]
    pooled_radius = conformal_radius(scores, alpha)
    if pooled_radius is None:
        raise ConformanceError("pooled fixture unexpectedly produced an unbounded radius")
    pooled_coverage = Fraction(
        sum(score <= pooled_radius for score in scores), len(scores)
    )
    minority = [
        Fraction(value["value"])
        for value in source["scores"]
        if value["group"] == "minority"
    ]
    minority_coverage = Fraction(
        sum(score <= pooled_radius for score in minority), len(minority)
    )
    minority_radius = conformal_radius(minority, alpha)
    observed = {
        "pooledRadius": render(pooled_radius),
        "pooledCoverage": render(pooled_coverage),
        "minorityCoverage": render(minority_coverage),
        "minorityConditionalRadius": (
            "UNBOUNDED" if minority_radius is None else render(minority_radius)
        ),
        "audit": "ABSTAIN" if minority_coverage < 1 - alpha else "PASS",
    }
    require_equal(observed, case["expected"], case["id"])
    if pooled_coverage < 1 - alpha or minority_coverage != 0:
        raise ConformanceError("conformal worst-group control was not reproduced")
    return observed


def interval_multiply(left: Tuple[Fraction, Fraction], right: Tuple[Fraction, Fraction]) -> Tuple[Fraction, Fraction]:
    products = [
        left[0] * right[0],
        left[0] * right[1],
        left[1] * right[0],
        left[1] * right[1],
    ]
    return min(products), max(products)


def check_hybrid(case: Mapping[str, Any]) -> Dict[str, Any]:
    source = case["input"]
    initial = [
        (Fraction(value["lower"]), Fraction(value["upper"]))
        for value in source["initial"]
    ]
    matrix = [[Fraction(value) for value in row] for row in source["matrix"]]
    offset = [Fraction(value) for value in source["offset"]]
    disturbance = [
        (Fraction(value["lower"]), Fraction(value["upper"]))
        for value in source["disturbance"]
    ]
    if not (
        len(matrix) == len(offset) == len(disturbance)
        and all(len(row) == len(initial) for row in matrix)
    ):
        raise ConformanceError("hybrid fixture dimensions are inconsistent")
    reachable = []
    for row, base, noise in zip(matrix, offset, disturbance):
        low = base
        high = base
        for coefficient, state_interval in zip(row, initial):
            product_interval = interval_multiply(
                (coefficient, coefficient), state_interval
            )
            low += product_interval[0]
            high += product_interval[1]
        reachable.append((low + noise[0], high + noise[1]))
    unsafe = source["unsafe"]
    interval = reachable[unsafe["dimension"]]
    threshold = rational(unsafe["threshold"])
    if unsafe["operator"] != ">=":
        raise ConformanceError("public hybrid fixture supports only >= unsafe half-spaces")
    midpoint = (interval[0] + interval[1]) / 2
    midpoint_result = "UNSAFE" if midpoint >= threshold else "SAFE"
    if interval[0] >= threshold:
        envelope = "UNSAFE"
    elif interval[1] < threshold:
        envelope = "SAFE"
    else:
        envelope = "UNKNOWN"
    observed = {
        "reachableLower": render(interval[0]),
        "reachableUpper": render(interval[1]),
        "midpointMutant": midpoint_result,
        "envelope": envelope,
    }
    require_equal(observed, case["expected"], case["id"])
    if midpoint_result != "SAFE" or envelope != "UNKNOWN":
        raise ConformanceError("hybrid midpoint negative control was not reproduced")
    return observed


def evaluate_formula(formula: str, point: Mapping[str, Any]) -> Fraction:
    x = Fraction(point["x"])
    z = Fraction(point["z"])
    t = Fraction(point["t"])
    if formula == "x":
        return x
    if formula == "x+x*z":
        return x + x * z
    if formula == "x*t":
        return x * t
    raise ConformanceError(f"unsupported public mechanism formula: {formula}")


def check_mechanism(case: Mapping[str, Any]) -> Dict[str, Any]:
    source = case["input"]
    candidates = source["candidates"]
    observations = source["observations"]
    maximum_error = Fraction(source["maximumError"])
    training = [point for point in observations if point["split"] == "TRAINING"]
    required_splits = {"TRAINING", "HOLDOUT", "INTERVENTION"}
    if {point["split"] for point in observations} != required_splits:
        raise ConformanceError("mechanism fixture must contain all three evidence splits")

    training_scores = []
    accepted = []
    rejected = []
    for candidate in candidates:
        training_error = max(
            abs(evaluate_formula(candidate["formula"], point) - point["output"])
            for point in training
        )
        training_scores.append((training_error, candidate["id"]))
        if candidate["dimension"] != source["targetDimension"]:
            rejected.append(candidate["id"])
            continue
        errors = [
            abs(evaluate_formula(candidate["formula"], point) - point["output"])
            for point in observations
        ]
        if max(errors) > maximum_error:
            rejected.append(candidate["id"])
            continue
        accepted.append((candidate["complexity"], candidate["id"]))
    if not accepted:
        raise ConformanceError("no mechanism passed all gates")
    training_mutant = min(training_scores)[1]
    selected = min(accepted)[1]
    observed = {
        "trainingOnlyMutant": training_mutant,
        "selected": selected,
        "rejected": sorted(rejected),
    }
    expected = dict(case["expected"])
    expected["rejected"] = sorted(expected["rejected"])
    require_equal(observed, expected, case["id"])
    if training_mutant == selected:
        raise ConformanceError("mechanism transfer control did not reject the shortcut")
    return observed


def canonical_projection(projection: Mapping[str, Any]) -> bytes:
    canonical = {
        "actions": sorted(projection["actions"]),
        "observations": sorted(projection["observations"]),
        "states": sorted(projection["states"]),
        "terminalFailures": sorted(projection["terminalFailures"]),
    }
    return json.dumps(canonical, sort_keys=True, separators=(",", ":")).encode()


def check_provenance(case: Mapping[str, Any]) -> Dict[str, Any]:
    source = case["input"]
    vector = source["sha256Vector"]
    vector_pass = hashlib.sha256(vector["content"].encode()).hexdigest() == vector["digest"]
    output_digest = hashlib.sha256(source["output"].encode()).digest()
    tampered_digest = hashlib.sha256(source["tamperedOutput"].encode()).digest()
    tamper_detected = output_digest != tampered_digest
    semantic_digest = hashlib.sha256(canonical_projection(source["projection"])).hexdigest()
    domain_digests = {
        domain: semantic_digest for domain in source["domains"]
    }
    shared = len(set(domain_digests.values())) == 1
    drift_digest = hashlib.sha256(
        canonical_projection(source["driftedProjection"])
    ).hexdigest()
    drift_detected = drift_digest != semantic_digest
    observed = {
        "sha256Vector": "PASS" if vector_pass else "FAIL",
        "oneByteTamper": "DETECTED" if tamper_detected else "MISSED",
        "sharedSemanticDigest": shared,
        "semanticDrift": "DETECTED" if drift_detected else "MISSED",
        "authority": "RESEARCH_ONLY",
    }
    require_equal(observed, case["expected"], case["id"])
    return observed


CHECKERS = {
    "INTERVAL_MDP": check_interval,
    "POMDP": check_pomdp,
    "ADAPTIVE_EXPERIMENT": check_adaptive,
    "CONFORMAL": check_conformal,
    "HYBRID_ENVELOPE": check_hybrid,
    "MECHANISM": check_mechanism,
    "PROVENANCE_TRANSFER": check_provenance,
}


def verify_fixture(path: pathlib.Path) -> Dict[str, Any]:
    raw = path.read_bytes()
    fixture = json.loads(raw)
    require_equal(fixture.get("fixtureVersion"), "0.3", "fixtureVersion")
    require_equal(fixture.get("authority"), "RESEARCH_ONLY", "authority")
    cases = fixture.get("cases")
    if not isinstance(cases, list) or not cases:
        raise ConformanceError("fixture has no cases")
    seen = set()
    results = []
    for case in cases:
        case_id = case.get("id")
        profile = case.get("profile")
        if not isinstance(case_id, str) or not case_id:
            raise ConformanceError("case identifier is missing")
        if case_id in seen:
            raise ConformanceError(f"duplicate case identifier: {case_id}")
        seen.add(case_id)
        checker = CHECKERS.get(profile)
        if checker is None:
            raise ConformanceError(f"unsupported profile: {profile!r}")
        observed = checker(case)
        results.append(
            {
                "id": case_id,
                "profile": profile,
                "status": "PASS",
                "observed": observed,
            }
        )
    required_profiles = set(CHECKERS)
    observed_profiles = {result["profile"] for result in results}
    if observed_profiles != required_profiles:
        raise ConformanceError(
            f"profiles are {sorted(observed_profiles)}, required {sorted(required_profiles)}"
        )
    return {
        "profile": "science-compiler-public-frontier-v0.3",
        "fixtureVersion": "0.3",
        "fixtureSha256": hashlib.sha256(raw).hexdigest(),
        "authority": "RESEARCH_ONLY",
        "caseCount": len(results),
        "results": results,
        "status": "PASS",
        "limits": fixture.get("limits", []),
    }


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "fixture",
        type=pathlib.Path,
        help="Path to the public frontier v0.3 fixture JSON",
    )
    parser.add_argument("--output", type=pathlib.Path)
    arguments = parser.parse_args(argv)
    try:
        report = verify_fixture(arguments.fixture)
    except (ConformanceError, KeyError, TypeError, ValueError, json.JSONDecodeError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        return 1
    rendered = json.dumps(report, indent=2, sort_keys=True) + "\n"
    if arguments.output:
        arguments.output.parent.mkdir(parents=True, exist_ok=True)
        arguments.output.write_text(rendered, encoding="utf-8")
    sys.stdout.write(rendered)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
