# Third-party notices

## coost

The book describes [coost](https://github.com/idealvin/coost). The reference checkout is `ee81b2939e8af6fc27fab7fe06e2c6fb6829a963`. The license file is unchanged from the [published revision](https://github.com/aqpanaciy/coost/tree/9f4986a02ba8987e5a87117dc546d11937416b9e).

The library is an external dependency. Its [license file](https://github.com/aqpanaciy/coost/blob/9f4986a02ba8987e5a87117dc546d11937416b9e/LICENSE.md) identifies Alvin Yih as the copyright holder of the MIT-licensed library and lists separate terms for several components. See also `../coost/LICENSE.md` in the reference checkout.

## Distribution inventory

The setup script downloads these dependencies to `../coost-project/`. The PDF embeds font subsets. Both editions include font notices and the common [OFL text](LICENSES/OFL-1.1.txt) in the licensing appendix. The HTML uses local browser fonts. The test binary uses doctest, which is independent of the book.

| Component | Source and copyright | License and local notice |
| --- | --- | --- |
| Noto Sans 2.008 and Noto Serif 2.007 | [Noto fonts](https://github.com/notofonts/noto-fonts/tree/ffebf8c1ee449e544955a7e813c54f9b73848eac), Google LLC (2015–2021 and 2015–2022) and The Noto Project Authors (2018) | SIL OFL 1.1, `fonts/Noto-OFL.txt` |
| JetBrains Mono 2.305 | [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono/tree/19371302b95d218af43299bce79ddbddd0bc364d), The JetBrains Mono Project Authors (2020) | SIL OFL 1.1, `fonts/JetBrainsMono-OFL.txt` |
| doctest 2.4.12 | [doctest](https://github.com/doctest/doctest/tree/1da23a3e8119ec5cce4f9388e91b065e20bf06f5), Viktor Kirilov (2016–2023) | MIT, `include/doctest/LICENSE.txt` |

RubyInstaller 3.4.13-1 and the gems pinned in Gemfile.lock are build tools. Keep their license files with the installed tools. The repository does not redistribute their installations.

Before distributing a third-party asset, excerpt or compiled dependency, record its source, version, copyright holder, license and affected files here. Include the required notices and license texts in every applicable distribution, including standalone PDF and HTML editions.

## Optional API comparison tools

[scripts/api_diff.py](scripts/api_diff.py) and [its self-test](scripts/test_api_diff.py) use external installations of [LLVM Clang and libclang](https://llvm.org/) 23.1.3 (tested with [WinLibs](https://winlibs.com/) x64 UCRT r3) and the [clang Python bindings](https://pypi.org/project/clang/21.1.7/) 21.1.7. Copyright belongs to the LLVM Project contributors. The LLVM components use the [Apache License 2.0 with LLVM Exceptions](https://llvm.org/LICENSE.txt). Keep notices with the installed tools. No LLVM binary, binding, compiler header or generated AST is distributed with the book.
