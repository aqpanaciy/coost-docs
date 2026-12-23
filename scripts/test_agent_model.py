# SPDX-License-Identifier: MIT
"""Offline model checks using the reference fixtures and the inventory."""

import csv
import json
import unittest
from copy import deepcopy

from agent_model import ROOT, TYPES, declaration_id, index, runtime_passes, validate, validator


def fixture(name):
    return json.loads((ROOT / "agent" / "fixtures" / f"{name}.json").read_text(encoding="utf-8"))


class Identity(unittest.TestCase):
    def test_inventory(self):
        seen = {}
        with (ROOT / "coverage" / "inventory.csv").open(encoding="utf-8-sig", newline="") as stream:
            for row in csv.DictReader(stream):
                if row["Decision"] == "exclude":
                    continue
                did = declaration_id(row["Kind"], row["Name"], row["Signature"], row["Target"])
                self.assertNotIn(did, seen, (seen.get(did), row["Name"]))
                seen[did] = row["Name"]
        self.assertGreaterEqual(len(seen), 1145)

    def test_guide_routes(self):
        manifest = fixture("valid")[0]
        records = [manifest]
        with (ROOT / "coverage" / "guide.csv").open(encoding="utf-8-sig", newline="") as stream:
            routes = list(csv.DictReader(stream))
        with (ROOT / "coverage" / "inventory.csv").open(encoding="utf-8-sig", newline="") as stream:
            for row in csv.DictReader(stream):
                if not row["Stage"]:
                    continue
                header = row["Header"]
                lines = [int(n) for n in row["Line"].split("|")]
                sections = [r["Section"] for r in routes if r["Header"] == header
                            and int(r["First"]) <= lines[0] <= int(r["Last"])]
                self.assertEqual(len(sections), 1, row["Name"])
                # Exercise the snapshot shape. Resolving transfers belongs to the source reader.
                prefix = "gen/" if header == "gen" else "include/co/"
                source = dict(header=header, path=prefix + row["Source"], lines=lines,
                              coost=manifest["coost"])
                did = declaration_id(row["Kind"], row["Name"], row["Signature"], row["Target"])
                records.append(dict(version=1, type="declaration", id=did, kind=row["Kind"],
                                    name=row["Name"], signature=row["Signature"], condition=row["Target"],
                                    source=source, sections=sections, completeness="index",
                                    examples=[], scenarios=[]))
        validate(records)

    def test_move(self):
        records = fixture("valid")
        records[1]["source"].update(lines=[500, 530], path="include/co/detail/bytes.h")
        records[1]["signature"] = "string & append( const void *s, size_t n ) noexcept"
        validate(records)

    def test_signature_change(self):
        records = fixture("valid")
        records[1]["signature"] = records[2]["signature"]
        with self.assertRaisesRegex(ValueError, "identity mismatch"):
            validate(records)

    def test_overloads(self):
        base = "template<class T> void f(T&) const &"
        variants = [base, base.replace("T&", "T&&"), base.replace("const ", ""),
                    base + "&", base.replace("class T", "class T, class U"), base + " noexcept"]
        self.assertEqual(len({declaration_id("func", "n::f", sig, "both") for sig in variants}), len(variants))

    def test_names_kinds_and_conditions(self):
        keys = [("func", "a::f", "void f()", "both"), ("func", "b::f", "void f()", "both"),
                ("alias", "a::Size", "using Size = int", "both"),
                ("typedef", "a::Size", "using Size = int", "both"),
                ("macro", "F", "F(x)", "mingw"), ("macro", "F", "F(x)", "msvc"),
                ("macro", "F", "F(x, ...)", "msvc")]
        self.assertEqual(len(set(declaration_id(*k) for k in keys)), len(keys))


class Model(unittest.TestCase):
    def setUp(self):
        self.rows = fixture("valid")
        self.manifest, self.decl, self.other, self.card, self.example, self.scenario, self.recipe = self.rows
        self.check = self.scenario["checks"][0]

    def test_positive(self):
        validate(self.rows)
        validate(self.rows[::-1])
        self.assertEqual({x["type"] for x in self.rows}, set(TYPES))

    def test_negative_fixtures(self):
        invalid = fixture("invalid")
        self.assertCountEqual([row["type"] for row in invalid], TYPES)
        for row in invalid:
            with self.subTest(kind=row["type"]):
                self.assertEqual(len(list(validator(row["type"]).iter_errors(row))), 1)

    def test_versions(self):
        for row in self.rows:
            with self.subTest(kind=row["type"]):
                row["version"] = 2
                with self.assertRaisesRegex(ValueError, "unsupported"):
                    validate(self.rows)
                row["version"] = 1

    def test_broken_links(self):
        for obj, field, value, reason in [
            (self.decl["source"], "coost", "0" * 40, "source mismatch"),
            (self.manifest["builds"][0], "docs", "1" * 40, "revision mismatch"),
            (self.manifest["builds"][0], "platform", "linux-x64", "incompatible compiler"),
            (self.example, "declarations", [self.decl["id"]], "inconsistent declarations"),
            (self.recipe, "scenarios", ["scenario:missing"], "unrelated scenarios"),
            (self.check, "declaration", self.other["id"], "incompatible role"),
            (self.check, "report", "missing.json", "unknown evidence"),
            (self.card["claims"][2], "statement", "always safe", "false guarantee"),
            (self.card["claims"][0], "checks", ["check:other"], "unrelated check"),
        ]:
            with self.subTest(reason=reason):
                previous = obj[field]
                obj[field] = value
                with self.assertRaisesRegex(ValueError, reason):
                    validate(self.rows)
                obj[field] = previous

    def test_duplicate(self):
        with self.assertRaisesRegex(ValueError, "duplicate id"):
            validate(self.rows + [deepcopy(self.decl)])

    def test_context_is_not_direct(self):
        context = dict(self.check, id="check:context", method="indirect", declaration=self.other["id"])
        self.scenario["checks"].append(context)
        validate(self.rows)
        self.card["claims"][1]["checks"] = [context["id"]]
        with self.assertRaisesRegex(ValueError, "unrelated check"):
            validate(self.rows)

    def test_unverified_observation(self):
        for state in ("skip", "fail", "not-run", "not-applicable", "timeout", "error", "xfail", "xpass"):
            self.check["result"] = state
            with self.subTest(state=state), self.assertRaisesRegex(ValueError, "runtime pass"):
                validate(self.rows)
        self.check.update(result="pass", method="compile")
        with self.assertRaisesRegex(ValueError, "runtime pass"):
            validate(self.rows)
        self.card["claims"][1]["nature"] = "implementation"
        validate(self.rows)

    def test_build_scope(self):
        build = dict(self.manifest["builds"][0], id="build:linux-debug", platform="linux-x64",
                     compiler="gcc", compiler_version="15.2.0", mode="debug")
        self.manifest["builds"].append(build)
        skipped = dict(self.check, id="check:linux", result="skip", build=build["id"])
        self.scenario["checks"].append(skipped)
        claim = self.card["claims"][1]
        claim["checks"].append(skipped["id"])
        with self.assertRaisesRegex(ValueError, "report build mismatch"):
            validate(self.rows)
        skipped["report"] = "reports/linux/summary.json"
        self.manifest["files"].append(dict(path=skipped["report"], build=build["id"], sha256="0" * 64))
        validate(self.rows)
        self.assertEqual(runtime_passes(claim, index(self.scenario["checks"])), [self.check])

    def test_conflict(self):
        self.scenario["checks"].append(dict(self.check, id="check:repeat", result="fail"))
        with self.assertRaisesRegex(ValueError, "conflicting results"):
            validate(self.rows)


if __name__ == "__main__":
    unittest.main()
