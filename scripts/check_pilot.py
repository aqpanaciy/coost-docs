# SPDX-License-Identifier: MIT
"""Resolve the agent pilot against one unpacked Windows release report."""

import argparse
import csv
import sys
from collections import Counter, defaultdict
from pathlib import Path

from check_consistency import MAPS, ROOT, audit, compare_rows, key, load, read, unique


def select(recipes, inventory, guide, passed):
    # Lines are inventory coordinates, not current source locations or permanent IDs.
    by_line = defaultdict(list)
    for row in inventory:
        by_line[row["Header"], row["Line"]].append(row)
    routes = {key(row): row for row in guide}
    seen = set()
    topics = Counter()
    selected = []
    for name, recipe in unique(recipes, lambda r: r["Recipe"], "pilot.csv").items():
        topic = recipe["Topic"]
        if not name or not recipe["Task"].strip() or not recipe["Acceptance"].strip():
            raise ValueError(f"{name}: missing recipe or acceptance criteria")
        for line in recipe["Lines"].split("|"):
            location = recipe["Header"], line
            matches = by_line[location]
            if len(matches) != 1 or location in seen:
                raise ValueError(f"{name}: missing, ambiguous or repeated declaration {location}")
            seen.add(location)
            row = matches[0]
            route = routes.get(key(row))
            if route and route["Evidence"] == "mapped":
                section, listing, tests = route["Section"], route["Listing"], route["Tests"]
            elif row["Decision"] == "mapped" and row["Evidence"] == "direct":
                section, listing, tests = row["Sections"], row["Listings"], row["Tests"]
            else:
                raise ValueError(f"{name}: no direct evidence for {location}")
            if not tests or not set(tests.split("|")) <= passed:
                raise ValueError(f"{name}: missing passing tests for {location}")
            topics[topic] += 1
            selected.append((topic, name, *key(row), row["Signature"], section, listing, tests))
    counts = Counter(r["Topic"] for r in recipes)
    if set(counts) != {"strings", "json", "memory", "coroutines"} or any(
            counts[t] < 3 or topics[t] < 10 for t in counts):
        raise ValueError("Expected at least three recipes and ten declarations per pilot topic")
    return selected


def resolve(reports):
    coverage = ROOT / "coverage"
    data = {n: read(coverage / (n + ".csv")) for n in MAPS}
    origin = load(coverage / "provenance.json")
    build = load(reports / "build.json")
    if build["coost"] != origin["coost"]:
        raise ValueError("Report and inventory use different coost revisions")
    summary = load(reports / "summary.json")
    if summary["group"] != "all":
        raise ValueError("Expected the complete test catalog")
    results = unique(summary["results"], lambda r: r["Name"], "summary.json")
    guide, _ = audit(data, origin, ROOT, set(results), {})
    compare_rows(read(reports / "guide.csv"), guide, "guide.csv")
    platform = {"mingw": "windows-mingw-x86_64", "msvc": "windows-msvc-x64"}[build["toolchain"]]
    expected = [dict(x, Platform=platform, Result=results[x["Test"]]["Status"]) for x in data["api"]]
    compare_rows(read(reports / "coverage.csv"), expected, "coverage.csv")
    overloads = read(reports / "overloads.csv")
    applicable = {(x["Header"], x["Line"], x["Signature"], x["Test"])
                  for x in overloads if x["Result"] == "pass"}
    for row in overloads:
        del row["Result"]
    compare_rows(overloads, data["overloads"], "overloads.csv")
    passed = {name for name, result in results.items() if result["Status"] == "pass"}
    rows = select(read(coverage / "pilot.csv"), data["inventory"], guide, passed)
    routed = {key(x) for x in guide}
    for _, recipe, header, line, name, signature, _, _, tests in rows:
        if (header, line, name) in routed and any(
                (header, line, signature, test) not in applicable for test in tests.split("|")):
            raise ValueError(f"{recipe}: unverified overload at {header}:{line}")
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reports", type=Path, help="reports/mingw or reports/msvc from the verified ZIP")
    rows = resolve(parser.parse_args().reports)
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow("Topic Recipe Header Line Name Signature Sections Listings Tests".split())
    writer.writerows(rows)


if __name__ == "__main__":
    main()
