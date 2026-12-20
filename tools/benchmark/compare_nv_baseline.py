#!/usr/bin/env python3
"""Compare same-machine AS-18 JSONL reports. Never invoked by CTest or CI."""

import argparse
import json
import math
from pathlib import Path


ENV_FIELDS = ("schema", "build", "compiler", "platform", "os_release", "cpu",
              "affinity", "logical_cpus", "thread_clock", "ftz", "daz")
CASE_FIELDS = ("signal", "rate_hz", "channels", "block_frames", "frames", "repeats",
               "peak_v", "tone_hz", "gain", "method", "tolerance_scale", "backtrack_cap")


def load(path):
    with path.open() as stream:
        env = json.loads(next(stream))
        if env["schema"] != "amber-signal.nv-benchmark.v1" or env["type"] != "environment":
            raise ValueError(f"{path}: unsupported benchmark format")
        index = {}
        for line in stream:
            case = json.loads(line)
            key = (*(case[field] for field in CASE_FIELDS), case.get("search", "weighted"),
                   case.get("path", "native"))
            if case["type"] != "case" or key in index:
                raise ValueError(f"{path}: unexpected or repeated case {key}")
            index[key] = case
    if not index:
        raise ValueError(f"{path}: no benchmark cases")
    return env, index


def metrics(case):
    use_cpu = case["thread_render_s"] is not None
    clock = "thread" if use_cpu else "wall"
    result = {f"{clock}_render_p50": case[f"{clock}_render_s"]["p50"]}
    # A handful of blocks cannot give a meaningful p99.
    if case["timed_blocks"] >= 100:
        result[f"{clock}_block_p99"] = case[f"{clock}_block_us"]["p99"]
    return result


def compare(reference, candidate, allowance, exact_numerics=False):
    env, baseline = load(reference)
    current_env, current = load(candidate)
    differences = [field for field in ENV_FIELDS if env.get(field) != current_env.get(field)]
    if differences:
        raise ValueError("machine/build metadata differs: " + ", ".join(differences))

    failed = []
    if exact_numerics:
        failed.extend(f"unexpected case {key}" for key in current if key not in baseline)
    for key, old in baseline.items():
        new = current.get(key)
        if new is None:
            failed.append(f"missing case {key}")
            continue
        if not new["repeats_match"] or not old["repeats_match"] or (
                new["output_digest"] != old["output_digest"] or
                new["numerics"]["status_counts"] != old["numerics"]["status_counts"]):
            failed.append(f"deterministic output or failure counts changed {key}")
        if exact_numerics and new["numerics"] != old["numerics"]:
            changed = sorted(field for field in old["numerics"].keys() | new["numerics"].keys()
                             if old["numerics"].get(field) != new["numerics"].get(field))
            failed.append(f"numerical replay changed {key}: {', '.join(changed)}")
        if allowance is None or old["render_status"] != "converged" or new["render_status"] != "converged":
            continue
        actual = metrics(new)
        for label, expected in metrics(old).items():
            value = actual.get(label)
            if value is None or value > expected*(1 + allowance):
                failed.append(f"{key} {label}: {expected:.8g} -> {value}")
    for item in failed:
        print(item)
    print(f"{len(baseline)} matched baseline configurations requested, {len(failed)} differences")
    return bool(failed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    timing = parser.add_mutually_exclusive_group(required=True)
    timing.add_argument("--allow-increase", type=float,
                        help="machine-local fraction, for example 0.15 for 15%%")
    timing.add_argument("--numerics-only", action="store_true", help="skip timing comparisons")
    parser.add_argument("--exact-numerics", action="store_true",
                        help="require equality of all recorded replay diagnostics and case keys")
    args = parser.parse_args()
    if not args.numerics_only and (not math.isfinite(args.allow_increase) or args.allow_increase < 0):
        parser.error("--allow-increase must be finite and nonnegative")
    try:
        return int(compare(args.baseline, args.candidate, args.allow_increase, args.exact_numerics))
    except (ValueError, StopIteration, KeyError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    raise SystemExit(main())
