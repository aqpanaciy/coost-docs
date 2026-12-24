# SPDX-License-Identifier: MIT
"""Compile a local v1 pilot from a pinned coost tree and verified release evidence."""

import argparse
import hashlib
import io
import json
import re
import subprocess
import tempfile
import textwrap
import zipfile
from pathlib import Path

from agent_model import ROOT, declaration_id, index, require, validate
from api_diff import normalize
from check_consistency import book_sources, key, load, read, unique
from check_pilot import resolve


def digest(data):
    return hashlib.sha256(data).hexdigest()


def encode(obj):
    return (json.dumps(obj, ensure_ascii=False, sort_keys=True, separators=(",", ":")) + "\n").encode()


def git(root, *args):
    return subprocess.check_output(["git", "-C", root, *args], encoding="utf-8").strip()


def evidence(archive, sha, compiler, tmp):
    raw = archive.read_bytes()
    require(digest(raw) == sha, f"{archive}: SHA-256 mismatch")
    reports = tmp / "reports" / compiler
    reports.mkdir(parents=True)
    with zipfile.ZipFile(io.BytesIO(raw)) as z:
        names = z.namelist()
        require(len(names) == len(set(names)), "duplicate ZIP member")
        for name in names:
            if re.fullmatch(rf"reports/{compiler}/(build\.json|summary\.json|guide\.csv|coverage\.csv|"
                            r"overloads\.csv|listings/[a-z_0-9]+\.json)", name):
                path = tmp / name
                path.parent.mkdir(exist_ok=True)
                path.write_bytes(z.read(name))
    return reports


def source(row, library, sha):
    header = "co/" + row["Header"]
    path = "include/" + header
    line = int(row["Line"])
    lines = (library / path).read_text(encoding="utf-8").splitlines()
    require(1 <= line <= len(lines), f"{path}:{line} outside header")
    signature = row["Signature"]
    start = line - int(signature.startswith("template") and not lines[line-1].lstrip().startswith("template"))
    require(start > 0, f"{path}:{line} missing template prefix")
    text = " ".join(lines[start-1:line])
    require(normalize(re.split(r"[;{]", text)[0]) == normalize(signature),
            f"{path}:{line} expected {signature}, refresh inventory or disambiguate")
    return dict(header=header, path=path, lines=list(range(start, line+1)), coost=sha)


def fragment(path, tag):
    text = (ROOT / path).read_text(encoding="utf-8")
    marks = [f"// {op}::{tag}[]" for op in ("tag", "end")]
    require(all(text.count(x) == 1 for x in marks) and text.index(marks[0]) < text.index(marks[1]),
            f"{path}: missing or ambiguous tag {tag}")
    return textwrap.dedent(text.split(marks[0])[1].split(marks[1])[0]).strip("\n") + "\n"


def record(kind, name, **fields):
    return dict(type=kind, version=1, id=kind + ":" + name, **fields)


def detailed_claims(card, decl, proof):
    """Keep usage guidance distinct from individual runtime observations."""
    src = decl["source"]
    basis = f"{src['header']}:{src['lines'][-1]} / " + ", ".join(decl["sections"])
    fields = ("purpose", "selection", "parameters", "preconditions", "result", "errors")
    require(set(card) == {"id", "declaration", "observed", *fields},
            f"{card['id']}: expected {fields} and observed")
    claims = []
    for prop in fields:
        nature = "limitation" if prop in ("preconditions", "errors") else "implementation"
        claims.append(dict(property=prop, nature=nature, statement=card[prop], basis=basis, checks=[]))
    claims.append(dict(property="result", nature="observation", statement=card["observed"],
                       basis="Linked runtime checks on the recorded build.", checks=proof))
    return claims


def compile_records(library, reports, metadata):
    info = load(reports / "build.json")
    sha = (ROOT / "scripts/coost.rev").read_text().strip()
    require(info["coost"] == sha == git(library, "rev-parse", "HEAD")
            and not git(library, "status", "--porcelain", "--", "include/co"), "expected clean pinned headers")
    compiler = reports.name
    require(not info["modified"] and info["toolchain"] == compiler and "release" in info["compiler"].lower(),
            "expected clean matching Release evidence")
    docs = info["docs"]
    require(re.fullmatch("[0-9a-f]{40}", docs) and not git(ROOT, "diff", "--name-only", docs, "--",
            "snippets", "tests", "xmake.lua", "docs/ru"), "book, listing or test sources differ from release")
    build = dict(id=f"build:{compiler}-release", platform="windows-x64", compiler=compiler,
                 compiler_version=info["compiler"], mode="release", coost=sha, docs=docs)
    rows = resolve(reports)
    inv = unique(read(ROOT / "coverage/inventory.csv"), key, "inventory.csv")
    recipes = index(read(ROOT / "coverage/pilot.csv"), "Recipe")
    sections, tags = book_sources(ROOT, {})
    outputs = load(ROOT / "tests/process-output.json")
    results = index(load(reports / "summary.json")["results"], "Name")
    files, records, examples, tests = {}, [], {}, {}
    for path in ("LICENSES/MIT.txt", "LICENSES/CC-BY-SA-4.0.txt"):
        files[path] = (ROOT / path).read_text(encoding="utf-8").encode()
    report = f"reports/{compiler}/summary.json"
    topics = set()
    for rid, meta in sorted(index(metadata).items()):
        slug = rid.removeprefix("recipe:")
        require(rid == "recipe:" + slug and slug in recipes, f"{rid}: unknown recipe")
        recipe = recipes[slug]
        topics.add(recipe["Topic"])
        detailed = recipe["Topic"] in ("strings", "json")
        cards = index(meta.get("cards", []) if detailed else [meta], "declaration")
        checks, ids, links = [], [], set()
        for _, name, header, line, symbol, sig, anchors, paths, names in sorted(rows):
            if name != slug:
                continue
            row = inv[header, line, symbol]
            did = declaration_id(row["Kind"], symbol, sig, row["Target"])
            require(did not in ids, f"{rid}: ambiguous {did} at {header}:{line}")
            ids.append(did)
            refs = []
            for path in paths.split("|"):
                available = tags[path]
                tag = meta.get("tags", {}).get(path, available[0] if len(available) == 1 else None)
                require(tags[path].count(tag) == 1, f"{rid}: ambiguous or missing {path} tag {tag}")
                target = Path(path).stem + "_example"
                proof = load(reports / "listings" / (target+".json"))
                require(proof["OutputVerified"] and not proof["Timeout"] and proof["Exit"] == 0,
                        f"{rid}: unverified output for {path}")
                expected = outputs[target]
                eid = "example:" + tag.replace("_", "-")
                item = examples.setdefault(eid, record("example", eid.split(":")[1], declarations=[],
                    path=path, tag=tag, command="xmake run "+target,
                    expected=(expected["Out"]+expected["Err"]).rstrip("\n"), license="MIT"))
                require((item["path"], item["tag"]) == (path, tag), f"{rid}: ambiguous {eid}")
                item["declarations"].append(did)
                refs.append(eid)
                links.add(eid)
                files[path] = (ROOT / path).read_bytes().replace(b"\r\n", b"\n")
            for test in names.split("|"):
                entry = results[test]
                path = entry["Source"]
                require(re.fullmatch(r"tests/[\w/-]+\.cc", path) and entry["Status"] == "pass",
                        f"{rid}: missing test evidence for {test}")
                files[path] = (ROOT / path).read_bytes().replace(b"\r\n", b"\n")
                tests[test] = entry
                cid = digest(encode([did, test, build["id"]]))
                checks.append(dict(id="check:run-"+cid, declaration=did, test=test, build=build["id"],
                                   method="runtime", result=entry["Status"], report=report))
            records.append(dict(version=1, type="declaration", id=did, kind=row["Kind"], name=symbol,
                signature=sig, condition=row["Target"], source=source(row, library, sha),
                sections=sorted(anchors.split("|")), examples=sorted(refs), scenarios=["scenario:"+slug],
                completeness="card" if did in cards else "index"))
        primary = meta["declaration"]
        require(ids.count(primary) == 1, f"{rid}: missing or ambiguous declaration {primary}")
        if detailed:
            require(set(cards) == set(ids), f"{rid}: missing or unrelated cards {sorted(set(cards) ^ set(ids))}")
            require(cards[primary]["id"] == "card:"+slug, f"{rid}: inconsistent primary card")
        for did, card in cards.items():
            proof = sorted(c["id"] for c in checks if c["declaration"] == did)
            decl = next(d for d in records if d["id"] == did)
            if detailed:
                claims = detailed_claims(card, decl, proof)
            else:
                claims = [dict(c, checks=[] if c["nature"] == "unknown" else proof) for c in card["claims"]]
            records.append(dict(version=1, type="card", id=card["id"] if detailed else "card:"+slug,
                                declaration=did, claims=claims, related=sorted(set(ids)-{did}),
                                examples=decl["examples"]))
        records.extend([
            record("scenario", slug, direct=sorted(ids), context=[], acceptance=recipe["Acceptance"],
                   checks=sorted(checks, key=lambda x: x["id"])),
            record("recipe", slug, declarations=sorted(ids), task=recipe["Task"], steps=meta["steps"],
                   examples=sorted(links), scenarios=["scenario:"+slug], acceptance=recipe["Acceptance"])])
    require(topics == {r["Topic"] for r in recipes.values()}, "missing pilot topic")
    records.extend(examples.values())
    files[report] = encode(dict(build=build, results=[tests[t] for t in sorted(tests)]))
    return build, records, files, sections, tests


def escape(text):
    return re.sub(r"([\\\x60*_[\]<>|#])", r"\\\1", text)


def fence(text, lang=""):
    delim = "~" * max([3] + [len(m)+1 for m in re.findall("~+", text)])
    return f"{delim}{lang}\n{text.rstrip(chr(10))}\n{delim}"


def render(build, records, files, sections, tests, release):
    by_id = index(records)
    cards = index((r for r in records if r["type"] == "card"), "declaration")
    extra = "agent/checks/strings_json.cc"
    files[extra] = (ROOT / extra).read_text(encoding="utf-8").encode()
    nav = ["# coost pilot", f"Evidence from {release} / {build['id']}", build["coost"]]
    for recipe in sorted((r for r in records if r["type"] == "recipe"), key=lambda r: r["id"]):
        slug = recipe["id"].split(":")[1]
        primary = by_id["card:"+slug]["declaration"]
        scenario = by_id["scenario:"+slug]
        title = escape(recipe["task"])
        decls = [by_id[i] for i in recipe["declarations"]]
        names = sorted({d["name"] for d in decls})
        nav.append(f"- [{title}]({slug}.md) — " + escape(", ".join(names)))
        lines = ["# "+title, "[Index](index.md)", *[f"{i}. {escape(s)}" for i, s in enumerate(recipe["steps"], 1)],
                 "## Acceptance", escape(recipe["acceptance"])]
        ordered = sorted(decls, key=lambda x: (x["id"] != primary, x["name"], x["id"]))
        if len(ordered) > 1 and all(d["id"] in cards for d in ordered):
            lines += ["## Choose a declaration",
                      *[f"- [{escape(d['signature'])}](#{cards[d['id']]['id'][5:]})" for d in ordered],
                      f"[Supplementary C++ checks]({extra}) are separate from the release report."]
        lines += ["## Evidence", build["id"]+" / "+build["coost"]]
        for d in ordered:
            src = d["source"]
            card = cards.get(d["id"])
            if card:
                lines.append(f'<a id="{card["id"][5:]}"></a>')
            lines += ["### "+escape(d["name"]), f"`#include \"{src['header']}\"` (line {src['lines'][-1]})",
                      fence(d["signature"], "cpp"), d["id"]]
            if card:
                for claim in card["claims"]:
                    detail = " — "+escape(claim["basis"]) if claim["nature"] in ("unknown", "contract") else ""
                    lines.append(f"**{claim['property']} ({claim['nature']})** "+escape(claim["statement"])+detail)
                related = [f"[{escape(by_id[k]['signature'])}](#{cards[k]['id'][5:]})"
                           for k in card["related"] if k in cards]
                if related:
                    lines.append("Related · " + " · ".join(related))
                lines.append("Listings · " + ", ".join(f"[{by_id[e]['tag']}]({by_id[e]['path']})"
                                                       for e in card["examples"]))
            lines.append("Book · "+", ".join(escape(sections[s]+"#"+s) for s in d["sections"]))
            for check in scenario["checks"]:
                if check["declaration"] == d["id"]:
                    test = check["test"]
                    lines.append(f"- [{escape(test)}]({tests[test]['Source']}) · [pass]({check['report']})")
        for eid in recipe["examples"]:
            e = by_id[eid]
            lines += [f"## [{e['tag']}]({e['path']})", fence(fragment(e["path"], e["tag"]), "cpp"),
                      fence(e["command"]+"\n"+e["expected"])]
        files[slug+".md"] = ("\n\n".join(lines)+"\n").encode()
    nav.append("## Header lookup for tasks outside these pages")
    for r in sorted(read(ROOT / "coverage/pilot.csv"), key=lambda x: x["Recipe"]):
        if "recipe:"+r["Recipe"] not in by_id:
            nav.append(f"- {escape(r['Task'])} — co/{r['Header']}")
    files["index.md"] = ("\n\n".join(nav)+"\n").encode()
    files["NOTICE.txt"] = ("coost-docs, (c) 2026 coost-docs contributors\n"
                           "Documentation: LICENSES/CC-BY-SA-4.0.txt\n"
                           "Examples and tests: LICENSES/MIT.txt\n"
                           "Source: https://github.com/aqpanaciy/coost-docs\n").encode()
    manifest = dict(type="manifest", version=1, release=release, docs=build["docs"], coost=build["coost"],
                    builds=[build], files=[dict(path=p, sha256=digest(b),
                    build=build["id"] if p.startswith("reports/") else None) for p, b in sorted(files.items())])
    data = [manifest, *sorted(records, key=lambda r: r["id"])]
    validate(data)
    files["records.jsonl"] = b"".join(map(encode, data))
    return files


def generate(library, archive, sha, compiler, metadata, out):
    require(not out.exists(), f"{out}: choose a new output directory")
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as directory:
        tmp = Path(directory)
        reports = evidence(archive, sha, compiler, tmp)
        build, records, files, sections, tests = compile_records(library, reports, load(metadata))
        render(build, records, files, sections, tests, load(reports/"build.json")["version"])
        for path, data in files.items():
            dest = tmp / "bundle" / path
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        (tmp/"bundle").rename(out)
    print(f"{len(records)+1} records, {len(files)} files in {out}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("library", "archive", "metadata", "out"):
        parser.add_argument("--"+name, type=Path, required=True)
    parser.add_argument("--sha", required=True, help="trusted SHA-256 of the release ZIP")
    parser.add_argument("--compiler", choices=("mingw", "msvc"), required=True)
    try:
        generate(**vars(parser.parse_args()))
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError, zipfile.BadZipFile) as exc:
        parser.error(str(exc))
