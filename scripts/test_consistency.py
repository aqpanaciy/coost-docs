# SPDX-License-Identifier: MIT
"""Exercise the audit on in-memory mutations of a completed release job."""
from copy import deepcopy
from pathlib import Path
import sys
from unittest.mock import patch

import check_consistency as check


def main(build):
    reports = build / "reports"
    root = check.ROOT
    original = {n: check.read(root / "coverage" / (n + ".csv")) for n in check.MAPS}
    origin = check.load(root / "coverage/provenance.json")
    catalog = set(check.load(reports / "catalog.json"))
    info = check.load(reports / "build.json")
    summary = check.load(reports / "summary.json")

    def verify(data, names, stamp, results):
        report = dict(docs=info["docs"], toolchain=info["toolchain"])
        guide, mapping = check.audit(data, origin, root, names, report)
        check.runtime(data, build, stamp, results, guide, mapping, report)
        keys = [k for k in mapping if k[:2] == ("json.h", "397")]
        if len(keys) != 2 or not all(mapping[k][1] == "Context" for k in keys):
            raise AssertionError("Lost case-sensitive declarations at json.h:397")

    def reject(label, expected, mutate):
        args = deepcopy((original, catalog, info, summary))
        mutate(*args)
        try:
            verify(*args)
        except ValueError as error:
            if expected not in str(error):
                raise
            print(f"Rejected {label}: {expected}")
        else:
            raise AssertionError(f"Accepted {label}")

    verify(original, catalog, info, summary)
    reject("removed test", "coverage/api.csv:2", lambda d, names, *_: names.remove(d["api"][0]["Test"]))
    reject("test case", "coverage/api.csv:2", lambda d, *_: d["api"][0].update(Test=d["api"][0]["Test"].upper()))
    reject("wrong overload", "coverage/overloads.csv:3",
           lambda d, *_: d["overloads"][1].update(Line="514"))
    reject("wrong operator", "coverage/overloads.csv:",
           lambda d, *_: next(x for x in d["overloads"] if x["Symbol"] == "co::operator==").update(
               Symbol="co::operator!="))
    reject("missing section", "coverage/guide.csv:2", lambda d, *_: d["guide"][0].update(Section="missing"))
    reject("duplicate link", "duplicate", lambda d, *_: d["overloads"].append(d["overloads"][0]))
    reject("blank context reason", "missing rationale",
           lambda d, *_: next(x for x in d["scenarios"] if x["Context"]).update(ContextBasis=" "))
    reject("missing reassessment", "missing keys", lambda d, *_: d["reassessment"].pop())
    reject("duplicate reassessment", "duplicate",
           lambda d, *_: d["reassessment"].append(d["reassessment"][0]))
    reject("wrong context test", "invalid context witness",
           lambda d, *_: next(x for x in d["reassessment"] if x["Symbol"] == "json::any::iterator::_End")
           .update(Test=check.SKIP))
    reject("missing oracle", "invalid deferred decision",
           lambda d, *_: next(x for x in d["reassessment"] if x["Method"] == "compile").update(Oracle=" "))
    reject("wrong stage", "invalid deferred decision",
           lambda d, *_: next(x for x in d["reassessment"] if x["Method"] == "direct").update(Stage="32"))
    reject("missing return condition", "incomplete deferral",
           lambda d, *_: next(x for x in d["reassessment"] if x["Method"] == "defer").update(Revisit=""))
    reject("wrong revision", "reports/build.json", lambda d, n, stamp, _: stamp.update(coost="0" * 40))
    reject("stale test run", "wrong test revision", lambda d, n, stamp, s: s.update(docs="0" * 40))
    reject("missing transfer", "coverage/transfers.csv", lambda d, *_: d["transfers"].pop(0))
    reject("missing result", "reports/summary.json", lambda d, n, stamp, s: s["results"].pop())
    source = next(iter(original["api"]))["Listing"]
    real_read = Path.read_text

    def missing_tag(path, *args, **kwargs):
        text = real_read(path, *args, **kwargs)
        return text.replace("tag::", "lost::") if path == root / source else text

    with patch.object(Path, "read_text", missing_tag):
        reject("missing listing tag", "tagged region", lambda *_: None)
    print("Consistency checks passed")


if __name__ == "__main__":
    main(Path(sys.argv[1]).resolve())
