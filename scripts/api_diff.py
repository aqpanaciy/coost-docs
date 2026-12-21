# SPDX-License-Identifier: MIT
"""Compare trusted coost revisions in disposable Windows x64 workspaces."""
import argparse
import csv
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import time
from collections import defaultdict

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT.parent / "coost-project" / "api-tools"
PROFILES = ("mingw", "msvc")
BRANCH = re.compile(r"^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b")
FLAGS = {
    "mingw": ["g++", "-std=c++17", "-m64", "-O2", "-DNDEBUG", "-Iinclude"],
    "msvc": ["cl", "/nologo", "/std:c++17", "/EHsc", "/O2", "/DNDEBUG", "/Iinclude"],
}


def run(args, cwd):
    p = subprocess.run(args, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=180)
    if p.returncode:
        raise RuntimeError(f"{args[0]} failed: " + (p.stderr + p.stdout)[:2000].decode(errors="replace"))
    return p.stdout


def snapshot(repo, sha, dest):
    if not re.fullmatch("[0-9a-f]{40}", sha) or run(
            ["git", "cat-file", "-t", sha], repo).strip() != b"commit":
        raise ValueError(f"Expected a full commit SHA: {sha}")
    # Read blobs, avoiding checkout filters, export-subst and the developer's worktree.
    names = run(["git", "ls-tree", "-r", "--name-only", "-z", sha, "include", "src", "gen"], repo)
    files = names.decode().split("\0")[:-1]
    blobs = subprocess.run(["git", "cat-file", "--batch", "-Z"], cwd=repo, check=True,
                           input=b"".join(f"{sha}:{f}\0".encode() for f in files),
                           stdout=subprocess.PIPE).stdout
    stream = io.BytesIO(blobs)
    hashes = {}
    for name in files:
        path = (dest / name).resolve()
        if not path.is_relative_to(dest) or path.exists():
            raise ValueError(f"Unsafe or duplicate path: {name}")
        meta = bytearray()
        while (ch := stream.read(1)) and ch != b"\0":
            meta.extend(ch)
        oid, kind, size = meta.split()
        if kind != b"blob":
            raise ValueError(name)
        data = stream.read(int(size))
        if stream.read(1) != b"\0":
            raise ValueError("Incomplete Git output")
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        hashes[name] = oid.decode()
    return hashes


def native(root, profile, headers, report):
    # Compile unmodified headers first. Then ask the native preprocessor which
    # branches it selected, including conditions depending on system headers.
    flags = FLAGS[profile]
    unit = root / "probe.cpp"
    source = "".join(f"#include <co/{h}>\n" for h in headers)
    source += '\nstatic_assert(sizeof(void*) == 8);\n'
    unit.write_text(source)
    syntax = flags + (["/Zs"] if profile == "msvc" else ["-fsyntax-only"]) + [unit.name]
    report.update(syntax=syntax, compiler=shutil.which(flags[0]), headers=headers)
    run(syntax, root)
    inc = root / "include/co"
    originals = {h: (inc / h).read_bytes() for h in headers}
    branches = {}
    for h, data in originals.items():
        lines = data.decode("utf-8-sig").splitlines(True)
        for i, line in enumerate(lines):
            m = BRANCH.match(line)
            if m and m[1] != "endif":
                if line.rstrip().endswith("\\"):
                    raise ValueError(f"Review continued directive in {h}:{i+1}")
                key = len(branches)
                branches[h, i] = key
                lines[i] += f"\nCOOST_API_BRANCH_{key}\n"
        (inc / h).write_text("".join(lines), encoding="utf8", newline="")
    keys = "__cplusplus _MSVC_LANG _MSC_VER _MSC_FULL_VER __GNUC__ __GNUC_MINOR__ __GNUC_PATCHLEVEL__ _WIN32 _WIN64 NDEBUG"
    unit.write_text(source + "".join(f"COOST_API_VALUE_{k} {k}\n" for k in keys.split()))
    command = flags + (["/E"] if profile == "msvc" else ["-E"]) + [unit.name]
    pp = run(command, root).decode(errors="replace")
    values = dict(re.findall(r"COOST_API_VALUE_(\w+)[ \t]+(\S+)", pp))
    macros = {k: v for k, v in values.items() if k != v}
    if not all(k in macros for k in ("__cplusplus", "_WIN64", "_MSC_VER" if profile == "msvc" else "__GNUC__")):
        raise ValueError("Incomplete compiler macro probe")
    active = set(map(int, re.findall(r"COOST_API_BRANCH_(\d+)", pp)))
    report.update(command=command, macros=macros, branches={})
    unit.write_text(source)
    guards = {}
    for h, data in originals.items():
        lines = data.decode("utf-8-sig").splitlines(True)
        stack = []
        for i, line in enumerate(lines):
            m = BRANCH.match(line)
            if m:
                if m[1] == "endif":
                    stack.pop()
                else:
                    if m[1] in ("elif", "else"):
                        stack[-1].append(line.strip())
                    else:
                        stack.append([line.strip()])
                    enabled = branches[h, i] in active
                    report["branches"][f"{h}:{i+1}"] = enabled
                    if m[1] != "else":
                        lines[i] = ("#elif " if m[1] == "elif" else "#if ") + str(int(enabled)) + "\n"
            guards[h, i+1] = " / ".join(" | ".join(x) for x in stack)
        (inc / h).write_text("".join(lines), encoding="utf8", newline="")
    return guards


def declarations(root, profile, headers, meta, clang, guards):
    from clang import cindex as c
    K = c.CursorKind
    args = ["-std=c++17", "-DNDEBUG", "-I" + str(root / "include"),
            "-resource-dir=" + str(clang.parent / "lib/clang/23")]
    if profile == "msvc":
        ver = meta["macros"]["_MSC_VER"]
        args += ["--target=x86_64-pc-windows-msvc", f"-fms-compatibility-version={ver[:2]}.{ver[2:]}",
                 "-D__cplusplus=" + meta["macros"]["__cplusplus"], "-Wno-builtin-macro-redefined"]
        for folder in os.environ["INCLUDE"].split(";"):
            if folder:
                args.extend(["-isystem", folder])
    else:
        args.append("--target=x86_64-w64-windows-gnu")
    meta["clangArgs"] = args
    start = time.monotonic()
    unit = c.Index.create().parse(str(root / "probe.cpp"), args=args,
                                  options=c.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD)
    meta["diagnostics"] = [str(d) for d in unit.diagnostics]
    if any(d.severity >= c.Diagnostic.Error for d in unit.diagnostics):
        raise ValueError("\n".join(meta["diagnostics"][:8]))
    inc = root / "include/co"
    sources = {h: (inc / h).read_bytes() for h in headers}
    paths = {str(inc / h).lower(): h for h in headers}
    kinds = {K.FUNCTION_DECL: "func", K.CXX_METHOD: "func", K.CONSTRUCTOR: "func",
             K.DESTRUCTOR: "func", K.CONVERSION_FUNCTION: "func", K.FUNCTION_TEMPLATE: "func",
             K.ENUM_DECL: "enum", K.ENUM_CONSTANT_DECL: "value", K.TYPEDEF_DECL: "typedef",
             K.TYPE_ALIAS_DECL: "alias", K.TYPE_ALIAS_TEMPLATE_DECL: "alias", K.USING_DECLARATION: "using",
             K.USING_DIRECTIVE: "using", K.VAR_DECL: "var", K.FIELD_DECL: "var",
             K.MACRO_DEFINITION: "macro", K.CLASS_TEMPLATE: "record", K.CLASS_DECL: "record",
             K.STRUCT_DECL: "record", K.UNION_DECL: "record", K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION: "record"}
    records = []
    manual = []
    def stable(value):
        # Clang embeds absolute paths and coordinates in anonymous type names.
        return re.sub(r"\((anonymous|unnamed|lambda)([^()]*) at .*?:\d+:\d+\)", r"(\1\2)", value)


    def walk(parent, scope):
        for cur in parent.get_children():
            loc = cur.location
            if not loc.file:
                continue
            h = paths.get(loc.file.name.replace("/", "\\").lower())
            if not h:
                continue
            k = cur.kind
            if k in (K.INCLUSION_DIRECTIVE, K.MACRO_INSTANTIATION, K.CXX_ACCESS_SPEC_DECL):
                continue
            name = stable(cur.spelling) or "(anonymous)"
            if k in (K.CONSTRUCTOR, K.DESTRUCTOR) or (k == K.FUNCTION_TEMPLATE and scope and
                    name.startswith(scope[-1] + "<")):
                name = name.split("<")[0]
            if k in (K.STRUCT_DECL, K.CLASS_DECL) and cur.type.spelling.startswith(
                    "::".join(scope + [name]) + "<"):
                name = cur.type.spelling[len("::".join(scope)) + (2 if scope else 0):]
            full = "::".join(scope + [name])
            if k in (K.NAMESPACE, K.LINKAGE_SPEC):
                walk(cur, scope + [name] if k == K.NAMESPACE else scope)
                continue
            kind = kinds.get(k)
            if not kind:
                if k.is_reference() or k.is_attribute() or k in (
                        K.TEMPLATE_TYPE_PARAMETER, K.TEMPLATE_NON_TYPE_PARAMETER, K.TEMPLATE_TEMPLATE_PARAMETER):
                    continue
                manual.append([h, loc.line, full, k.name])
                kind = "manual"
            data = sources[h]
            start, end = cur.extent.start.offset, cur.extent.end.offset
            body = ""
            defaults = []
            if kind == "func":
                for child in cur.get_children():
                    if child.kind == K.PARM_DECL:
                        param = data[child.extent.start.offset:child.extent.end.offset].decode()
                        defaults.append(normalize(param.partition("=")[2]))
                    if child.kind in (K.COMPOUND_STMT, K.CXX_TRY_STMT):
                        cut = child.extent.start.offset
                        body = hashlib.sha256(data[cut:end]).hexdigest()
                        end = cut
                        break
            sig = data[start:end].decode().strip()
            if kind in ("record", "enum"):
                sig = sig.partition("{")[0]
            if kind != "manual" and (not sig or name.startswith("(anonymous") or not cur.extent.start.file or cur.extent.start.file.name != loc.file.name):
                manual.append([h, loc.line, full, "review extent or anonymous scope"])
            records.append(dict(header=h, line=loc.line, name=full, kind=kind,
                                signature=normalize(sig), type=stable(cur.type.spelling),
                                defaults=defaults, access=cur.access_specifier.name, body=body,
                                condition=guards.get((h, loc.line), "")))
            if kind in ("record", "enum"):
                walk(cur, scope + ([name] if cur.spelling else []))

    walk(unit.cursor, [])
    if not records:
        raise ValueError("Missing header declarations; inspect the AST")
    meta.update(seconds=round(time.monotonic()-start, 3), count=len(records), manual=manual)
    return records


def normalize(text):
    tokens = re.findall(r'''"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|//[^\n]*|/\*.*?\*/|\w+|::|&&|\|\||==|!=|<=|>=|->|\S''', text, re.S)
    return " ".join(t for t in tokens if not t.startswith(("//", "/*")))


def setup():
    sys.path.insert(0, str(TOOLS))
    from clang import cindex as c
    clang = Path(os.environ["LLVM_BIN"]).resolve()
    c.Config.set_library_file(str(clang / "libclang.dll"))
    return clang, os.add_dll_directory(str(clang))


def group(rows, fields):
    index = defaultdict(list)
    for row in rows:
        index[tuple(row[k] for k in fields)].append(row)
    return index


def facets(a, b):
    changes = []
    if a["header"] != b["header"]:
        changes.append("moved")
    if a["condition"] != b["condition"]:
        changes.append("availability")
    if a["body"] != b["body"]:
        changes.append("implementation")
    if a["access"] != b["access"]:
        changes.append("access")
    if a["type"] != b["type"]:
        changes.append("type")
    x, y = a["signature"], b["signature"]
    if x != y:
        kind = a["kind"]
        changes.append({"macro": "macro", "value": "constant", "alias": "alias",
                        "typedef": "alias"}.get(kind, "signature"))
        if kind == "var" and ("=" in x+y or "constexpr" in x+y):
            changes.append("constant")
        if kind == "func" and a["defaults"] != b["defaults"]:
            changes.append("default")
        qualifiers = r"\b(?:const|volatile|noexcept|constexpr|static|virtual|override|final|explicit)\b|&&?"
        if re.findall(qualifiers, x) != re.findall(qualifiers, y):
            changes.append("qualifier")
    return changes


def compare(left, right):
    changes = []
    groups = [group(rows, ("name", "kind")) for rows in (left, right)]
    for key in sorted(groups[0].keys() | groups[1].keys()):
        before, after = (g[key][:] for g in groups)

        def emit(tags, old, new):
            if tags:
                changes.append(dict(name=key[0], kind=key[1], changes=tags, before=old, after=new))

        # Cancel exact multiset matches first. Never pair overloads by position.
        identity = ("signature", "type", "condition", "access")
        for fields in (identity + ("header", "body"), identity + ("header",),
                       identity, ("signature", "type"), ("type", "condition")):
            l, r = group(before, fields), group(after, fields)
            for k in sorted(l.keys() & r.keys()):
                if fields != identity + ("header", "body") and (len(l[k]) != 1 or len(r[k]) != 1):
                    continue
                for a, b in zip(l[k], r[k]):
                    emit(facets(a, b), [a], [b])
                    before.remove(a)
                    after.remove(b)
        if len(before) == len(after) == 1:
            emit(facets(before[0], after[0]), before, after)
        elif before and after:
            emit(["ambiguous"], before, after)
        elif before or after:
            tag = "added" if after else "removed"
            if key[1] == "func" and all(g[key] for g in groups):
                tag = "overload-" + tag
            emit([tag], before, after)
    return changes


def mappings():
    def read(name):
        with (ROOT / "coverage" / (name + ".csv")).open(encoding="utf-8-sig", newline="") as f:
            return list(csv.DictReader(f))

    scope = {r["Header"]: r["Section"] for r in read("scope")}
    inventory = group(read("inventory"), ("Name",))
    api = read("api")
    families = {}
    for (name,), rows in inventory.items():
        anchors = {(r["Header"], r["Line"]) for r in rows}
        families[name] = dict(
            decisions=[{k: r[k] for k in ("Header", "Line", "Signature", "Decision", "Target")} for r in rows],
            sections=sorted({scope[h] for h, _ in anchors if h in scope} |
                            {s for r in rows for s in r["Sections"].split("|") if s}),
            related=[dict(section=r["Section"], test=r["Test"], listing=r["Listing"])
                     for r in api if r["Symbol"] == name or r["Symbol"].startswith(name + "(")])
    return scope, families


def analyze(repo, sha, dest, clang, result):
    hashes = snapshot(repo, sha, dest)
    headers = sorted(f[len("include/co/"):] for f in hashes if f.startswith("include/co/") and f.endswith(".h"))
    unsupported = [f for f in hashes if f.startswith("include/co/") and not f.endswith(".h")]
    if unsupported:
        raise ValueError(f"Review public include scope: {unsupported}")
    if not headers:
        raise ValueError(f"No public headers for {sha}")
    rows = {}
    for profile in PROFILES:
        print(sha[:7], profile, flush=True)
        base = dest / profile
        shutil.copytree(dest / "include", base / "include")
        meta = result[profile] = {}
        guards = native(base, profile, headers, meta)
        rows[profile] = declarations(base, profile, headers, meta, clang, guards)
        (base / "declarations.json").write_text(json.dumps(rows[profile], indent=2))
    return hashes, rows


def review(repo, old, new, work, report):
    clang, handle = setup()
    from importlib.metadata import version
    report["bindings"] = version("clang")
    report["clang"] = run([str(clang / "clang++.exe"), "--version"], work).decode().splitlines()[0]
    a, left = analyze(repo, old, work / "before", clang, report["before"])
    b, right = analyze(repo, new, work / "after", clang, report["after"])
    scope, families = mappings()
    files = sorted(n for n in a.keys() | b.keys() if a.get(n) != b.get(n))
    report["files"] = {n: ("added" if n not in a else "removed" if n not in b else "modified")
                       for n in files}
    report["implementationReview"] = [f for f in files if f.startswith("src/")]
    report["generatorReview"] = [f for f in files if f.startswith("gen/")]
    if report["generatorReview"]:
        report["generatorContracts"] = {n: v for n, v in families.items() if "net-schema" in v["sections"] and any(d["Header"] == "gen" for d in v["decisions"])}
    report["headerSections"] = {f: scope.get(f[11:]) for f in files if f.startswith("include/co/")}
    affected = set()
    for profile in PROFILES:
        changes = compare(left[profile], right[profile])
        affected.update(row["name"] for row in changes)
        report["changes"][profile] = changes
    report["registryCandidates"] = {name: families.get(name) for name in sorted(affected)}
    report["reviewHeaders"] = sorted(set(report["headerSections"]) - {
        "include/co/" + d["header"] for rows in report["changes"].values()
        for row in rows for d in row["before"] + row["after"]})
    report["status"] = "passed"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("old")
    parser.add_argument("new")
    parser.add_argument("work", type=Path)
    parser.add_argument("--repo", type=Path, default=ROOT.parent / "coost")
    args = parser.parse_args()
    work = args.work.resolve()
    work.mkdir(parents=True)
    os.environ["TEMP"] = os.environ["TMP"] = str(work)
    report = dict(status="incomplete", old=args.old, new=args.new, before={}, after={}, changes={})
    try:
        review(args.repo.resolve(), args.old, args.new, work, report)
    except Exception as error:
        report["error"] = str(error)
        raise
    finally:
        (work / "report.json").write_text(json.dumps(report, indent=2))
        summary = [f"{args.old} -> {args.new}: {report['status']}"]
        if "error" in report:
            summary.append(report["error"])
        for path, state in report.get("files", {}).items():
            summary.append(f"{state}: {path}")
        for p, rows in report["changes"].items():
            a, b = report["before"][p], report["after"][p]
            summary.append(f"{p}: {len(rows)} changes, {a['count']} -> {b['count']} candidates, "
                           f"{len(a['manual'])} -> {len(b['manual'])} manual review locations")
            for row in rows:
                locations = [f"{d['header']}:{d['line']}" for d in row["before"] + row["after"]]
                summary.append(f"  {row['name']} {','.join(row['changes'])} {' '.join(locations)}")
        for name, impact in report.get("registryCandidates", {}).items():
            if impact:
                sections = sorted(set(impact["sections"]) | {r["section"] for r in impact["related"]})
                summary.append(f"Review {name}: {', '.join(sections)}, {len(impact['related'])} index rows")
            else:
                summary.append(f"Review {name}: no registry family")
        text = "\n".join(summary) + "\n"
        (work / "summary.txt").write_text(text, encoding="utf8")
        print(text)


if __name__ == "__main__":
    main()
