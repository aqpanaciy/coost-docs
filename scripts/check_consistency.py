# SPDX-License-Identifier: MIT
"""Audit the reviewed Windows API snapshot, book and independent evidence."""
import argparse
import csv
import hashlib
import json
import re
import sys
from collections import Counter, defaultdict
from html import unescape
from html.parser import HTMLParser
from pathlib import Path
from urllib.parse import unquote

ROOT = Path(__file__).resolve().parents[1]
SKIP = "[contract][files] symbolic link points to a separate file"
MAPS = "inventory api guide overloads review scenarios transfers reassessment".split()


def require(ok, source, reason, action):
    if not ok:
        raise ValueError(f"{source}: {reason}. {action}")


def read(path):
    with path.open(encoding="utf-8-sig", newline="") as stream:
        return list(csv.DictReader(stream))


def load(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def key(row):
    return row["Header"], row["Line"], row.get("Name", row.get("Symbol"))


def link(row):
    return row["Header"], row["Symbol"], row["Test"]


def unique(rows, identity, source):
    result = {}
    for i, row in enumerate(rows, 2):
        k = identity(row)
        require(k not in result, f"{source}:{i}", f"duplicate {k}", "Keep one reviewed relationship")
        result[k] = row
    return result


def compare_rows(actual, expected, source):
    def counts(rows):
        return Counter(tuple(sorted(row.items())) for row in rows)
    a, e = counts(actual), counts(expected)
    if a != e:
        example = dict(next(iter((a - e) or (e - a))))
        raise ValueError(f"{source}: unexpected or missing record {example}. Regenerate from this checkout")


def check_origin(data, origin, pin, library):
    require(origin["coost"] == pin, "coverage/provenance.json", "unreviewed coost revision",
            "Run api_diff.py and review every change before updating provenance")
    paths = {p.relative_to(library).as_posix() for p in (library / "include/co").rglob("*") if p.is_file()}
    expected = {p for p in origin["sources"] if p.startswith("include/")}
    require(paths == expected, "include/co", sorted(paths ^ expected), "Review header additions and removals")
    for path, digest in origin["sources"].items():
        actual = hashlib.sha256((library / path).read_bytes().replace(b"\r\n", b"\n")).hexdigest()
        require(actual == digest, path, "unreviewed source change",
                "Compare revisions and check transfers, signatures and decisions")
    for name, spec in origin["baselineKeys"].items():
        keys = sorted([r[f] for f in spec["fields"]] for r in data[name]
                      if r.get("Test") not in origin["addedTests"])
        digest = hashlib.sha256(json.dumps(keys, separators=(",", ":")).encode()).hexdigest()
        require(len(keys) == spec["count"] and digest == spec["sha256"], f"coverage/{name}.csv",
                "v1.0.0 keys changed", "Retain historical keys and record transfers separately")


def book_sources(root, report):
    sections, listings = {}, defaultdict(list)
    tags = 0
    base = root / "docs/ru"
    for chapter in re.findall(r"^include::([\w/-]+\.adoc)\[\]", (base / "book.adoc").read_text(
            encoding="utf8"), re.M):
        for i, line in enumerate((base / chapter).read_text(encoding="utf8").splitlines(), 1):
            where = f"docs/ru/{chapter}:{i}"
            anchor = re.match(r"\[\[([\w-]+)\]\]", line)
            if anchor:
                require(anchor[1] not in sections, where, anchor[1], "Use a unique anchor")
                sections[anchor[1]] = chapter
            match = re.match(r"include::(.+?)\[.*?\btag=([^,\]]+)", line)
            if match:
                file = match[1].replace("{root}/", "").replace("{snippets}/", "snippets/")
                tag = match[2]
                text = (root / file).read_text(encoding="utf8")
                start, end = f"tag::{tag}[]", f"end::{tag}[]"
                require(text.count(start) == text.count(end) == 1 and text.index(start) < text.index(end)
                        and text.split(start)[1].split(end)[0].strip(), where, f"{file} tag {tag}",
                        "Restore a unique nonempty tagged region")
                listings[file].append(tag)
                tags += 1
    report["includeTags"] = tags
    return sections, listings


def scenario_map(data, inventory, evidence):
    remaining = defaultdict(list)
    for k, row in unique(data["review"], key, "coverage/review.csv").items():
        require(k in inventory, "coverage/review.csv", k, "Restore the inventory key")
        if row["Test"]:
            require(row["Test"] in evidence[k], "coverage/review.csv", k, "Restore the reviewed test")
        else:
            remaining[k[0], k[1].split("|")[0]].append(k)
    cases = unique(data["scenarios"], lambda r: r["Scenario"], "coverage/scenarios.csv")
    mapping = {}
    for name, row in cases.items():
        where = f"coverage/scenarios.csv:{name}"
        require(name and row["Direct"] and row["Acceptance"].strip() and
                bool(row["Context"]) == bool(row["ContextBasis"].strip()), where, "missing rationale",
                "Explain both acceptance and contextual use")
        for role in ("Direct", "Context"):
            for line in row[role].split("|") if row[role] else ():
                keys = remaining.pop((row["Header"], line), [])
                require(keys, where, f"unknown or duplicate line {line}", "Check the historical review key")
                for k in keys:
                    require(bool(evidence[k]) == (role == "Direct"), where, k,
                            "Link direct evidence only and keep context uncredited")
                    mapping[k] = name, role, row["Acceptance" if role == "Direct" else "ContextBasis"]
    require(not remaining, "coverage/scenarios.csv", list(remaining)[:3], "Assign all reviewed keys")
    return mapping


def check_reassessment(data, inventory, mapping, evidence):
    source = "coverage/reassessment.csv"
    rows = unique(data["reassessment"], key, source)
    deferred = {k for k, r in inventory.items() if r["Decision"] == "defer"}
    context = {k for k, (_, role, _) in mapping.items() if role == "Context"}
    require(deferred.isdisjoint(context) and rows.keys() == (deferred | context), source,
            f"unexpected or missing keys {sorted(rows.keys() ^ (deferred | context))[:3]}",
            "Reconcile every deferred and contextual declaration exactly once")
    witnesses = defaultdict(set)
    for k, (scenario, role, _) in mapping.items():
        if role == "Direct":
            witnesses[scenario].update(evidence[k])
    stages = {"string.h": "25", "print.h": "25", "mem.h": "26", "stl.h": "26",
              "co.h": "27", "sock.h": "27", "tasked.h": "27", "def.h": "27"}
    for k, row in rows.items():
        where = f"{source}:{k}"
        require(row["Priority"] in ("P1", "P2") and row["Environment"] in
                ("portable", "loopback", "epoll", "iocp", "clock", "filesystem", "child"),
                where, "invalid profile", "Specify the priority and execution environment")
        if k in context:
            scenario = mapping[k][0]
            require(row["Method"] == "context" and row["Stage"] == "32" and row["Owner"].strip()
                    and row["Scenario"] == scenario and row["Test"] in witnesses[scenario]
                    and not row["Oracle"], where, "invalid context witness",
                    "Use a direct test of the owning scenario and its ContextBasis")
        else:
            require(row["Method"] in ("direct", "compile", "defer") and row["Oracle"].strip()
                    and row["Stage"] == stages.get(k[0]) and not any(row[f] for f in ("Owner", "Scenario", "Test")),
                    where, "invalid deferred decision", "Specify a stage and independent acceptance check")
        if row["Method"] == "defer" or row["Impact"] or row["Revisit"]:
            require(row["Impact"].strip() and row["Revisit"].strip(), where, "incomplete deferral",
                    "Explain the reader impact and the condition for resuming verification")
    return Counter(r["Method"] for r in rows.values())


def compact_delta(diff, origin):
    require(diff["status"] == "passed" and diff["old"] == origin["baselineCoost"] and
            diff["new"] == origin["coost"] and set(diff["changes"]) == {"mingw", "msvc"},
            "api_diff/report.json", "wrong revision or incomplete profiles",
            "Compare the baseline and the pinned coost commits")
    entries = []
    for profile, changes in diff["changes"].items():
        for change in changes:
            for side in ("before", "after"):
                for d in change[side]:
                    entries.append((profile, side, d["header"], str(d["line"]), d["name"],
                                    ",".join(change["changes"])))
    return [" ".join(x) for x in sorted(entries)]


def check_transfers(moves, origin, diff):
    expected = origin["changes"]
    if diff is not None:
        actual = compact_delta(load(diff), origin)
        for profile in ("mingw", "msvc"):
            for side in ("before", "after"):
                catalog = load(diff.parent / side / profile / "declarations.json")
                found = {(d["header"], str(d["line"]), d["name"]) for d in catalog}
                for k, move in moves.items():
                    name = k[2]
                    if side == "after" and name == "co::once_closure::~once_closure":
                        name = "co::once_closure"  # implicit destructor belongs to the class
                    at = k[1] if side == "before" else move["Current"]
                    require((k[0], at, name) in found, "coverage/transfers.csv", (k, side, at, profile),
                            "Locate this declaration in the matching AST")
        require(actual == expected, "coverage/provenance.json",
                f"unreviewed delta {list(set(expected) ^ set(actual))[:3]}",
                "Classify each changed declaration from the API report")
    positions = defaultdict(list)
    for k, move in moves.items():
        positions["before", *k].append(k)
        positions["after", k[0], move["Current"], k[2]].append(k)
    changes = defaultdict(set)
    for row in expected:
        prefix, tags = row.rsplit(" ", 1)
        profile, side, header, line, name = prefix.split(" ", 4)
        keys = positions[side, header, line, name]
        require(keys, "coverage/transfers.csv", (profile, side, header, line, name),
                "Explain the changed declaration and its evidence")
        for k in keys:
            changes[k].add(f"{profile}:{side}:{tags}")
    return changes


def audit(data, origin, root, catalog, report, diff=None):
    pin = (root / "scripts/coost.rev").read_text().strip()
    report.update(coost=pin, origin=origin["origin"], baseline=origin["baseline"])
    sections, listings = book_sources(root, report)
    inv = unique(data["inventory"], key, "coverage/inventory.csv")
    api = unique(data["api"], link, "coverage/api.csv")
    moves = unique(data["transfers"], key, "coverage/transfers.csv")
    evidence = defaultdict(list)
    for i, row in enumerate(data["api"], 2):
        where = f"coverage/api.csv:{i}"
        require(row["Test"] in catalog and row["Status"] == "mapped" and row["Basis"].strip(), where,
                row["Test"], "Match the exact discovered test name and explain the evidence")
        require(row["Section"] in sections and row["Listing"] in listings, where,
                (row["Section"], row["Listing"]), "Restore the anchor and tagged listing")
    require(catalog == {k[2] for k in api}, "coverage/api.csv", sorted(catalog - {k[2] for k in api}),
            "Map every discovered test")
    unique(data["overloads"], lambda r: (key(r), r["Test"]), "coverage/overloads.csv")
    declarations = defaultdict(list)
    for i, row in enumerate(data["overloads"], 2):
        h, line, symbol = key(row)
        k = (h, line, symbol)
        if k not in inv:
            k = (h, line, symbol.partition("(")[0])
        require(k in inv and inv[k]["Stage"] and row["Signature"] == inv[k]["Signature"] and
                link(row) in api, f"coverage/overloads.csv:{i}", (k, row["Test"]),
                "Verify the full signature and exact API test before changing a line key")
        evidence[k].append(row["Test"])
        declarations[k].append(api[link(row)])
    mapping = scenario_map(data, inv, evidence)
    report["reassessment"] = check_reassessment(data, inv, mapping, evidence)
    check_origin(data, origin, pin, root.parent / "coost")
    routes = {}
    for i, route in enumerate(data["guide"], 2):
        where = f"coverage/guide.csv:{i}"
        require(route["Section"] in sections and route["Listing"] in listings, where,
                (route["Section"], route["Listing"]), "Restore the guide section and tagged listing")
        keys = [k for k, r in inv.items() if r["Stage"] and k[0] == route["Header"] and
                int(route["First"]) <= int(k[1].split("|")[0]) <= int(route["Last"])]
        require(keys, where, "empty route", "Check the historical line range")
        for k in keys:
            require(k not in routes, where, k, "Remove overlapping routes")
            routes[k] = route
    require(moves.keys() <= inv.keys(), "coverage/transfers.csv", moves.keys() - inv.keys(),
            "Use historical declaration keys")
    changes = check_transfers(moves, origin, diff)
    roles, guide, impacts = Counter(), [], []
    for k, r in inv.items():
        h, line, name = k
        decision = r["Decision"]
        where = f"coverage/inventory.csv:{h}:{line}:{name}"
        require(bool(r["Stage"]) == (k in routes), where, "missing guide route", "Check coverage/guide.csv")
        tests = evidence[k]
        role = decision
        references = []
        if decision == "mapped":
            for test in r["Tests"].split("|"):
                ref = (h, r["ApiSymbol"], test)
                require(ref in api, where, ref, "Review the original API evidence")
                references.append(api[ref])
            role = r["Evidence"]
        elif decision != "recheck":
            require(r["Reason"].strip() and decision in ("constraint", "alias", "defer", "exclude", "required"),
                    where, decision, "Provide a reviewed decision and reason")
        scenario, use, basis = mapping.get(k, ("", "", ""))
        if k in routes:
            if use == "Context":
                role = "context"
            elif h == "gen" and name in ("gen CLI", "output", "failure"):
                role = "cli"
                tests = ["scripts/check-generator.ps1"]
            elif decision == "required":
                role = "mapped"
            require(bool(tests) == (role in ("mapped", "recheck", "cli")), where, role,
                    "Supply direct evidence or a justified non-test decision")
            guide.append(dict(Header=h, Line=line, Symbol=name, Source=r["Source"], Signature=r["Signature"],
                              Section=routes[k]["Section"], Listing=routes[k]["Listing"], Evidence=role,
                              Tests="|".join(tests), Scenario=scenario, ContextBasis=basis if use == "Context" else ""))
        else:
            require(decision in ("mapped", "defer", "exclude"), where, decision, "Add a guide route")
        if h != "gen":
            roles["direct" if role in ("mapped", "recheck") else role] += 1
        if k in moves:
            move = moves[k]
            require(move["Reason"].strip() and int(move["Current"]) > 0, "coverage/transfers.csv", k,
                    "Explain the current declaration location")
            references += declarations[k]
            related = references + ([routes[k]] if k in routes else [])
            anchors = sorted({x["Section"] for x in related})
            impacts.append(dict(move, delta=sorted(changes[k]), decision=role, scenario=scenario,
                                signature=r["Signature"], target=r["Target"],
                                sections={s: sections[s] for s in anchors},
                                listings={x["Listing"]: listings[x["Listing"]] for x in related},
                                tests=sorted({x["Test"] for x in references}),
                                action="Review internal implementation" if role == "exclude" else
                                "Recheck the guide and constraints" if not references else "Rerun linked tests"))
    report.update(impacts=impacts, headers=len({k[0] for k in inv} - {"gen"}),
                  selectedNames=len({k[:2] for k in api if k[0] != "gen"}), declarations=sum(roles.values()),
                  roles=roles, scenarios=len(data["scenarios"]), generator=sum(k[0] == "gen" for k in inv),
                  guide=len(guide), direct=sum(v[1] == "Direct" for v in mapping.values()),
                  context=sum(v[1] == "Context" for v in mapping.values()))
    return guide, mapping


class Links(HTMLParser):
    def __init__(self):
        super().__init__()
        self.ids, self.links = set(), []
        self.anchor = None

    def handle_starttag(self, tag, attrs):
        values = dict(attrs)
        if "id" in values:
            self.ids.add(values["id"])
        if tag == "a" and values.get("href", "").startswith("#"):
            self.anchor = [unquote(values["href"][1:]), ""]

    def handle_data(self, data):
        if self.anchor:
            self.anchor[1] += data

    def handle_endtag(self, tag):
        if tag == "a" and self.anchor:
            self.links.append(tuple(self.anchor))
            self.anchor = None


def editions(build, guide, api, report):
    parser = Links()
    parser.feed((build / "html/index.html").read_text(encoding="utf8"))
    parser.close()
    targets = {a for a, _ in parser.links}
    needed = {x["Section"] for x in api + guide}
    missing = (targets - parser.ids) | (needed - targets)
    require(not missing, "html/index.html", sorted(missing), "Restore section links")
    expected = {(r["Section"], r["Symbol"]) for r in guide}
    wrong = expected - set(parser.links)
    require(not wrong, "html/index.html", sorted(wrong)[:3], "Restore exact index labels and targets")
    pdf = load(build / "reports/pdf-links.json")
    require(needed <= pdf.keys(), "pdf/coost-reference-ru.pdf", sorted(needed - pdf.keys()),
            "Restore named PDF links")
    # Both generators must emit the same references. A PDF link can wrap
    # onto a second line, so its annotation count is a lower-bound check.
    index = Counter()
    for name in ("guide-index.adoc", "symbols.adoc"):
        text = (build / "html" / name).read_text(encoding="utf8")
        require(text and text == (build / "pdf" / name).read_text(encoding="utf8"),
                name, "different generated indices", "Regenerate both editions")
        index.update((target, unescape(label)) for target, label in
                     re.findall(r"xref:([^\[]+)\[([^\]]+)\]", text))
    lost = index - Counter(parser.links)
    require(not lost, "html/index.html", list(lost)[:3], "Check both rendered index labels and targets")
    absent = Counter(a for a, _ in index.elements()) - Counter(pdf)
    require(not absent, "pdf/coost-reference-ru.pdf", dict(absent), "Check the index destinations")
    report.update(anchors=len(needed), htmlLabels=len(expected), pdfLinks=sum(pdf.values()),
                  indexLinks=sum(index.values()))
    for fmt in ("pdf", "html"):
        compare_rows(read(build / fmt / "guide.csv"), guide, fmt + "/guide.csv")


def runtime(data, build, info, summary, guide, mapping, report):
    reports = build / "reports"
    tool = info["toolchain"]
    platform = {"mingw": "windows-mingw-x86_64", "msvc": "windows-msvc-x64"}[tool]
    require(info["coost"] == report["coost"] and info["docs"] == report["docs"] and
            info["toolchain"] == report["toolchain"], "reports/build.json", "wrong revision or toolchain",
            "Rebuild in an isolated directory")
    require(summary.get("docs") == report["docs"] and summary.get("coost") == report["coost"],
            "reports/summary.json", "wrong test revision", "Run tests from the requested checkouts")
    stamp = (reports / "coverage.txt").read_text(encoding="utf-8-sig").splitlines()
    pin = report["coost"]
    require(stamp[:2] == [f"coost reference: {pin[:7]}, checkout: {pin}", "Build: " + info["compiler"]],
            "reports/coverage.txt", "wrong checkout or compiler", "Rebuild the coverage report")
    cpp17 = int(info["compiler"].split("__cplusplus=")[1]) >= 201703
    results = unique(summary["results"], lambda r: r["Name"], "reports/summary.json")
    names = {x["Test"] for x in data["api"]}
    states = {name: results.get(name, {}).get("Status", "not-run") for name in names}
    report["results"] = Counter(states.values())
    witnesses = {row["Test"] for row in data["reassessment"] if row["Method"] == "context"}
    report["contextWitnesses"] = Counter(states[name] for name in witnesses)
    for item in report["impacts"]:
        item["results"] = {name: states.get(name, "not-run") for name in item["tests"]}
    require(summary["group"] == "all" and set(results) == names,
            "reports/summary.json", f"missing or extra tests {sorted(names ^ set(results))}",
            "Run the complete catalog")
    coverage = [dict(x, Platform=platform, Result=states[x["Test"]]) for x in data["api"]]
    compare_rows(read(reports / "coverage.csv"), coverage, "reports/coverage.csv")
    targets = {key(r): r["Target"] for r in data["inventory"]}
    links, scenarios = [], []
    for row in data["overloads"]:
        k = key(row)
        if k not in targets:
            k = (*k[:2], k[2].partition("(")[0])
        target = targets[k]
        applies = not ((target == "cplusplus17" and not cpp17) or
                       (target == "msvc-legacy-cplusplus" and cpp17))
        state = states[row["Test"]] if applies else "not-applicable"
        links.append(dict(row, Result=state))
        if k in mapping:
            scenario, role, basis = mapping[k]
            scenarios.append(dict(Scenario=scenario, Role=role, Header=k[0], Line=k[1], Symbol=k[2],
                                  Basis=basis, Test=row["Test"], Result=state))
    for k, (name, role, basis) in mapping.items():
        if role == "Context":
            scenarios.append(dict(Scenario=name, Role=role, Header=k[0], Line=k[1], Symbol=k[2],
                                  Basis=basis, Test="", Result=""))
    compare_rows(read(reports / "overloads.csv"), links, "reports/overloads.csv")
    compare_rows(read(reports / "scenarios.csv"), scenarios, "reports/scenarios.csv")
    report["scenarioResults"] = Counter(x["Result"] for x in scenarios if x["Role"] == "Direct")
    report["overloadResults"] = Counter(x["Result"] for x in links)
    for row in scenarios:
        require(row["Role"] == "Context" or row["Result"] in ("pass", "not-applicable"),
                "reports/scenarios.csv", row, "Confirm every applicable mandatory direct test")
    for test, state in states.items():
        allowed = test == SKIP and state == "skip" and results[test]["Detail"] == "SKIP: Windows 1314 (ERROR_PRIVILEGE_NOT_HELD)"
        require(state == "pass" or allowed, "reports/summary.json", f"{test}: {state}",
                "Investigate the result without awarding passing evidence")
    gen = load(reports / "generator.json")
    require(gen and all(x["Result"] == "pass" for x in gen), "reports/generator.json",
            "missing or failed CLI cases", "Run the generator checks")
    report["generatorChecks"] = len(gen)
    editions(build, guide, data["api"], report)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("docs")
    parser.add_argument("toolchain", choices=["mingw", "msvc"])
    parser.add_argument("--delta", type=Path, help="Stage 20 report.json with sibling declaration trees")
    parser.add_argument("--preflight", action="store_true")
    args = parser.parse_args()
    reports = args.build / "reports"
    report = dict(status="failed", docs=args.docs, toolchain=args.toolchain)
    try:
        data = {n: read(ROOT / "coverage" / (n + ".csv")) for n in MAPS}
        origin = load(ROOT / "coverage/provenance.json")
        catalog = set(load(reports / "catalog.json"))
        guide, mapping = audit(data, origin, ROOT, catalog, report, args.delta)
        if not args.preflight:
            runtime(data, args.build, load(reports / "build.json"), load(reports / "summary.json"),
                    guide, mapping, report)
        report["status"] = "preflight" if args.preflight else "passed"
        print(f"Consistency {report['status']}: {len(guide)} guide entries, {len(mapping)} scenario keys")
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        (reports / "consistency.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")


if __name__ == "__main__":
    main()
