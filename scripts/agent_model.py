# SPDX-License-Identifier: MIT
"""Validate a v1 agent record set without reading any referenced paths."""

import argparse
import hashlib
import json
from functools import cache
from pathlib import Path

from jsonschema import Draft202012Validator

from api_diff import normalize

ROOT = Path(__file__).resolve().parents[1]
TYPES = ("manifest", "declaration", "card", "example", "scenario", "recipe")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def declaration_id(kind, name, signature, condition):
    parts = [kind, name, normalize(signature), condition]
    require(all(x.strip() for x in parts), "incomplete declaration identity")
    payload = json.dumps(parts, ensure_ascii=False, separators=(",", ":"))
    return "decl:v1:" + hashlib.sha256(payload.encode("utf-8")).hexdigest()


def index(rows, field="id"):
    result = {}
    for row in rows:
        key = row[field]
        require(key not in result, f"duplicate {field}: {key}")
        result[key] = row
    return result


@cache
def validator(kind):
    path = ROOT / "agent" / "schemas" / "v1" / f"{kind}.schema.json"
    schema = json.loads(path.read_text(encoding="utf-8"))
    Draft202012Validator.check_schema(schema)
    return Draft202012Validator(schema)


def runtime_passes(claim, checks):
    """Return individual passing checks, never a cross-build verdict."""
    return [checks[k] for k in claim["checks"]
            if checks[k]["method"] == "runtime" and checks[k]["result"] == "pass"]


def validate(records):
    require(isinstance(records, list), "expected an array of records")
    groups = {kind: [] for kind in TYPES}
    for pos, record in enumerate(records):
        require(isinstance(record, dict) and record.get("type") in TYPES, f"record {pos}: unknown type")
        kind = record["type"]
        require(type(record.get("version")) is int and record["version"] == 1,
                f"record {pos}: unsupported {kind} version")
        error = next(validator(kind).iter_errors(record), None)
        if error:
            raise ValueError(f"record {pos} ({kind}) {error.json_path}: {error.message}")
        groups[kind].append(record)

    require(len(groups["manifest"]) == 1, "expected one manifest")
    manifest = groups["manifest"][0]
    builds = index(manifest["builds"])
    files = index(manifest["files"], "path")
    for path, file in files.items():
        require(file["build"] is None or file["build"] in builds, f"{path}: unknown build")
    for bid, build in builds.items():
        require(all(build[k] == manifest[k] for k in ("docs", "coost")), f"{bid}: revision mismatch")
        windows = build["compiler"] in ("mingw", "msvc")
        require(windows == (build["platform"] == "windows-x64"), f"{bid}: incompatible compiler")

    decls = index(groups["declaration"])
    examples = index(groups["example"])
    scenarios = index(groups["scenario"])
    index(groups["recipe"])
    index(groups["card"])
    cards = index(groups["card"], "declaration")
    require(decls and cards.keys() <= decls.keys(), "missing declaration")
    for did, decl in decls.items():
        expected = declaration_id(decl["kind"], decl["name"], decl["signature"], decl["condition"])
        require(did == expected, f"{did}: identity mismatch")
        require(decl["source"]["coost"] == manifest["coost"], f"{did}: source mismatch")
        require((did in cards) == (decl["completeness"] == "card"), f"{did}: card mismatch")
        require(set(decl["examples"]) <= examples.keys(), f"{did}: unknown example")
        require(set(decl["scenarios"]) <= scenarios.keys(), f"{did}: unknown scenario")

    for eid, example in examples.items():
        linked = {k for k, d in decls.items() if eid in d["examples"]}
        require(linked == set(example["declarations"]), f"{eid}: inconsistent declarations")

    checks = index(c for scenario in scenarios.values() for c in scenario["checks"])
    outcomes = {}
    for sid, scenario in scenarios.items():
        direct = set(scenario["direct"])
        context = set(index(scenario["context"], "declaration"))
        linked = {k for k, d in decls.items() if sid in d["scenarios"]}
        require(linked and linked == direct | context and not direct & context, f"{sid}: invalid roles")
        for check in scenario["checks"]:
            cid = check["id"]
            require(check["build"] in builds and check["report"] in files, f"{cid}: unknown evidence")
            require(files[check["report"]]["build"] == check["build"], f"{cid}: report build mismatch")
            run = (check["build"], check["test"], check["method"])
            require(outcomes.setdefault(run, check["result"]) == check["result"], f"{cid}: conflicting results")
            role = context if check["method"] == "indirect" else direct
            require(check["declaration"] in role, f"{cid}: incompatible role")

    for did, card in cards.items():
        require(set(card["examples"]) <= set(decls[did]["examples"]), f"{did}: unrelated example")
        require(set(card["related"]) <= decls.keys() - {did}, f"{did}: invalid related declaration")
        for claim in card["claims"]:
            require(all(k in checks and checks[k]["declaration"] == did for k in claim["checks"]),
                    f"{did}: unrelated check")
            if claim["nature"] == "unknown":
                require(claim["statement"] == "unknown" and not claim["checks"], f"{did}: false guarantee")
            else:
                require(claim["statement"] != "unknown", f"{did}: missing statement")
            if claim["nature"] == "observation":
                require(runtime_passes(claim, checks), f"{did}: observation without a runtime pass")

    for recipe in groups["recipe"]:
        ids = set(recipe["declarations"])
        require(ids <= decls.keys(), f'{recipe["id"]}: unknown declaration')
        for field in ("examples", "scenarios"):
            available = {ref for did in ids for ref in decls[did][field]}
            require(set(recipe[field]) <= available, f'{recipe["id"]}: unrelated {field}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("records", type=Path, help="UTF-8 JSON array with one manifest")
    args = parser.parse_args()
    records = json.loads(args.records.read_text(encoding="utf-8"))
    validate(records)
    print(f"Validated {len(records)} records")


if __name__ == "__main__":
    main()
