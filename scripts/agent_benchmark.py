# SPDX-License-Identifier: MIT
"""Score reviewed pairs offline and optionally audit reference answers."""

import argparse
import json
import math
import re
import statistics
from collections import Counter
from pathlib import Path

OUTCOMES = {
    "code": {"pass", "compile-error", "test-fail", "compile-timeout", "test-timeout"},
    "reference": {"pass", "wrong-header", "wrong-signature", "wrong-choice"},
}
COMMON = {"timeout", "invalid-answer"}
COUNTERS = ("input_tokens", "cached_input_tokens", "output_tokens", "reasoning_output_tokens")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def grade_reference(answer, key):
    """Return the frozen verdict and a secondary explanation of path spelling."""
    from api_diff import normalize

    fields = {"header", "signature", "choice"}
    require(all(isinstance(key.get(k), str) and key[k] for k in fields), "invalid reference key")
    try:
        obj = json.loads(answer)
    except (ValueError, TypeError):
        return "invalid-answer", "invalid-answer"
    if not isinstance(obj, dict) or set(obj) != fields or not all(isinstance(v, str) for v in obj.values()):
        return "invalid-answer", "invalid-answer"
    same = normalize(obj["signature"]) == normalize(key["signature"])
    choice = obj["choice"] == key["choice"]
    if obj["header"] != key["header"]:
        prefix = obj["header"] == "include/" + key["header"]
        return "wrong-header", "include-prefix-only" if prefix and same and choice else "wrong-header"
    if not same:
        return "wrong-signature", "wrong-signature"
    return ("pass", "pass") if choice else ("wrong-choice", "wrong-choice")


def summarize(rows):
    counts = Counter(r["outcome"] for r in rows)
    # Each mode contains exactly the same number of repeats per task.
    result = dict(attempts=len(rows), passed=counts["pass"], first_pass=counts["pass"] / len(rows),
                  outcomes=dict(counts), corrections=0)
    code = [r for r in rows if r["kind"] == "code"]
    result["code"] = dict(attempts=len(code),
                          compiled=sum(r["outcome"] in ("pass", "test-fail", "test-timeout") for r in code),
                          passed=sum(r["outcome"] == "pass" for r in code))
    result["by_topic"] = {}
    for topic in sorted({r["topic"] for r in rows}):
        outcomes = [r["outcome"] for r in rows if r["topic"] == topic]
        result["by_topic"][topic] = dict(passed=outcomes.count("pass"), attempts=len(outcomes))
    for field in ("seconds", "materials_bytes", *COUNTERS):
        values = [r[field] for r in rows if r.get(field) is not None]
        result[field] = dict(measured=len(values), median=statistics.median(values) if values else None,
                             total=sum(values) if len(values) == len(rows) else None)
    return result


def score(plan, rows):
    modes, repeats = plan["modes"], plan["repeats"]
    require(modes in (["A", "B"], ["B", "C"]), "expected A/B or B/C")
    require(type(repeats) is int and repeats >= 1, "invalid repeat count")
    tasks = {x["id"]: x for x in plan["tasks"]}
    require(tasks and len(tasks) == len(plan["tasks"]), "missing or duplicate task")
    for task in tasks.values():
        require(task["kind"] in OUTCOMES and all(isinstance(task[k], str) and task[k].strip()
                                                for k in ("id", "topic")), "invalid task")
    for digest in [plan["protocol_sha256"], *(task["query_sha256"] for task in tasks.values())]:
        require(isinstance(digest, str) and re.fullmatch("[0-9a-f]{64}", digest), "invalid SHA-256")
    require(len({t["query_sha256"] for t in tasks.values()}) == len(tasks), "duplicate question")
    expected = {(key, m, n) for key in tasks for m in modes for n in range(1, repeats + 1)}
    groups = {m: [] for m in modes}
    for row in rows:
        key = row["id"], row["mode"], row["repeat"]
        require(type(row["repeat"]) is int and key in expected, f"duplicate or unexpected trial {key}")
        expected.remove(key)
        task = tasks[row["id"]]
        require(type(row.get("corrections", 0)) is int and row.get("corrections", 0) == 0,
                "expected an uncorrected first answer")
        require(row["query_sha256"] == task["query_sha256"], f"changed question {key}")
        require(row["protocol_sha256"] == plan["protocol_sha256"], f"changed protocol {key}")
        require(row["outcome"] in OUTCOMES[task["kind"]] | COMMON,
                f"infrastructure failure or unknown outcome {key}")
        require(type(row["materials_bytes"]) is int and 0 <= row["materials_bytes"] <= 8192,
                f"material budget exceeded {key}")
        require(type(row["seconds"]) in (int, float) and math.isfinite(row["seconds"])
                and row["seconds"] >= 0, f"invalid duration {key}")
        for field in COUNTERS:
            value = row.get(field)
            require(value is None or (type(value) is int and value >= 0), f"invalid {field} {key}")
        for part, total in (("cached_input_tokens", "input_tokens"), ("reasoning_output_tokens", "output_tokens")):
            if row.get(part) is not None and row.get(total) is not None:
                require(row[part] <= row[total], f"inconsistent {part} {key}")
        groups[row["mode"]].append(dict(row, topic=task["topic"], kind=task["kind"]))
    require(not expected, f"missing trials: {sorted(expected)}")
    summaries = {m: summarize(groups[m]) for m in modes}
    left, right = modes
    summaries["difference_pp"] = round(100 * (summaries[right]["first_pass"] -
                                              summaries[left]["first_pass"]), 8)
    return summaries


def audit(plan, rows, replies, keys):
    """Replay reference grading. Code outcomes come from the reviewed trial log."""
    result = score(plan, rows)
    tasks = {t["id"]: t["kind"] for t in plan["tasks"]}
    index = {k["id"]: k for k in keys}
    require(len(index) == len(keys) and {i: k["kind"] for i, k in index.items()} == tasks,
            "key does not match plan")
    require(len(rows) == len(replies), "missing or extra replies")
    counts = {m: Counter() for m in plan["modes"]}
    for row, reply in zip(rows, replies):
        require(all(row[k] == reply[k] for k in ("id", "mode"))
                and row["repeat"] == reply.get("repeat", 1), "reply order mismatch")
        kind = tasks[row["id"]]
        outcome = detail = row["outcome"]
        if reply["status"] == "timeout":
            require(outcome == "timeout", "timeout mismatch")
        else:
            require(reply["status"] == "answered" and outcome != "timeout", "incomplete trial")
            if kind == "reference":
                verdict, detail = grade_reference(reply["answer"], index[row["id"]])
                require(verdict == outcome, "reference verdict mismatch")
        counts[row["mode"]][kind + "/" + detail] += 1
    for mode, details in counts.items():
        summary = result[mode]
        summary["diagnostics"] = dict(details)
        inp, cached, out = (summary[k]["total"] for k in COUNTERS[:3])
        total = None if inp is None or out is None else inp + out
        summary["tokens"] = dict(total=total,
                                 without_cache_read=None if None in (total, cached) else total - cached,
                                 cache_read_percent=100 * cached / total if total and cached is not None else None)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("plan", type=Path)
    parser.add_argument("trials", type=Path)
    parser.add_argument("--audit", nargs=2, type=Path, metavar=("RESPONSES", "KEY"),
                        help="check ordered responses against a private key and add diagnostics")
    args = parser.parse_args()
    inputs = [json.loads(p.read_bytes()) for p in (args.plan, args.trials, *(args.audit or []))]
    print(json.dumps((audit if args.audit else score)(*inputs), indent=2, sort_keys=True))
