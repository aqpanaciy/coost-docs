# SPDX-License-Identifier: MIT
"""Bind eight independent job artifacts to one run and compare their results."""
import argparse
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import tempfile

from compare_linux import check, compare, inspect, read

WINDOWS = ("mingw", "msvc")
TOOLS = (*WINDOWS, "gcc", "clang")
MODES = ("release", "debug")


def write(path, data):
    path.write_text(json.dumps(data, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def command(*args):
    return subprocess.check_output(args, encoding="utf-8", errors="replace").splitlines()[0]


def identity():
    docs = command("git", "rev-parse", "HEAD")
    check(docs == os.environ["GITHUB_SHA"], "unexpected checkout")
    return dict(docs=docs, coost=Path("scripts/coost.rev").read_text().strip(),
                run=os.environ["GITHUB_RUN_ID"])


def system(tool):
    return "windows" if tool in WINDOWS else "linux"


def record(root, tool, mode, expected):
    check(platform.system().lower() == system(tool), "wrong OS")
    check(command("git", "-C", "../coost", "rev-parse", "HEAD") == expected["coost"], "wrong coost")
    root.mkdir(exist_ok=True, parents=True)
    xmake = re.sub(r"\x1b\[[0-9;]*m", "", command("xmake", "--version"))
    write(root / "ci.json", dict(**expected, tool=tool, mode=mode, os=system(tool),
                                 attempt=os.getenv("GITHUB_RUN_ATTEMPT", "1"),
                                 platform=platform.platform(), python=platform.python_version(),
                                 pwsh=command("pwsh", "--version"), xmake=xmake))


def artifact(tool, mode, docs):
    return f"matrix-{system(tool)}-{tool}-{mode}-{docs}"


def collect(root, expected):
    names = {artifact(t, m, expected["docs"]): f"{t}/{m}"
             for t in TOOLS for m in MODES}
    check(set(names) == {p.name for p in root.glob("matrix-*")}, "incomplete or unexpected matrix")
    runs = {}
    for name, key in names.items():
        path = root / name
        tool, mode = key.split("/")
        stamp = read(path / "ci.json")
        for field, value in dict(**expected, tool=tool, mode=mode, os=system(tool)).items():
            check(stamp[field] == value, f"{key}: wrong {field}")
        check(all(stamp[k] for k in ("attempt", "platform", "python", "pwsh", "xmake")), key)
        report = path / "reports"
        debug = tool in WINDOWS and mode == "debug"
        build = read(report / ("diagnostics.json" if debug else "build.json"))
        if not debug:
            check(build["modified"] is False, f"{key}: modified checkout")
        for field in ("docs", "coost"):
            check(build[field] == expected[field], f"{key}: unexpected {field} revision")
        runs[key] = stamp
    return runs


def verify(root, expected):
    runs = collect(root, expected)

    def reports(key):
        tool, mode = key.split("/")
        return root / artifact(tool, mode, expected["docs"]) / "reports"

    result = compare(reports, [reports(f"{t}/release") for t in WINDOWS])
    for tool in WINDOWS:
        release = reports(f"{tool}/release")
        debug = reports(f"{tool}/debug")
        info = read(debug / "diagnostics.json")
        baseline = result["builds"].pop(tool)
        check("-release " in baseline["compiler"], f"{tool}: expected Release")
        check(info["status"] == "passed" and info["toolchain"] == tool and info["mode"] == "debug"
              and info["library"] == "pinned" and
              info["build-info"] == baseline["compiler"].replace("-release ", "-debug "),
              f"{tool}: wrong diagnostic build")
        subprocess.run(["pwsh", "-NoProfile", "-File", "scripts/compare-modes.ps1",
                        "-Release", release.parent, "-DebugRoot", debug.parent], check=True)
        result["builds"][f"{tool}/release"] = baseline
        modes = read(debug / "modes.json")
        summary = read(debug / "summary.json")
        result["builds"][f"{tool}/debug"] = dict(
            compiler=info["build-info"], tests=summary["cases"], counts=modes["tests"],
            assertions=modes["assertions"], listings=baseline["listings"],
            listing_runs=modes["listings"], generator=modes["generator"])
    result["run"] = expected["run"]
    result["jobs"] = runs
    return result


def controls(root, expected):
    # Mutate only copies of metadata and one summary, never the downloaded evidence.
    def reject(action, error, message):
        try:
            action()
        except error as exc:
            if message in str(exc):
                return
            raise
        raise ValueError(f"control accepted: {message}")

    with tempfile.TemporaryDirectory() as directory:
        trial = Path(directory)
        reject(lambda: collect(trial, expected), ValueError, "incomplete")
        for source in root.glob("matrix-*"):
            target = trial / source.name
            (target / "reports").mkdir(parents=True)
            for filename in ("ci.json", "reports/build.json", "reports/diagnostics.json"):
                if (source / filename).exists():
                    write(target / filename, read(source / filename))
        collect(trial, expected)
        sample = next(root.glob("matrix-linux-gcc-release-*"))
        report = trial / sample.name / "reports"
        reject(lambda: inspect(report, False), FileNotFoundError, "summary.json")
        summary = read(sample / "reports/summary.json")
        case = summary["results"][0]
        case["Status"] = "skip"
        write(report / "summary.json", summary)
        reject(lambda: inspect(report, False), ValueError, case["Name"])
        build = read(report / "build.json")
        build["coost"] = "invalid"
        write(report / "build.json", build)
        reject(lambda: collect(trial, expected), ValueError, "unexpected coost revision")
    return ["incomplete matrix", "missing report", "unexpected skip", "wrong revision"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    worker = commands.add_parser("record")
    worker.add_argument("root", type=Path)
    worker.add_argument("tool", choices=TOOLS)
    worker.add_argument("mode", choices=MODES)
    commands.add_parser("check").add_argument("root", type=Path)
    args = parser.parse_args()
    expected = identity()
    if args.command == "record":
        record(args.root, args.tool, args.mode, expected)
        return
    output = Path("comparison.json")
    write(output, dict(**expected, status="failed"))
    try:
        result = verify(args.root, expected)
        result["controls"] = controls(args.root, expected)
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        write(output, dict(**expected, status="failed", error=str(error)))
        raise
    write(output, dict(**result, status="passed"))
    print(f"Compared {len(result['builds'])} builds, rejected {len(result['controls'])} controls")


if __name__ == "__main__":
    main()
