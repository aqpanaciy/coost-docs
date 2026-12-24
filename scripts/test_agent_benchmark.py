# SPDX-License-Identifier: MIT
"""Synthetic trials only. The evaluation bank stays outside the checkout."""

import json
import unittest

from agent_benchmark import audit, grade_reference, score


class PairedTrial(unittest.TestCase):
    def setUp(self):
        self.plan = dict(modes=["A", "B"], repeats=1, protocol_sha256="a" * 64,
                         tasks=[dict(id="sample", kind="code", topic="strings", query_sha256="b" * 64)])
        self.rows = [dict(id="sample", mode=m, query_sha256="b" * 64, protocol_sha256="a" * 64, repeat=1,
                          outcome="pass", seconds=2, materials_bytes=8192) for m in "AB"]
        self.key = dict(header="co/sample.h", signature="int foo(int n) const", choice="X")
        self.replies = [dict(id="sample", mode=m, status="answered", answer=json.dumps(self.key)) for m in "AB"]

    def test_exact_source(self):
        answer = dict(self.key, header="include/co/sample.h", signature="int foo ( int n ) const")
        self.assertEqual(grade_reference(json.dumps(answer), self.key), ("wrong-header", "include-prefix-only"))
        for change in (dict(signature="int foo(long n) const"), dict(choice="Y"), dict(header="other/sample.h")):
            self.assertEqual(grade_reference(json.dumps({**answer, **change}), self.key),
                             ("wrong-header", "wrong-header"))

    def test_reference_format(self):
        for answer in ("bad", "[]", "{}", json.dumps(dict(self.key, choice=1)), json.dumps(dict(self.key, extra=""))):
            self.assertEqual(grade_reference(answer, self.key)[0], "invalid-answer")
        for field in ("choice", "signature"):
            self.assertEqual(grade_reference(json.dumps(dict(self.key, **{field: "Y"})), self.key)[0],
                             "wrong-" + field)

    def test_audit_preserves_failure(self):
        self.plan["tasks"][0]["kind"] = "reference"
        keys = [dict(self.key, kind="reference", id="sample")]
        self.replies[1]["answer"] = json.dumps(dict(self.key, header="include/co/sample.h"))
        with self.assertRaisesRegex(ValueError, "verdict"):
            audit(self.plan, self.rows, self.replies, keys)
        self.rows[1]["outcome"] = "wrong-header"
        result = audit(self.plan, self.rows, self.replies, keys)
        self.assertEqual(result["difference_pp"], -100)
        self.assertEqual(result["B"]["diagnostics"], {"reference/include-prefix-only": 1})

    def test_audit_pairing(self):
        for replies in (self.replies[:1], self.replies[::-1], [dict(r, status="failed") for r in self.replies]):
            with self.assertRaises(ValueError):
                audit(self.plan, self.rows, replies, self.plan["tasks"])

    def test_code_and_accounting(self):
        self.rows[0].update(outcome="compile-error", input_tokens=80, cached_input_tokens=20,
                            output_tokens=20, reasoning_output_tokens=10)
        self.rows[1]["outcome"] = "test-timeout"
        result = audit(self.plan, self.rows, self.replies, self.plan["tasks"])
        self.assertEqual(result["A"]["tokens"], dict(total=100, without_cache_read=80, cache_read_percent=20))
        self.assertIsNone(result["B"]["tokens"]["total"])
        self.assertEqual(result["A"]["code"]["compiled"], 0)
        self.assertEqual(result["B"]["code"]["compiled"], 1)

    def test_unscorable(self):
        for change in (dict(corrections=1), dict(outcome="api-error")):
            with self.assertRaises(ValueError):
                score(self.plan, [dict(self.rows[0], **change), self.rows[1]])
        self.plan["tasks"].append(dict(self.plan["tasks"][0], id="another"))
        with self.assertRaisesRegex(ValueError, "duplicate question"):
            score(self.plan, self.rows)

    def test_timeout_and_unknown_usage(self):
        self.rows[0]["outcome"] = "timeout"
        result = score(self.plan, self.rows)
        self.assertEqual(result["A"]["passed"], 0)
        self.assertEqual(result["A"]["attempts"], 1)
        self.assertEqual(result["difference_pp"], 100)
        self.assertIsNone(result["B"]["input_tokens"]["total"])

    def test_missing_and_duplicate(self):
        for rows in (self.rows[:1], self.rows + self.rows[:1]):
            with self.assertRaises(ValueError):
                score(self.plan, rows)

    def test_usage(self):
        self.rows[0].update(input_tokens=42, cached_input_tokens=43)
        with self.assertRaises(ValueError):
            score(self.plan, self.rows)

    def test_hash_shape(self):
        self.plan["protocol_sha256"] = ""
        with self.assertRaisesRegex(ValueError, "SHA-256"):
            score(self.plan, self.rows)

    def test_protocol(self):
        for key, value in (("query_sha256", "different"), ("protocol_sha256", "different"),
                           ("outcome", "infrastructure"), ("mode", "C"), ("materials_bytes", 8193),
                           ("input_tokens", -1), ("seconds", float("nan")), ("repeat", 2)):
            with self.subTest(field=key), self.assertRaises(ValueError):
                score(self.plan, [self.rows[0], dict(self.rows[1], **{key: value})])

    def test_repeats(self):
        self.plan["repeats"] = 2
        second = [dict(row, repeat=2, input_tokens=100) for row in self.rows]
        second[1]["outcome"] = "test-fail"
        result = score(self.plan, second + self.rows)
        self.assertEqual(result["B"]["code"], dict(attempts=2, compiled=2, passed=1))
        self.assertEqual(result["difference_pp"], -50)
        self.assertIsNone(result["B"]["input_tokens"]["total"])

    def test_reference(self):
        self.plan["tasks"][0]["kind"] = "reference"
        self.rows[0]["outcome"] = "wrong-signature"
        self.assertEqual(score(self.plan, self.rows)["A"]["code"]["attempts"], 0)
        with self.assertRaises(ValueError):
            score(self.plan, [dict(self.rows[0], outcome="compile-error"), self.rows[1]])


if __name__ == "__main__":
    unittest.main()
