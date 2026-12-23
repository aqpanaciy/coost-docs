# SPDX-License-Identifier: MIT
"""Project the shared catalog onto Linux and check the three stderr transports."""
import csv
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

# Keep the original test identities available for cross-platform comparisons.
ALIASES = {
    "[characterization][files] sizes and modification ticks match Windows in dd7760f":
        "[characterization][files] sizes and modification seconds match stat in da8f57a",
    "[characterization][files] missing file preserves the Windows error code":
        "[characterization][files] missing file preserves ENOENT",
    "[contract][system] processor count and page bytes match Windows":
        "[contract][system] processor count and page bytes match sysconf",
    "[contract][system] process identity and paths agree with Windows":
        "[contract][system] process identity and paths agree with Linux",
    "[characterization][json] maximum uint64 uses signed storage on Windows":
        "[characterization][json] maximum uint64 uses signed storage on Linux",
}
CONSTRUCTORS = "[contract][sockets] IOCP event constructors support connect and datagram buffers"
PENDING = "[characterization][sockets] IOCP deletion calls leave a pending TCP read intact in da8f57a"
WINDOWS = {
    CONSTRUCTORS: "sock.h:85,88 require the Windows overlapped connect and buffer constructors",
    PENDING: "IOCP pending operations are distinct from epoll readiness registrations",
}
PERMISSION = "[contract][files] mode bits deny and restore file reads"
EVENTS = {
    "[characterization][sockets] epoll wakes the registered reader in da8f57a": "68",
    "[characterization][sockets] epoll directional deletion leaves the byte queued in da8f57a": "71",
    "[characterization][sockets] epoll descriptor deletion leaves the byte queued in da8f57a": "74",
    "[characterization][sockets] epoll wakes a writable stream in da8f57a": "68",
}
LINUX = {PERMISSION: "Linux chmod and EACCES", **{k: "Linux epoll, co.h:" + v for k, v in EVENTS.items()}}


def rows(path):
    with Path(path).open(encoding="utf-8-sig", newline="") as src:
        return list(csv.DictReader(src))


def save(path, data):
    with path.open("w", encoding="utf-8", newline="") as dst:
        writer = csv.DictWriter(dst, fieldnames=data[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(data)


def project(reports, compiler):
    api = []
    for row in rows("coverage/api.csv"):
        row["Platform"] = f"linux-{compiler}-x86_64"
        key = row["Test"]
        if key == CONSTRUCTORS:
            continue
        if key == PENDING:
            for test, line in EVENTS.items():
                if (line == "68") == (row["Symbol"] == "co::add_io_event"):
                    api.append(dict(row, Test=test, Basis=LINUX[test]))
            continue
        if key == "[characterization][files] missing file preserves the Windows error code" and row["Symbol"] == "fs::file::open":
            api.append(dict(row, Test=PERMISSION, Evidence="contract", Basis=LINUX[PERMISSION]))
        row["Test"] = ALIASES.get(key, key)
        if key in ALIASES or any(term in row["Basis"] for term in
                                 ("Windows", "Winsock", "USERPROFILE", "ERROR_", "FILETIME", "GetSystemInfo")):
            row["Basis"] = "Linux da8f57a: " + row["Test"].split("] ", 1)[1]
        api.append(row)
    save(reports / "linux-api.csv", api)
    links = rows("coverage/overloads.csv")
    for link in links:
        link["Test"] = ALIASES.get(link["Test"], link["Test"])
    save(reports / "linux-overloads.csv", links)
    (reports / "platform.json").write_text(json.dumps(
        dict(windows_only=WINDOWS, linux_only=LINUX, equivalents=ALIASES), indent=2) + "\n")


def check_color(build):
    import pty
    import tty

    exe = build / "bin/bright_example"
    plain = b"RGYBMC\n" * 2
    line = "".join(f"\033[1m\033[9{i}m{letter}\033[0m" for i, letter in enumerate("RGYBMC", 1))
    colored = (line + "\n").encode() * 2
    observations = {}
    for kind in ("file", "pipe", "pty"):
        with tempfile.TemporaryDirectory() as work:
            master, slave = pty.openpty()
            try:
                tty.setraw(slave)
                with tempfile.TemporaryFile() as output:
                    target = {"file": output, "pipe": subprocess.PIPE, "pty": slave}[kind]
                    env = dict(os.environ, TEMP=work, TMP=work, TMPDIR=work, TERM="xterm")
                    proc = subprocess.run([exe], cwd=work, env=env, stdout=subprocess.PIPE,
                                          stderr=target, timeout=10, check=True)
                    if kind == "file":
                        output.seek(0)
                        actual = output.read()
                    elif kind == "pipe":
                        actual = proc.stderr
                    else:
                        os.set_blocking(master, False)
                        actual = os.read(master, 4096)
                    if proc.stdout or actual != (colored if kind == "pty" else plain):
                        raise ValueError(f"{kind}: unexpected terminal output {actual!r}")
                    observations[kind] = actual.decode()
            finally:
                os.close(master)
                os.close(slave)
    (build / "reports/terminal.json").write_text(json.dumps(observations, indent=2) + "\n")


if __name__ == "__main__":
    root = Path(sys.argv[1])
    project(root / "reports", sys.argv[2])
    check_color(root)
