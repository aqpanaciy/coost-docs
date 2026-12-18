# coost-docs

A Russian-language guide and API reference for [coost](https://github.com/aqpanaciy/coost). The printable A4 PDF and offline HTML edition share the same [AsciiDoc book](docs/ru/book.adoc).

The preview includes a [chapter on appending text](docs/ru/chapters/first-string.adoc), a [runnable listing](snippets/strings/append.cc), an [independent binary data test](tests/strings/append.cc) and the [licensing appendix](docs/ru/appendices/licensing.adoc).

## License

The original book text, illustrations and diagrams are licensed under [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt). Original code, including listings embedded in the book, tests and build scripts, is licensed under [MIT](LICENSES/MIT.txt).

See [Licensing](LICENSE.md) for attribution and reuse, and [Third-party notices](THIRD-PARTY-NOTICES.md) for external materials.

## Development setup

Keep the library in a sibling checkout. The documentation project reads its public headers and builds against its sources without modifying the checkout. The separate `coost-examples` catalog is optional.

```text
workspace/
├── coost/
├── coost-docs/
├── coost-project/     (generated tools and outputs)
└── coost-examples/    (optional)
```

From the root of `coost-docs`, check the local revision with PowerShell.

```powershell
git -C ../coost rev-parse HEAD
git -C ../coost status --short
```

The initial reference revision is `9f4986a02ba8987e5a87117dc546d11937416b9e` (35 public headers under `include/co`). Record any local differences when interpreting results. Use a separate clean checkout when reproducing a release.

## Build on Windows x64

Use PowerShell 7, Git, xmake and Windows tar with 7z support. For C++ checks, put MinGW-w64 g++ on PATH. The tested versions are PowerShell 7.7, xmake 3.1.2 and GCC 16.2.0. Use a trusted checkout because AsciiDoc includes local files and the build runs project code.

Run all commands from the root of `coost-docs`. If the library is missing, run these two commands once in a workspace with no existing `../coost` directory.

```powershell
git clone https://github.com/aqpanaciy/coost.git ../coost
git -C ../coost checkout --detach 9f4986a02ba8987e5a87117dc546d11937416b9e
```

In each new shell, load the environment before running xmake. It routes temporary files, xmake configuration and Ruby dependencies to the sibling `coost-project` directory. Run setup on the first build and after dependency changes. It needs network access to GitHub and RubyGems.

```powershell
. ./scripts/environment.ps1
./scripts/setup.ps1
```

Setup unpacks RubyInstaller 3.4.13-1 locally, uses Bundler 2.6.9 with Gemfile.lock and downloads pinned fonts and doctest 2.4.12. To render just the book, run either command below. No compiler configuration is required.

```powershell
xmake docs-pdf
xmake docs-html
```

For a full build, configure the compiler once for this workspace. Repeat configuration after changing the toolchain.

```powershell
$mingw = Split-Path -Parent (Split-Path -Parent (Get-Command g++).Source)
xmake f -p mingw -a x86_64 -m release "--mingw=$mingw" -o "$env:COOST_PROJECT/build"
xmake check-all
```

| Task | Expected result under `../coost-project/build/` |
| --- | --- |
| `xmake verify` | Runs `bin/append_example.exe` and `bin/api_tests.exe`, prints `Hello, coost!` and writes `reports/unit-tests.xml` in JUnit format |
| `xmake docs-pdf` | Writes `pdf/coost-reference-ru.pdf` with embedded fonts and bookmarks |
| `xmake docs-html` | Writes `html/index.html` with embedded styles and SVG |
| `xmake check-all` | Runs verification followed by both renderers and stops on failure |

To see individual assertions, run `& "$env:COOST_PROJECT/build/bin/api_tests.exe" --success` after verification. A successful preview has one passing test case. Review the terminal output on failure. A failed render can leave a pending file alongside the last successful edition.

## Reading and contributing

Start with [the Russian chapters](docs/ru/chapters/) and [appendices](docs/ru/appendices/). The first planned chapter covers `co::string`. See [AGENTS.md](AGENTS.md) for the documentation and testing conventions.

| Location | Purpose |
| --- | --- |
| `docs/ru/` | Russian AsciiDoc book, chapters and appendices |
| `docs/en/` | Future English edition sharing the same listings |
| `docs/images/`, `docs/themes/` | Diagrams, PDF theme and fonts |
| `snippets/` | Small, runnable C++ examples included directly in the book |
| `tests/` | Independent API tests organized by subject |
| `scripts/` | PowerShell automation for builds and verification |
| `../coost-project/build/` | Local PDF, HTML, binaries and test reports |

## How verification works

Use tagged regions from `snippets/` for runnable listings. The project root, images and snippets are defined in the book header. Run the renderers in verbose mode with an INFO failure threshold because unresolved internal references can be reported at that level.

To check diagnostics, work in a disposable copy. In the first chapter change `<<licensing>>` to `<<missing-id>>`, then run `xmake docs-html`. Expect a nonzero exit and an invalid reference diagnostic. Restore the source and repeat with a missing tag or file. The unchanged chapter must build successfully.

The listing appends text. The independent test passes an explicit byte count and compares all four bytes, including an embedded zero. Add further test sources under `tests/`. Keep the single doctest entry point in `tests/main.cc`.
