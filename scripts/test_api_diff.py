# SPDX-License-Identifier: MIT
"""End-to-end API comparison checks; only the disposable fixture gets commits."""
import json
from pathlib import Path
import subprocess
import sys

from api_diff import ROOT, PROFILES, run

BASE = """#pragma once
namespace sample {
inline int body(int x) { return x; }
void f(int);
void f(float);
void g(int);
void g(float);
void drop(int); void drop(double);
void gone();
void Case();
void defaulted(int x = 1);
int typed(int);
struct S { int get(); };
template<class T> T identity(T);
using Size = int;
enum class Color { red = 1 };
constexpr int limit = 1;
#define SAMPLE_LIMIT 1
#if __cplusplus >= 201703L
void modern();
#else
void legacy();
#endif
}
"""
NEXT = """#pragma once

namespace sample {
inline int body(int x) { return x + 1; }
void f(int);
void f(double);
void f(float);
void g(char);
void g(short);
void drop(int);
void added();
void CASE();
void defaulted(int x = 2);
long typed(double);
struct S { int get() const; };
template<class T> T identity(T);
using Size = long;
enum class Color { red = 2 };
constexpr int limit = 2;
#define SAMPLE_LIMIT 2
#if __cplusplus >= 202002L
void modern();
#else
void legacy();
#endif
}
"""


def require(value, message):
    if not value:
        raise AssertionError(message)


def main(work):
    work.mkdir(parents=True)
    repo = work / "fixture"
    repo.mkdir()

    def git(*args):
        return run(["git", "-c", "user.name=API fixture", "-c", "user.email=fixture@example.invalid",
                    "-c", "commit.gpgSign=false", "-c", "core.hooksPath=NUL", *args], repo).decode().strip()

    def check(label, old, new, success=True, source=repo):
        folder = work / label
        p = subprocess.run([sys.executable, "-B", str(ROOT / "scripts/api_diff.py"),
                            old, new, str(folder), "--repo", str(source)],
                           capture_output=True, timeout=300)
        report = json.loads((folder / "report.json").read_text())
        require((p.returncode == 0) == success and
                report["status"] == ("passed" if success else "incomplete"),
                f"{label}: {p.stderr.decode(errors='replace')}")
        print(label, report["status"], flush=True)
        return report

    git("init", "-q")
    headers = repo / "include/co"
    headers.mkdir(parents=True)
    (headers / "api.h").write_text(BASE)
    (headers / "old.h").write_text("namespace sample { void moved(); }\n")
    git("add", ".")
    git("commit", "-qm", "Initial fixture")
    old = git("rev-parse", "HEAD")
    (headers / "api.h").write_text(NEXT)
    (headers / "old.h").rename(headers / "new.h")
    (headers / "new.h").write_text("namespace sample { void moved(); }\n")
    (repo / "gen").mkdir()
    (repo / "gen/gen.cc").write_text("// generator change\n")
    git("add", ".")
    git("commit", "-qm", "Change fixture")
    new = git("rev-parse", "HEAD")
    report = check("controlled", old, new)
    require(report["files"]["include/co/old.h"] == "removed" and
            report["files"]["include/co/new.h"] == "added" and report["generatorReview"], "file changes")
    for p in PROFILES:
        rows = report["changes"][p]
        changes = {x["name"].removeprefix("sample::"): x["changes"] for x in rows}
        expected = dict(body="implementation", f="overload-added", drop="overload-removed",
                        g="ambiguous", gone="removed", added="added", Case="removed", CASE="added",
                        defaulted="default", typed="type", Size="alias", limit="constant",
                        SAMPLE_LIMIT="macro", moved="moved")
        expected["Color::red"] = "constant"
        expected["S::get"] = "qualifier"
        if p == "mingw":
            expected.update(modern="removed", legacy="added")
        else:
            expected.update(legacy="availability")
        require(set(changes) == set(expected) and len(rows) == len(expected), str(changes))
        for name, tag in expected.items():
            require(tag in changes[name], f"{p}: {name} {changes[name]}")
        g = next(x for x in rows if x["name"] == "sample::g")
        require(len(g["before"]) == len(g["after"]) == 2, "lost ambiguous overloads")

    (headers / "api.h").write_text("struct Broken {\n")
    git("add", ".")
    git("commit", "-qm", "Malformed fixture")
    check("syntax", old, git("rev-parse", "HEAD"), False)
    (headers / "api.h").write_text("#ifdef _MSC_VER\nstruct Broken {\n#endif\n")
    git("add", ".")
    git("commit", "-qm", "Malformed MSVC branch")
    partial = check("partial", old, git("rev-parse", "HEAD"), False)
    require(partial["after"]["mingw"]["count"] and "cl failed" in partial["error"], "partial result")
    check("missing", "0" * 40, new, False)
    lib = ROOT.parent / "coost"
    pin = (ROOT / "scripts/coost.rev").read_text().strip()
    same = check("same", pin, pin, source=lib)
    history = check("history", "c64b156ef56ed67b67099875c90bfe930849b7b9",
                    "dd7760f52268083d7bc876d22e754902f8e3460f", source=lib)
    for p in PROFILES:
        require(not same["changes"][p] and not same["files"], "identical revisions")
        rows = history["changes"][p]
        require(sorted(r["name"] for r in rows) == ["co::string::find", "co::string::ifind"] +
                ["json::any::operator=="] * 3 and all(r["changes"] == ["implementation"] for r in rows),
                f"{p}: historical changes")
    require(history["implementationReview"] == ["src/json.cc", "src/string.cc"], "implementation review")
    print("API comparison checks passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
