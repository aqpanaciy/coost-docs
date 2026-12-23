# Agent records, version 1

Use the [valid fixture](fixtures/valid.json) to trace a counted append from
its exact overload to a four-byte comparison. It is a model example based on
coost-docs 1.2.0. It contains a second overload for contrast. The example
does not count toward published pilot coverage.

## Check the records

Run these commands from the repository root with Python 3.14. The optional
validator uses [external Python tools](../THIRD-PARTY-NOTICES.md#agent-model-validation).
Install them once in a separate environment. On Linux use `bin/python`
in place of `Scripts/python.exe`.

```powershell
python -m venv ../coost-project/tools/agent-venv
$python = "../coost-project/tools/agent-venv/Scripts/python.exe"
& $python -m pip install jsonschema==4.25.1
& $python -B scripts/agent_model.py agent/fixtures/valid.json
& $python -B scripts/test_agent_model.py
```

Validation works offline. The input is a UTF-8 JSON array in any record
order. It represents the combined records of one edition. The checker
validates shapes and relationships in memory. It never runs example
commands, reads report paths, verifies file digests or infers whether a
statement follows from a test. Check those facts against trusted sources
before publication. Each record in [invalid.json](fixtures/invalid.json)
violates one schema rule. Run the tests to check each failure separately.

## Record boundaries

[JSON Schema Draft 2020-12 files](schemas/v1/) define required fields,
closed objects and allowed values. The model checker adds cross-record
rules. All identifiers except declaration IDs use a type prefix and a
reviewed lowercase slug. Keep these slugs stable across edits.

| Record | Meaning |
| --- | --- |
| [Manifest](schemas/v1/manifest.schema.json) | One release and two full Git commit IDs. Build IDs resolve to platform, compiler, compiler version, mode and revisions. Each report belongs to one build. Shared files use a null build. File hashes cover exact bytes. |
| [Declaration](schemas/v1/declaration.schema.json) | Preserve the full name, kind, original signature, target condition, header, repository path and one or more physical lines at the coost commit. Store every relevant section and links to examples and scenarios. An index entry can have no test links. A card entry resolves to exactly one card. |
| [Card](schemas/v1/card.schema.json) | One declaration, claims with separate bases, linked examples and related operations. Each check must refer to this overload. A contract describes a documented promise. An observation is scoped to the passing runs. Implementation details and limitations retain their own basis. |
| [Example](schemas/v1/example.schema.json) | An MIT listing in coost-docs at the manifest revision, named region, command, expected output and one or more exact declaration IDs. |
| [Scenario](schemas/v1/scenario.schema.json) | An acceptance rule and direct or contextual declarations. Context requires a reason. Multiple tests can exercise one overload. A shared test needs a separate check ID per declaration and build. |
| [Recipe](schemas/v1/recipe.schema.json) | A task with ordered steps, linked declarations, examples, scenarios and an observable acceptance criterion. |

Use slash-separated relative paths. Declaration coordinates come from the
pinned source after applying reviewed [transfers](../coverage/transfers.csv).
Keep the original inventory coordinates for joins. Generator entries use
their logical header `gen` and actual source path. An entry with several
lines in the same file can refer to conditional branches of the same symbol.

## Declaration identity

Use `declaration_id` in [agent_model.py](../scripts/agent_model.py).
The v1 key is the ordered JSON array of inventory Kind, qualified Name,
token-normalized Signature and condition (the inventory Target for the
baseline). Encode compact UTF-8 JSON without ASCII escapes or spaces
between elements. Prefix the lowercase SHA-256 digest with `decl:v1:`.
The fixture provides fixed reference IDs.

The v1 tokenizer is [api_diff.normalize](../scripts/api_diff.py).
It removes comments and normalizes token spacing for the reviewed
inventory. It preserves template parameters, parameter types, cv and
reference qualifiers, spelling of aliases and macro arguments. This is
a source identity, not C++ type equivalence. A parameter rename or
default change can also require a new key. Keep original spelling for
display. Moving a declaration or changing the commit leaves its ID intact.
For distinct conditional declarations give each branch a stable condition.
Never break a collision by adding a line number. Reject ambiguous input
and review the source. Excluded inventory rows without a signature retain
only their inventory key.

## Evidence and migration

A check links the exact test name, build and report to a declaration.
Compile checks only support compilation. Indirect use is confined to
context. Only a runtime pass supplies runtime evidence for that particular
build and test. Preserve failures, skips, expected failures, unavailable
results and other outcomes independently. Never propagate a pass between
platforms or turn a passing observation into a contract. Represent an
unresolved property with nature and statement both set to `unknown`,
a reason in `basis` and an empty check list. Omitted properties convey
no guarantee. An observation requires at least one linked runtime pass.

Reject unknown versions, extra fields and mixed versions before resolving
links. Release numbers and schema versions advance independently. For a
change to shape or semantics, preserve v1 and introduce a new schema
directory and explicit converter. Validate the original first, transform a
copy, record old-to-new IDs and review splits and merges. Rewrite all links,
recheck evidence on the target revisions and validate the entire result
before switching readers. A tokenizer or identity rule change requires
a new ID prefix and new reference vectors. Never reinterpret an old digest.
