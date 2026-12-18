# coost-docs

A Russian-language guide and API reference for [coost](https://github.com/aqpanaciy/coost), with independently tested C++ listings. The main publication will be a printable PDF. The HTML edition will use the same AsciiDoc sources.

This repository currently contains the project layout and contributor guidance. The book, build tasks and test suite are still to be implemented. No generated release is available yet.

## License

The original book text, illustrations and diagrams are licensed under [CC BY-SA 4.0](LICENSES/CC-BY-SA-4.0.txt). Original code, including listings embedded in the book, tests and build scripts, is licensed under [MIT](LICENSES/MIT.txt).

See [Licensing](LICENSE.md) for attribution and reuse, and [Third-party notices](THIRD-PARTY-NOTICES.md) for external materials.

## Development setup

Keep the library in a sibling checkout. The documentation project reads its public headers and builds against its sources without modifying the checkout. The separate `coost-examples` catalog is optional.

```text
workspace/
├── coost/
├── coost-docs/
└── coost-examples/    (optional)
```

From the root of `coost-docs`, check the local revision with PowerShell.

```powershell
git -C ../coost rev-parse HEAD
git -C ../coost status --short
```

The initial reference revision is `9f4986a02ba8987e5a87117dc546d11937416b9e` (35 public headers under `include/co`). Record any local differences when interpreting results. Use a separate clean checkout when reproducing a release.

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
| `build/` | Local PDF, HTML and test reports, excluded from Git |

## How verification will work

Each chapter will link a reader's task to a runnable listing and its expected result. The book will include tagged source regions from `snippets/`. The independent tests will cover boundary cases, ownership and errors beyond the introductory listings.

For example, the strings chapter will distinguish appending a byte range from appending a null-terminated string. Tests will check embedded zeros and appending from the string's own buffer. A result observed on one revision or platform will be labeled with that scope.

The intended toolchain is C++17, xmake, MinGW-w64 on Windows x64 and doctest, with MSVC as a secondary compiler. Bundler will manage Asciidoctor, Asciidoctor PDF and Rouge. The planned outputs are `build/pdf/coost-reference-ru.pdf`, `build/html/index.html` and `build/reports/`.
