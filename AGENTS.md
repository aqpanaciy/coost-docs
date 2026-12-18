# Working on coost-docs

## Scope and language

- Keep changes inside this repository. Read coost from `../coost`. Never patch, reset or switch the developer's library checkout to make a test pass. Use a disposable checkout for revision comparisons.
- Treat `../coost-examples` as optional reference material. The book and its tests must work without that repository.
- Write the book in Russian under `docs/ru/`. Use English for repository guidance, code, comments, test names and diagnostics. Keep plans, investigations and progress notes in Russian in Notion.
- Use the sibling `../coost-project/` for tools, dependencies, caches, temporary data and generated files. Use its `build/` directory for binaries, publications and reports. Keep portable recipes and sources in this repository.

## Licensing

- Follow [LICENSE.md](LICENSE.md). Use `// SPDX-License-Identifier: CC-BY-SA-4.0` for original AsciiDoc prose and `// SPDX-License-Identifier: MIT` for original C++ files. Use the appropriate comment syntax for scripts and build files.
- Keep original code listings under MIT in every edition. Keep file-level notices outside tagged regions. Include [the licensing appendix](docs/ru/appendices/licensing.adoc) in both Russian outputs and verify that the full MIT notice appears in each.

## Fonts, illustrations and source material

- Use only fonts licensed under the SIL Open Font License 1.1. Prefer Noto Serif for body text, Noto Sans for headings and JetBrains Mono for code. Verify the license of each font version before embedding or distributing it.
- Create original illustrations and diagrams in SVG. Write all teaching examples and independent tests from scratch.
- Explain library internals in your own words and use original pseudocode to illustrate algorithms.
- Use third-party images and other external material only when necessary. When quoting library source, identify the project, revision and file, clearly mark the excerpt and retain the applicable copyright and license notices.
- Before adding any external material or dependency, check its terms for reuse, modification, embedding and redistribution. Record its source, version, copyright holder, license and affected files in [the inventory](THIRD-PARTY-NOTICES.md). Include required notices in every affected distribution.

## Writing a chapter

1. Check public declarations and comments at the reference revision in README.md. Consult implementation files to explain observed behavior. Keep the public contract, implementation details, platform restrictions and known defects distinct.
2. Begin with a concrete task. Give the header, signature, preconditions, result, failure modes and a minimal example. Discuss ownership, invalidation, thread safety and coroutine context where applicable. Mark unresolved questions explicitly.
3. Give sections stable AsciiDoc IDs. Include named regions from compilable files in `snippets/` using `tag::` and `end::` comments. Keep setup and verification outside the region when they distract from the example. Avoid line-number includes and duplicate code.
4. Link related sections, the API index, the test case and the expected output. Keep shared listings independent of the book language.
5. Render both formats after content changes. Check for broken references, missing includes, clipped code and tables, Cyrillic glyphs, navigation and printed readability.

## Chapter template

Use [the strings chapter](docs/ru/chapters/first-string.adoc) as the reference. Give each task a stable section ID and a descriptive heading that appears in the table of contents.

1. Introduce the input, the reader's goal and a likely mistake. State the required headers and any setup specific to the task.
2. Show the smallest useful tagged listing with `indent=0`. Keep the executable's result checks outside the printed region. Give its exact command and observable output.
3. Explain the output using the relevant signatures, units and ownership rules. Use a table or diagram when readers need to choose between overloads.
4. Give a boundary or error case, identify revision-specific observations and point to the independent test source. Link related operations using AsciiDoc cross-references.
5. Add a README entry for the command, output and test. In both formats, follow the contents to the listing and the related section. Verify that copied code, tables and diagrams remain readable.

## API cards and coverage

Use the [append and ifind cards](docs/ru/appendices/verification.adoc) as models. For each card give the task, header, signature, input ranges and preconditions, result and errors, ownership, invalidation, thread and coroutine safety, supported environment, minimal example, command, expected output and links to related operations and tests. Explain why any omitted field does not apply.

- Use `[evidence][module] description` as a unique doctest name. Avoid commas, wildcards and question marks in names. Keep assertions in one case focused on a single behavior.
- Add one [index](coverage/api.csv) row per symbol and test relationship. Supply a stable AsciiDoc ID and a related listing. Include the declaration or documented promise for a contract, the revision for a characterization, and a defect or coverage gap plus the expected behavior for a regression.
- Compare semantic values. Ignore unstable PIDs, addresses and exact timings. Never turn a defect into a passing characterization. For a known failing assertion record its exact expression and the reason in the index. Remove the expectation when the fix lands.
- Use the isolated runner for process-wide changes. Keep temporary data in the case working directory, restore any changes needed within the case and set explicit I/O deadlines shorter than the process limit. A child process cannot restore external resources after a timeout.
- Run `xmake verify-runner` after runner changes. Check the header inventory against the checkout and report the curated symbol count separately from header coverage. Keep the generator outside both denominators.

## Testing and evidence

- Use C++17 and xmake with MinGW-w64 as the primary toolchain. Verify MSVC separately when applicable. Use doctest for independent checks. Exercise coost's own test runner in a separate executable.
- Use public APIs and an independent expected value. Label contract, characterization and regression tests separately. Document the affected revision and platform for observed behavior. Keep known failures visible.
- Make snippets runnable in Release builds. Check results explicitly. Avoid checks that disappear under `NDEBUG`.
- Use isolated temporary directories and restore process state. Use loopback for network tests, bound all waits and shut down both endpoints. Run expected crashes and potentially blocking probes in child processes with deadlines.
- Report passes, failures and skips separately. For expected failures, check the exit code and diagnostic. Record the dependency revision, compiler version, architecture and build mode. Never claim a platform was verified without a run.
- When changing the reference revision, review public header differences, rerun affected tests and listings, and update the book and coverage index together.

## Build checks

Follow [README.md](README.md) to initialize the PowerShell environment before invoking xmake. Run `xmake check-all` after changes to shared tooling. Test broken references in a disposable copy. Keep the release outputs separate from failed builds.
