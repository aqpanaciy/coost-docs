# SPDX-License-Identifier: MIT
"""Offline integration checks against the pinned book release."""

import json
import re
import tempfile
import unittest
from pathlib import Path

from agent_generate import ROOT, digest, encode, escape, fence, generate, load, validate

WORK = ROOT.parent / "coost-project"
ARCHIVE = WORK / "releases/1.2.0/coost-docs-1.2.0.zip"
SHA = "551f8763cf56823d7b96340538e3be1ee6abcdcb9d28e4910a62027dd5d18220"
META = ROOT / "agent/metadata/prototype.json"


def bundle(path):
    return {f.relative_to(path).as_posix(): f.read_bytes() for f in path.rglob("*") if f.is_file()}


class Prototype(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        temp = tempfile.TemporaryDirectory(dir=WORK / "build")
        cls.addClassCleanup(temp.cleanup)
        cls.root = Path(temp.name)
        cls.files = cls.build("first")
        cls.records = [json.loads(line) for line in cls.files["records.jsonl"].splitlines()]

    @classmethod
    def build(cls, name, metadata=META, compiler="mingw", sha=SHA):
        dest = cls.root / name
        generate(ROOT.parent / "coost", ARCHIVE, sha, compiler, metadata, dest)
        return bundle(dest)

    def test_repeat(self):
        self.assertEqual(self.files, self.build("second"))
        for path, data in self.files.items():
            self.assertNotIn("\r", data.decode("utf-8"), path)
            self.assertNotIn(str(ROOT).encode(), data)

    def test_links_and_hashes(self):
        validate(self.records)
        hashes = {x["path"]: x["sha256"] for x in self.records[0]["files"]}
        self.assertEqual(hashes, {p: digest(b) for p, b in self.files.items() if p != "records.jsonl"})
        for path, data in self.files.items():
            if path.endswith(".md"):
                for target in re.findall(rb"\]\(([^)]+)\)", data):
                    if target.startswith(b"#"):
                        self.assertEqual(data.count(b'<a id="' + target[1:] + b'"></a>'), 1)
                    else:
                        self.assertIn(target.decode(), self.files)
        self.assertIn(b"unknown", self.files["shared-owner.md"])
        self.assertEqual(self.files["binary-append.md"].count(b"### co::string::append"), 3)
        self.assertIn(b"'\\0'", self.files["binary-append.md"])

    def test_detailed_cards(self):
        cards = {r["declaration"]: r for r in self.records if r["type"] == "card"}
        checks = {c["id"]: c for r in self.records if r["type"] == "scenario" for c in r["checks"]}
        for header in ("co/string.h", "co/json.h"):
            decls = [d for d in self.records if d["type"] == "declaration" and d["source"]["header"] == header]
            self.assertGreaterEqual(len(decls), 10)
            for d in decls:
                card = cards[d["id"]]
                self.assertTrue(card["related"] and card["examples"])
                self.assertEqual({c["property"] for c in card["claims"]},
                                 {"purpose", "selection", "parameters", "preconditions", "result", "errors"})
                page = self.files[d["scenarios"][0].split(":")[1]+".md"].decode()
                self.assertIn(d["signature"], page)
                observation, = [c for c in card["claims"] if c["nature"] == "observation"]
                self.assertIn(escape(observation["statement"]), page)
                self.assertTrue(observation["checks"])
                for cid in observation["checks"]:
                    self.assertEqual(checks[cid]["declaration"], d["id"])
                    self.assertIn(escape(checks[cid]["test"]), page)
                    self.assertEqual(checks[cid]["result"], "pass")

    def test_missing_overload(self):
        data = load(META)
        data[0]["cards"].pop()
        path = self.root / "missing.json"
        path.write_bytes(encode(data))
        with self.assertRaisesRegex(ValueError, "binary-append.*missing"):
            self.build("missing", path)

    def test_missing_selection_rule(self):
        data = load(META)
        del data[0]["cards"][1]["selection"]
        path = self.root / "incomplete.json"
        path.write_bytes(encode(data))
        with self.assertRaisesRegex(ValueError, "append-text.*selection"):
            self.build("incomplete", path)

    def test_evidence(self):
        other = self.build("other", compiler="msvc")
        rows = [json.loads(line) for line in other["records.jsonl"].splitlines()]
        self.assertEqual([x["id"] for x in self.records[1:]], [x["id"] for x in rows[1:]])
        for row in rows:
            if row["type"] == "scenario":
                self.assertTrue(all(c["build"] == "build:msvc-release" for c in row["checks"]))

    def test_fact_propagation(self):
        data = load(META)
        text = "Read [bytes] <n> — проверка"
        data[0]["steps"][0] = text
        meta = self.root / "change.json"
        meta.write_bytes(encode(data))
        changed = self.build("changed", meta)
        self.assertIn(escape(text).encode(), changed["binary-append.md"])
        self.assertIn(text.encode(), changed["records.jsonl"])
        self.assertEqual({k for k in changed if self.files[k] != changed[k]}, {"binary-append.md", "records.jsonl"})

    def test_bad_evidence(self):
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            self.build("bad", sha="0"*64)
        self.assertFalse((self.root / "bad").exists())

    def test_ambiguous_region(self):
        data = load(META)
        del data[0]["tags"]
        path = self.root / "ambiguous.json"
        path.write_bytes(encode(data))
        with self.assertRaisesRegex(ValueError, "binary-append.*ambiguous.*append.cc"):
            self.build("bad-tag", path)
        self.assertFalse((self.root / "bad-tag").exists())

    def test_unrelated_id(self):
        data = load(META)
        data[0]["declaration"] = data[1]["declaration"]
        path = self.root / "unrelated.json"
        path.write_bytes(encode(data))
        with self.assertRaisesRegex(ValueError, "binary-append.*declaration"):
            self.build("bad-id", path)

    def test_literal_fence(self):
        self.assertEqual(fence("~~~\n", "cpp"), "~~~~cpp\n~~~\n~~~~")


if __name__ == "__main__":
    unittest.main()
