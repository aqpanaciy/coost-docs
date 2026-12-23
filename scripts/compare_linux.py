# SPDX-License-Identifier: MIT
"""Compare four complete Linux reports, optionally with both Windows releases."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re

from linux_fixtures import ALIASES, LINUX, WINDOWS, rows


def check(ok, message):
    if not ok:
        raise ValueError(message)


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def cases(report):
    data = read(report / "summary.json")
    tests = {r["Name"]: (r["Status"], r["Assertions"], r["Exit"]) for r in data["results"]}
    check(len(tests) == data["cases"] == len(data["results"]) > 0, f"{report}: missing or duplicate test")
    check(sum(v[1] for v in tests.values()) == data["assertions"], f"{report}: assertion total")
    return tests


def compare_names(first, second, label):
    diff = set(first) ^ set(second)
    check(not diff, f"{label}: different names: {sorted(diff)}")


def compare_cases(first, second, label):
    compare_names(first, second, label)
    for name in first:
        check(first[name] == second[name], f"{label}: {name}: {first[name]} vs {second[name]}")


def inspect(report, windows):
    build = read(report / "build.json")
    if not windows:
        check(build.get("status") == "passed" and build.get("suite") == "full",
              f"{report}: full run incomplete")
    summary = read(report / "summary.json")
    check(summary["group"] == "all", f"{report}: partial test run")
    for key in ("docs", "coost"):
        check(summary[key] == build[key], f"{report}: {key} mismatch")
    tests = cases(report)
    for name, result in tests.items():
        if windows and name == LINK and result == ("skip", 1, 0):
            skip = next(r for r in summary["results"] if r["Name"] == name)
            check(skip["Detail"] == "SKIP: Windows 1314 (ERROR_PRIVILEGE_NOT_HELD)", "unexpected skip")
        else:
            check(result[0] == "pass" and result[1] > 0 and result[2] == 0, f"{report}: {name}: {result}")
    if not windows:
        check(build["discovered"] == len(tests), f"{report}: different discovery count")
        compare_names(tests, (report / "catalog.txt").read_text().splitlines(), report)
        timed = {r["Name"]: tests[r["Name"]] for r in summary["results"]
                 if re.search(r"tests/(network|concurrency)/", r["Source"]) or "[system]" in r["Name"]}
        for attempt in (2, 3):
            compare_cases(timed, cases(report / f"repeat-{attempt}"), report)
        check(set(read(report / "terminal.json")) == {"file", "pipe", "pty"}, f"{report}: terminal")
    listings = {f.stem: read(f) for f in (report / "listings").glob("*.json")}
    expected = {p.stem + "_example" for p in Path("snippets").rglob("*.cc")}
    compare_names(expected | {"orders-price-11", "orders-price-13"}, listings, report)
    check(all(not x["Timeout"] and x["Exit"] == 0 for x in listings.values()), f"{report}: listing failed")
    generator = read(report / "generator.json")
    check(len(generator) == 6 and all(x["Result"] == "pass" and x["Exit"] == 0 for x in generator),
          f"{report}: generator")
    compiler = build["compiler"] if windows else build["api"]["build"]
    cpp = int(re.search(r"__cplusplus=(\d+)", compiler)[1])
    excluded = {("mem.h", "390")} if cpp >= 201703 else {("mem.h", "385"), ("mem.h", "388")}
    if not windows:
        excluded.update({("sock.h", "85"), ("sock.h", "88")})
    overloads = rows(report / "overloads.csv")
    inactive = {(r["Header"], r["Line"]) for r in overloads if r["Result"] == "not-applicable"}
    check(inactive == excluded, f"{report}: unexpected exclusions {inactive}")
    scenarios = rows(report / "scenarios.csv")
    for row in overloads + scenarios:
        if row.get("Role") == "Context":
            continue
        test = row["Test"]
        if (row["Header"], row["Line"]) in excluded:
            check(row["Result"] == "not-applicable", f"{report}: {test}")
        else:
            check(test in tests and row["Result"] == tests[test][0], f"{report}: unconfirmed {test}")
    keys = sorted((r["Scenario"], r["Role"], r["Header"], r["Line"], r["Symbol"],
                   ALIASES.get(r["Test"], r["Test"])) for r in scenarios)
    groups = Counter(name.split("]")[1][1:] for name in tests)
    details = dict(compiler=compiler, tests=len(tests), assertions=summary["assertions"],
                   groups=groups, listings=len(expected), listing_runs=len(listings),
                   scenarios=len({key[0] for key in keys}), scenario_keys=len({key[:5] for key in keys}),
                   excluded=sorted(excluded), counts=summary["counts"])
    return build, tests, keys, details


LINK = "[contract][files] symbolic link points to a separate file"
# The delta is Linux minus Windows. Every other shared case must agree exactly.
DIFFERENCES = {
    "[characterization][files] sizes and modification seconds match stat in da8f57a":
        (-4, "utimensat/stat replace four handle operations for each of two files"),
    "[characterization][system] string commands report launch even for exit seven in dd7760f":
        (1, "POSIX checks WIFEXITED before WEXITSTATUS"),
    LINK: (-6, "read_symlink and is_symlink replace four Win32 checks on each of three links"),
}


def compare_windows(linux, tests):
    common = {ALIASES.get(k, k): v for k, v in tests.items() if k not in WINDOWS}
    check(len(common) + len(WINDOWS) == len(tests), "duplicate alias")
    check(WINDOWS.keys() <= tests.keys() and ALIASES.keys() <= tests.keys(), "missing Windows evidence")
    check(LINUX.keys() <= linux.keys(), "missing Linux evidence")
    compare_names(common, linux.keys() - LINUX.keys(), "shared cases")
    changes = {}
    for name, win in common.items():
        actual = linux[name]
        delta, reason = DIFFERENCES.get(name, (0, ""))
        if name == LINK and win[0] == "skip":
            delta, reason = 24, "Windows 1314 prevents creation; Linux verified all three links"
        else:
            check((actual[0], actual[2]) == (win[0], win[2]), f"unexpected status or exit: {name}")
        check(actual[1] - win[1] == delta, f"unexpected assertion count: {name} {actual} vs {win}")
        if reason:
            changes[name] = dict(windows=win, linux=actual, reason=reason)
    return dict(shared=len(common), differences=changes)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--linux", type=Path, default=Path("../coost-project/build/linux"))
    parser.add_argument("--windows", nargs=2, type=Path, metavar=("MINGW_REPORTS", "MSVC_REPORTS"))
    args = parser.parse_args()
    output = compare(lambda key: args.linux / key / "reports", args.windows)
    path = args.linux / "comparison.json"
    path.write_text(json.dumps(output, indent=2, sort_keys=True) + "\n")
    print(f"Compared {len(output['builds'])} builds: {path}")


def compare(linux_reports, windows):
    output = dict(builds={}, windows={}, linux_only=LINUX, windows_only=WINDOWS, equivalents=ALIASES)
    baseline = None
    for tool in ("gcc", "clang"):
        for mode in ("release", "debug"):
            key = f"{tool}/{mode}"
            report = linux_reports(key)
            build, tests, keys, details = inspect(report, False)
            compiler = "Clang" if tool == "clang" else "GCC"
            check(details["compiler"].startswith(compiler + " ") and
                  f"linux-x86_64-{mode} " in details["compiler"], f"wrong build: {key}")
            if baseline is None:
                baseline = tests
                scenarios = keys
                output.update(docs=build["docs"], coost=build["coost"])
            if mode == "debug":
                release = output["builds"][f"{tool}/release"]["compiler"]
                check(details["compiler"].replace("-debug ", "-release ") == release,
                      f"compiler mismatch: {key}")
            compare_cases(baseline, tests, key)
            check(keys == scenarios, f"scenario mismatch: {key}")
            check(all(build[k] == output[k] for k in ("docs", "coost")), f"revision mismatch: {key}")
            output["builds"][key] = details
    if windows:
        for tool, report in zip(("mingw", "msvc"), windows):
            build, tests, keys, details = inspect(report, True)
            check(build["toolchain"] == tool and keys == scenarios, f"wrong Windows report: {tool}")
            check(all(build[k] == output[k] for k in ("docs", "coost")), f"revision mismatch: {tool}")
            output["windows"][tool] = compare_windows(baseline, tests)
            output["builds"][tool] = details
    return output


if __name__ == "__main__":
    main()
