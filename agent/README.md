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

## Generate the offline prototype

Use the Python environment above, a clean sibling coost checkout at
`scripts/coost.rev` and the local [1.2.0 release](https://github.com/aqpanaciy/coost-docs/releases/tag/v1.2.0).
The docs clone must contain the release commit. Keep its chapters, build
definition, tests and snippets unchanged when using that evidence.
From the repository root, choose a new destination for each build.

```powershell
& $python -B scripts/agent_generate.py --library ../coost `
  --archive ../coost-project/releases/1.2.0/coost-docs-1.2.0.zip `
  --sha 551f8763cf56823d7b96340538e3be1ee6abcdcb9d28e4910a62027dd5d18220 `
  --metadata agent/metadata/prototype.json --compiler mingw `
  --out ../coost-project/build/agent-mingw
& $python -B scripts/test_agent_generate.py
```

Select `msvc` and a different destination to use the other Windows report.
The compiler option selects existing evidence. Run `xmake check-all` to
exercise the current checkout separately. The prototype needs no network,
model, private answer bank or access to coost-examples.

Start with `index.md`. Follow a task to its primary declaration, related
overloads, acceptance criteria, test sources and verified listings. The
remaining pilot tasks point to headers in coost. Book references give the
chapter relative to `docs/ru` and the AsciiDoc anchor. Example commands run
in the configured docs checkout. Expected output covers the whole program.

The [editorial input](metadata/prototype.json) binds steps and claims to
recipe and declaration IDs. Select a tag explicitly for multi-region files.
The generator resolves [pilot coordinates](../coverage/pilot.csv) through
the inventory and coverage maps, checks the selected declaration tokens
against the pinned headers and uses the tagged sources included by the book.
Its header reader supports single-line declarations with an optional
preceding template line. Review any mismatch before updating a binding.

### String and JSON cards

The string and JSON recipes require one entry in `cards` per selected
declaration. Keep the primary card ID aligned with the recipe slug. Each
entry supplies purpose, selection, parameters, preconditions, result,
errors and one observed result. The generator resolves signatures and
headers from the checked inventory. Use the declaration links on a task
page to switch overloads. For example, compare the last argument of the
two three-argument searches on the bounded-find page.

Read implementation notes and limitations against the pinned source.
Only the observation links to runtime checks for that declaration.
Related listings show the surrounding task and may call a different
overload. Follow the named test for the exact inputs and assertions.
The [supplementary checks](checks/strings_json.cc) exercise the same
inputs across related operations, including embedded zeros, integer
limits, strict JSON type checks and mutation of independent arrays.
They run separately from the archived release tests.

After a MinGW-w64 Release build, run from the repository root.

```powershell
g++ -std=c++17 -O2 -DNDEBUG -D_WIN32_WINNT=0x0600 -I../coost/include `
  agent/checks/strings_json.cc ../coost-project/build/bin/libco.a -lws2_32 `
  -o ../coost-project/build/agent-strings-json.exe
if ($LASTEXITCODE) { throw "Card checks failed to compile" }
& ../coost-project/build/agent-strings-json.exe
if ($LASTEXITCODE) { throw "Card checks failed" }
```

### Read the generated records

Read each line of `records.jsonl` as one v1 object. The first is a manifest
for the evidence release. Its hashes cover all companion files. The report
is a projection of the selected test results. Later records sort by ID.
Resolve example paths from the bundle root and extract the named tag.
UTF-8 text uses LF, relative paths use forward slashes and JSON keys sort
lexically. JSON escapes control characters, quotes and backslashes. Markdown
escapes prose punctuation and uses fences longer than any tilde run in the
literal. C++ fragments retain string escapes and omit common indentation.

## Score an offline agent trial

Use the [paired scorer](../scripts/agent_benchmark.py) on reviewed outcomes.
It uses the Python standard library. Run from the repository root with
`$trial` pointing to an external trial directory.

```powershell
python -B scripts/test_agent_benchmark.py
python -B scripts/agent_benchmark.py "$trial/plan.json" "$trial/trials.json"
python -B scripts/agent_benchmark.py "$trial/plan.json" "$trial/trials.json" --audit "$trial/responses.json" "$trial/development-key.json"
```

Keep the task bank, answer keys, test harnesses, agent replies and trial
results outside the checkout and all agent packages. Only the evaluator
needs those files. Freeze the questions and acceptance rules before
inference. Use the same model, tools, material budget and deadlines across
conditions. Start a fresh session per question, mode and repeat. Shuffle
the schedule from a recorded seed and withhold grading feedback.

- A supplies selected coost sources. B adds matching book and example
  excerpts. C adds the agent documentation to the available sources.
  Record the excerpt selection policy separately from task wording.
- The plan JSON object has `modes` (["A", "B"] or ["B", "C"]), `repeats`,
  `protocol_sha256` and a `tasks` array. Each task has a unique `id`, a
  `topic`, `kind` (code or reference) and `query_sha256`. Hash the exact
  UTF-8 question including output instructions before adding materials.
- Trials form a JSON array with one row per task, mode and one-based
  repeat. Include `id`, `mode`, `repeat`, both hashes, `outcome`, elapsed
  `seconds` and `materials_bytes`. The latter uses one unit per UTF-8 byte
  as a conservative cap of 8192 units for document excerpts only.
  Preserve the provider's full input and output token counters separately.
  Cached input and reasoning output are subsets of the totals.
- Grade the first answer only. For code, review before execution, compile
  with C++17 and run independent cases under a deadline. For references,
  compare the source header, declaration tokens and allowed conclusion.
  Record one terminal outcome from the scorer's vocabulary. A timeout is
  a failed attempt. Resolve infrastructure errors before scoring a pair.

The primary metric is the fraction accepted on the first attempt.
Complete pairing gives equal weight to each task. The difference is
right mode minus left mode in percentage points. Missing usage stays
unknown. The scorer compares supplied hashes and outcomes. It does not
authenticate source data or execute generated code. Verify the frozen
manifest, protocol, prompt hashes and run order against the original
records before scoring. Reject duplicate questions and corrected answers.
Keep transport failures outside the score and repeat incomplete pairs
under the recorded protocol.

### Replay and interpret a trial

Run the optional audit only in the evaluator workspace. Supply a JSON
array of responses in trial order with matching `id`, `mode`, `repeat`
(defaults to 1), `status` (answered or timeout) and `answer` (raw text
for answered trials). Supply one key per task in a JSON array with
`id` and `kind`. Reference keys also require three strings named
`header`, `signature` and `choice`. The answer must encode a JSON object
with exactly those three string fields. In order, check its shape,
exact header, declaration tokens using `api_diff.normalize`, then exact
choice. A disagreement with the recorded verdict stops the audit.

For new questions specify the path relative to the public include
directory, such as `co/sample.h`, without delimiters or an `include/`
prefix. Preserve frozen prompts and keys. An extra `include/` alone
still fails as `wrong-header`. Report `include-prefix-only` only when
both the signature and choice match. Count invalid answer formats,
header mismatches, wrong signatures and wrong choices separately.
Code diagnostics use the reviewed log. Separate compiler errors and
timeouts from runtime failures and timeouts. A passing build alone
earns no credit.

Compare modes within each model and protocol. Report separate series
for different endpoints or instrumentation. Treat development scores
as calibration only. For each mode add input and output once. For
disjoint OpenCode counters, input includes cache reads and writes,
and output includes reasoning. For inclusive counters retain the
provider totals unchanged. Subtract only cache reads for usage without
reads and divide reads by total tokens for their share. Missing counters
leave dependent totals unknown. Tokenizers and billing rules vary.

Report client elapsed seconds with the recorded start and end events.
For a completed single activation, record server lifetime (idle minus
created) and active interval (idle minus busy) separately. Convert
milliseconds to seconds. For resumed sessions require an event history
to measure active time. Sum durations only for aggregate session time.
Measure wall time from the first start to the last finish.

Keep the holdout sealed until the final comparison. Use an explicit
publication allowlist and inspect the actual package and CI artifacts
for private inputs, solutions, tests and logs. Ignore rules only reduce
accidental staging. Literal searches cannot rule out reformatted leaks.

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
