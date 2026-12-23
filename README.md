# coost-docs

A Russian-language guide and API reference for [coost](https://github.com/aqpanaciy/coost). The printable A4 PDF and offline HTML edition share the same [AsciiDoc book](docs/ru/book.adoc).

## Download and verify the book

Open the [latest GitHub release](https://github.com/aqpanaciy/coost-docs/releases/latest). Under **Assets**, save the book archive and its matching checksum file in the same folder. The filenames for version 1.2.0 are `coost-docs-1.2.0.zip` and `coost-docs-1.2.0.zip.sha256`. The **Source code** archives contain the project sources.

Open a terminal in the download folder. Use either command below, replacing `1.2.0` with the version you downloaded.

**PowerShell**

```powershell
$zip = 'coost-docs-1.2.0.zip'
$expected = (Get-Content -LiteralPath "$zip.sha256" -Raw -ErrorAction Stop).Split(' ')[0]
$actual = (Get-FileHash -LiteralPath $zip -Algorithm SHA256 -ErrorAction Stop).Hash
if ($actual -ne $expected) { throw 'SHA-256 mismatch' }
"$zip OK"
```

**Shell with sha256sum**

```sh
sha256sum -c coost-docs-1.2.0.zip.sha256
```

If verification fails, download both files again from the same release. Once you see `OK`, extract the ZIP and open `pdf/coost-reference-ru.pdf` for printing or `html/index.html` for offline reading.

## Explore the book

Version 1.2.0 adds a Windows and Linux portability guide and expands the API reference. The book and coost-examples v0.1.4 use coost `a9f4d39`. CI checks the listings and independent tests in Release and Debug with MinGW-w64 and MSVC on Windows and GCC and Clang on Linux. It compares all eight reports and checks that both Windows Release builds produce byte-identical PDF and HTML files. The archive pairs the book with separate MinGW-w64 and MSVC reports under `reports/mingw/` and `reports/msvc/`. See `guide.csv` for declarations and `scenarios.csv` for the checks behind them.

Use the [operation and overload guide](docs/ru/chapters/guide.adoc) to choose between related calls. The rendered book includes signature lists and a second alphabetical index for the guide.

Start with the [first program and basic types](docs/ru/chapters/introduction.adoc), then explore [co::string](docs/ru/chapters/first-string.adoc) and [memory, ownership and containers](docs/ru/chapters/memory.adoc). See the [runnable listings](snippets/), [independent tests](tests/) and [licensing appendix](docs/ru/appendices/licensing.adoc).

Continue with [flags, JSON and diagnostics](docs/ru/chapters/application.adoc), [files, processes and clocks](docs/ru/chapters/system.adoc) and [encoding, hashes and random data](docs/ru/chapters/encoding.adoc).

The [concurrency chapter](docs/ru/chapters/concurrency.adoc) covers bound callbacks, thread coordination, coroutine scheduling, resource pools and timed tasks. Its [scheduler diagram](docs/images/scheduler.svg) follows a coroutine through suspension and wake-up.

The [network chapter](docs/ru/chapters/network.adoc) takes a request from a length-prefixed TCP frame to a [generated order service](service/) with configuration, JSON validation and logging. See the [request diagram](docs/images/orders.svg).

The [developer tools chapter](docs/ru/chapters/tools.adoc) covers test selection and benchmarking. Find examples by [symbol or header](docs/ru/appendices/reference.adoc).

For more hands-on practice, [coost-examples v0.1.4](https://github.com/aqpanaciy/coost-examples/releases/tag/v0.1.4) offers several dozen runnable C++17 examples covering strings, JSON, coroutines, networking, RPC and benchmarking. The catalog and this checkout both pin coost `a9f4d39`. You can build the examples with xmake on Windows using MinGW-w64 or MSVC.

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

The reference revision is `a9f4d39282e74dd9e7f0da972a4ca77518ddd963` (35 public headers under `include/co`). Record any local differences when interpreting results. Use a separate clean checkout when reproducing a release.

## Linux x86-64 builds

The reference environment is Ubuntu 26.04.1 LTS on WSL 2, GCC 15.2.0 and Clang 21.1.8
with libstdc++ 15 headers, xmake 3.0.7, PowerShell 7.7.1 and Git 2.53.0.
These are tested versions. Ubuntu updates may change package versions.
Use Bash on a case-sensitive Linux filesystem that allows execution. In WSL, work
under the Linux home directory. Keep Windows tools off the build PATH.

In a fresh workspace, install the build tools and unpack PowerShell locally.
The script downloads the pinned doctest header and license on first use and
checks both against [the dependency manifest](scripts/dependencies.sha256).

```bash
set -e
sudo apt update
sudo apt install -y --no-install-recommends build-essential clang xmake git curl \
    ca-certificates python3 libicu-dev libssl-dev libunwind-dev
ps="$PWD/coost-project/pwsh-7.7.1"
mkdir -p "$ps"
curl -fL https://github.com/PowerShell/PowerShell/releases/download/v7.7.1/powershell-7.7.1-linux-x64.tar.gz \
    -o "$ps/pwsh.tar.gz"
echo "a65a8c81e51dbc4d4f492c737b0a0c635444107748bfb470b04819932dde79eb  $ps/pwsh.tar.gz" | sha256sum -c -
tar -xzf "$ps/pwsh.tar.gz" -C "$ps"
chmod +x "$ps/pwsh"
git clone https://github.com/aqpanaciy/coost-docs.git
git clone https://github.com/aqpanaciy/coost.git
cd coost-docs
git -C ../coost checkout --detach "$(cat scripts/coost.rev)"
```

From `coost-docs`, run as an unprivileged user with a writable filesystem
that supports symbolic links and POSIX permissions. The suite also uses
`/proc/self/fd`, a pseudoterminal and IPv4 and IPv6 loopback. Use `-Jobs 2` on
smaller machines. Start a new PowerShell process for each configuration.

```bash
set -e
export PATH="$PWD/../coost-project/pwsh-7.7.1:/usr/local/bin:/usr/bin:/bin"
ulimit -c 0  # Diagnostic fixtures deliberately trigger SIGABRT.
for compiler in gcc clang; do
    for mode in release debug; do
        pwsh -NoProfile -File scripts/linux.ps1 -Toolchain "$compiler" -Mode "$mode" -Full
    done
done
python3 -B scripts/compare_linux.py
```

Each configuration builds the library, generator, both schema headers, all
listings and the test binary. The runner checks the actual compiler, target,
C++17 and mode and rejects mismatched modes and revisions. Without `-Full`,
it runs only the runner probes, `hello_example`, the generated orders service
and one string test. Smoke reports go to `smoke/` under the configuration.

Full reports are in `../coost-project/build/linux/<compiler>/<mode>/reports/`.
`summary.json` and `unit-tests.xml` cover the whole active catalog, including
slow tests. The two additional passes in `repeat-2/` and `repeat-3/` cover
network, concurrency and system checks. Intentional failures in `probes/`
exercise the runner. `listings/` includes the two price overrides and
`terminal.json` records stderr sent to a file, pipe and pseudoterminal.

The Linux projection in [linux_fixtures.py](scripts/linux_fixtures.py) keeps
the Windows inventory keys for comparison. The two overlapped IOCP constructors
are Windows-only. Linux tests exercise epoll read and write readiness and both
deletion calls separately. Only the allocator overloads selected by the
compiler's `__cplusplus` count as applicable. See `platform.json`,
`coverage.csv`, `overloads.csv` and `scenarios.csv` in each report directory.

The comparison writes `../coost-project/build/linux/comparison.json`. To include
Windows, supply the two Release report directories from the same revisions in
MinGW-w64 and MSVC order. Each must include the individual listing records.

```bash
python3 -B scripts/compare_linux.py --windows "$MINGW_REPORTS" "$MSVC_REPORTS"
```

## Build on Windows x64

Use PowerShell 7, Git, xmake and Windows tar with 7z support. For C++ checks, put MinGW-w64 g++ on PATH. The tested versions are PowerShell 7.7, xmake 3.1.2 and GCC 16.2.0. Use a trusted checkout because AsciiDoc includes local files and the build runs project code.

In an empty directory, clone both projects and select the pinned library revision. If both checkouts already exist, skip this block and check the revision as described above. Run subsequent commands from the root of `coost-docs`.

```powershell
git clone https://github.com/aqpanaciy/coost-docs.git
Set-Location coost-docs
git clone https://github.com/aqpanaciy/coost.git ../coost
git -C ../coost checkout --detach (Get-Content scripts/coost.rev)
```

In each new shell, load the environment before running xmake. It routes temporary files, xmake configuration and Ruby dependencies to the sibling `coost-project` directory. Run setup on the first build and after dependency changes. It needs network access to GitHub and RubyGems.

```powershell
. ./scripts/environment.ps1
./scripts/setup.ps1
```

Setup uses `%SystemRoot%\System32\tar.exe` to unpack RubyInstaller 3.4.13-1 even when w64devkit comes first on `PATH`. It uses Bundler 2.6.9 with Gemfile.lock and downloads pinned fonts and doctest 2.4.12. To render just the book, run either command below. No compiler configuration is required.

```powershell
xmake docs-pdf
xmake docs-html
```

The HTML build normalizes SVG line endings to LF in a temporary copy before embedding the images. Use the [reproducibility checks](#reproduce-the-editions) to compare clean LF and CRLF builds and diagnose differences.

For a full build, configure the compiler once for this workspace. Repeat configuration after changing the toolchain.

```powershell
$mingw = Split-Path -Parent (Split-Path -Parent (Get-Command g++).Source)
xmake f -p mingw -a x86_64 -m release "--mingw=$mingw" -o "$env:COOST_PROJECT/build"
xmake build hello_example
xmake run hello_example
```

With MSVC x64 C++ tools installed, replace the MinGW block with the following commands. Use separate workspaces when comparing compilers.

```powershell
xmake f -p windows -a x64 -m release -o "$env:COOST_PROJECT/build"
xmake build hello_example
xmake run hello_example
```

Expect `items=3` and `ready` on separate lines on stderr. Run `xmake build` to build the remaining examples or `xmake check-all` to verify the project and render both editions.

| Task | Expected result under `../coost-project/build/` |
| --- | --- |
| `xmake verify` | Checks the API index, runs the listings and isolated tests except the slow group, then writes JUnit, JSON and coverage reports |
| `xmake verify-runner` | Exercises the runner with deliberate faults and writes separate diagnostics to `reports/probes/` |
| `xmake docs-pdf` | Writes `pdf/coost-reference-ru.pdf` with embedded fonts and bookmarks |
| `xmake docs-html` | Writes `html/index.html` with embedded styles and SVG |
| `xmake check-all` | Runs verification including slow tests followed by both renderers and stops on failure |

Review the terminal output on failure. A failed render can leave a pending file alongside the last successful edition. If a Windows viewer locks the previous PDF, the build prints a warning and writes `pdf/coost-reference-ru-<version>.pdf` instead.

## Local release verification

Make Python 3.10 or later available as `python` on PATH. The release audit uses only the Python standard library. Use a fresh sibling layout for each compiler. Do not share the build directory between jobs. The library must be clean at [the pinned commit](scripts/coost.rev). After setup, run one command in each copy from PowerShell 7.

```powershell
# Primary job, with w64devkit on PATH
pwsh -NoProfile -File scripts/release.ps1 -Toolchain mingw
# Separate copy, with Visual Studio C++ x64 tools installed
pwsh -NoProfile -File scripts/release.ps1 -Toolchain msvc
```

Both jobs run the harness self-tests, all listings, all independent cases including slow tests, then render both editions. The [CI workflow](.github/workflows/verify.yml) runs both jobs on Windows. The MinGW job uses w64devkit 2.11.0. MSVC comes from the Windows image. Actual tool versions are recorded for each run. Setup checks fonts and doctest against [SHA-256 digests](scripts/dependencies.sha256).

Under `../coost-project/build/` each job writes `pdf/coost-reference-ru.pdf`, a standalone `html/index.html`, `reports/build.json` and `SHA256SUMS`. The reports include stage logs, listing output, per-case results, JUnit and coverage. The probes subdirectory deliberately includes simulated failures and timeouts. Use the top-level summary for library results. Review skips, the documentation revision and its modified flag before distributing an edition. A local build does not publish a release.

When changing coost, compare `git -C ../coost diff OLD NEW -- include/co` and the two isolated `reports/summary.json` files by test name, status and assertion count. Review behavioral differences before updating `scripts/coost.rev`, the book revision, notices, index, examples and tests together.

### Required CI matrix

Every branch push, tag push, pull request and manual run starts eight independent
jobs. Windows x64 uses MinGW-w64 and MSVC. Linux x86-64 uses GCC and Clang on
Ubuntu 24.04 with the full suite above. Each compiler runs Release and Debug.
Workers have separate filesystems and no shared project cache. Allow 45 minutes
per worker and 10 minutes per comparison. A failure leaves other workers running.

Open **Actions → Verify the book** and select the run for the desired commit.
Download `matrix-<os>-<tool>-<mode>-<full-docs-sha>` for each job. The SHA
identifies the workflow and dependency pins. Check `ci.json` for the run ID,
attempt, both revisions and tools. Read `reports/build.json` (Windows Debug
uses `reports/diagnostics.json`) for the actual compiler, then inspect
`reports/summary.json` and `reports/listings/` by name.

**Compare eight builds** requires the full set from the current run. It compares
each Debug run with Release, checks shared cases across systems and exercises
four rejection paths. Read `comparison.json` in `matrix-comparison-<full-docs-sha>`
and the two Windows `modes.json` files. For a local replay, extract each worker
artifact under its original name in a fresh directory, check out that SHA and
run the following with PowerShell 7 on PATH. The command writes `comparison.json`
in the current directory and `modes.json` under the extracted Debug reports.

```bash
GITHUB_SHA=$(git rev-parse HEAD) GITHUB_RUN_ID=123456789 \
    python3 -B scripts/ci_matrix.py check ../coost-project/build/inputs
```

Replace the example ID with the numeric Actions run ID. For an infrastructure
failure, save the failed reports and choose **Re-run all jobs** on that run.
A manual dispatch starts a separate run. Keep Linux reports as CI artifacts.
Only the two Windows Release jobs supply the publication ZIP and the mandatory
**Compare PDF and HTML** check. Linux rendering and sanitizer trials are local
diagnostics. Validate negative controls before extending sanitizer coverage to
child processes or coroutine stacks.

### Windows diagnostic builds

The Windows matrix requires Release and Debug on both x64 compilers. CI builds Debug from a separate snapshot with `-DeferComparison` and compares the downloaded reports in the matrix job. Locally, run Release first so Debug can compare immediately. Run these commands in the same checkout as the matching [Release job](#local-release-verification). Use a new PowerShell process for each invocation.

```powershell
# In the MinGW-w64 workspace
pwsh -NoProfile -File scripts/diagnostics.ps1 -Toolchain mingw
# In the MSVC workspace
pwsh -NoProfile -File scripts/diagnostics.ps1 -Toolchain msvc
```

The script exports the pinned library, copies the documentation sources and uses private xmake, binary, temporary and report directories. It prints the workspace path. Use `-Work` to choose a fresh directory under `../coost-project/build`. Use `-Release` for the matching Release build directory when it is elsewhere. Keep the same source revision, compiler installation and working tree for both jobs.

Debug disables optimization, defines `_DEBUG`, emits symbols and runs a separate address probe for `co::string::npos`. MinGW-w64 enables libstdc++ assertions. The pinned MSVC profile uses the debug DLL runtime, /RTC1 and iterator level 0 consistently across the library, generator and callers. Release requires optimization on MinGW-w64, the release DLL runtime on MSVC and `NDEBUG` on both.

Read `coost-project/build/reports/diagnostics.json` inside the diagnostic workspace first. It records the stage, input revisions, mode, compiler, architecture and runtime. See `modes.json` for case-sensitive differences in test names, status, assertion counts, exits, listing outcomes and generator checks. Each mode validates listing output against its own fixtures. Expected negative runner controls appear in `runner.log`. Investigate timeouts and crashes in `check.log` and the isolated case reports. The only permitted skip is the documented local symlink limitation and both modes must agree. GitHub retains Debug artifacts separately from Release.

#### AddressSanitizer

Install the Visual Studio C++ AddressSanitizer component. Select **asan** in the manual **Verify the book** workflow or use the following local command.

```powershell
pwsh -NoProfile -File scripts/diagnostics.ps1 -Toolchain msvc -Mode asan
```

ASan uses /MD, embedded symbols and non-incremental linking. Check `asan-control.json` for the isolated negative control. The runner must reject it with the expected sanitizer diagnostic. A missing runtime, build failure, startup error or unsuccessful selected case fails the job. Inspect the log for the recorded stage and the separate `summary.json` when available. Run this additional check before promoting a new library pin. For a local experiment only, add `-UseWorkingTree` to overlay tracked edits under src, include and gen on the pinned base. The report identifies the overlay by file hashes. Repeat without this switch after updating the pin.

The selection covers strings, JSON, containers, memory, callback lifetime, Windows paths, a coroutine handoff and a subprocess. A passing handoff does not establish support for all custom stack transitions. The sanitizer may only see the backing block of a pooled allocation. Keep the full native Debug and Release checks, including lifetime and boundary assertions. Expand the sanitizer selection after verifying stack transitions and child process instrumentation independently. No sanitizer warnings are suppressed.

#### heob on Windows x64

Select **heob** in **Actions → Verify the book → Run workflow** to add separate MinGW-w64 and MSVC jobs. The default is off. Both jobs build [heob](https://github.com/aqpanaciy/heob) with w64devkit from [the pinned commit](scripts/heob.rev) and verify its upstream dwarfstack gitlink. The jobs run independently of ASan and never add files to the book archive.

After the development setup, put the x64 w64devkit bin directory first on PATH, including for the MSVC run. Use PowerShell 7 from the repository root. Start with fresh tool and work directories.

```powershell
$root = "../coost-project/build/heob-$([guid]::NewGuid().ToString('N').Substring(0,8))"
pwsh -NoProfile -File scripts/build-heob.ps1 -Destination "$root/tool"
if ($LASTEXITCODE) { throw 'Tool build failed' }
foreach ($tc in 'mingw','msvc') {
    pwsh -NoProfile -File scripts/diagnostics.ps1 -Toolchain $tc -Mode heob -Work "$root/$tc"
    if ($LASTEXITCODE) { throw "Debug baseline failed for $tc" }
    pwsh -NoProfile -File scripts/check-heob.ps1 -Work "$root/$tc" -Tool "$root/tool"
    if ($LASTEXITCODE) { throw "heob failed for $tc" }
}
```

The first diagnostic step builds the Debug baseline and probes. The second runs the controls and observes each independent test from the same binary in a fresh directory with a 45-second deadline. Read `heob-reports/summary.json` and `results.jsonl` in the work directory or download the `heob-mingw` and `heob-msvc` artifacts. Match the row ID to its TXT and XML files. A controlled leak in `leak.xml` is expected. The `sourceLine` flag records whether the control resolved a function and source line using DWARF or the MSVC PDB. Keep binaries and symbols together. Raw logs remain local under `heob-temp`.

To repeat a case, reuse the tool and baseline directories. Choose a new session name for each run. Omit `-Test` to repeat the whole catalog.

```powershell
$case = (Get-Content "$root/msvc/heob-reports/results.jsonl" | ConvertFrom-Json |
    Where-Object status -eq pass | Select-Object -First 1).name
pwsh -NoProfile -File scripts/check-heob.ps1 -Work "$root/msvc" -Tool "$root/tool" -Session repeat -Test $case
```

The runner preserves program exit codes (`-E0`) and checks heob reports separately (`-l2`). Reachable allocations are counted separately from lost blocks. A diagnostic error, incomplete report, timeout or difference from the baseline fails the check. Child processes are outside the observer. Pool suballocations and custom coroutine stacks limit visibility. Passing this check does not establish full memory coverage.

### Reproduce the editions

Use PowerShell 7.4 or newer. After [setup](scripts/setup.ps1), run these commands from the checkout you want to test. Choose an unused directory outside the repository. The test uses the committed `HEAD`, including its pinned coost revision. Local edits are excluded. The sibling library must contain that commit.

```powershell
$work = (Resolve-Path ../coost-project).Path
$trial = "$work/build/repro-$([guid]::NewGuid())"
./scripts/test-reproducibility.ps1 -Work $trial
./scripts/test-edition-failures.ps1 -Work $trial
```

The first command creates two clean Git checkouts, checks the actual working tree line endings with `git ls-files --eol` (including every SVG), and verifies the pinned fonts and other dependencies. It renders HTML first in the LF copy and PDF first in the CRLF copy. See `lf/eol.txt`, `crlf/eol.txt`, the render logs, `checkouts.json` and `comparison.json` in the trial directory. Keep both copies until the second command finishes. It checks rejection of a missing input, a one-byte edit in each format and a changed SVG fill with a recalculated HTML checksum. The original editions stay intact.

To compare two completed release jobs with two CI artifacts, download both named artifacts from **one** successful Actions run for the same commit. Extract each into its own directory. Each input must have `SHA256SUMS`, `reports/build.json`, `reports/sources.sha256`, `pdf/` and `html/` at the root. Use the `$inputs` and `$id` parameters from the packaging example below.

```powershell
$ci = @{
    CiMingw = "$work/build/ci/matrix-windows-mingw-release-$($id.DocsSha)"
    CiMsvc  = "$work/build/ci/matrix-windows-msvc-release-$($id.DocsSha)"
}
./scripts/compare-editions.ps1 @inputs @ci @id -Report "$work/build/comparison.json"
```

Omit `@ci` to compare just the two local jobs. To compare the line-ending trials directly against both CI results, pass `@ci` to `test-reproducibility.ps1` with a fresh work directory. Repeat the check on the release branch commit and its tag before publishing.

The [comparator](scripts/compare-editions.ps1) checks the expected version, full revisions, build identities and checksums. It compares finished bytes without normalization. A missing input, a stale manifest or any byte difference fails the command. Inspect the JSON even on failure. It records file sizes, SHA-256 values, build tools and the zero-based offset of the first difference per file. Compare PDF metadata hashes, HTML encoding and line endings, embedded SVG hashes in document order, local path indicators, dependency fingerprints and render order. A shorter matching prefix first differs at its end.

The workflow job **Compare PDF and HTML** downloads the two named artifacts from the current run only. It retains `edition-comparison` on success or failure. Packaging also runs the comparison before creating a ZIP and writes `<destination>.comparison.json` alongside the destination. Use `-ComparisonReport` to choose another report path outside the destination. The existing source fingerprint checks still apply to packaging.

### Assemble and verify a release pair

Use PowerShell 7.4 or newer. Run [package.ps1](scripts/package.ps1) from the documentation checkout that supplied the sources, or pass its path as `-SourceRoot`. Supply the **build directories** of the two completed jobs above. Each must contain `SHA256SUMS`, both editions, the reports and `reports/listings/`. Use the same checkout contents and line endings in both jobs and the source directory. Use a new destination directory for each attempt.

```powershell
$work = (Resolve-Path ../coost-project).Path
$inputs = @{
    Mingw = "$work/build/rehearsal/mingw/coost-project/build"
    Msvc  = "$work/build/rehearsal/msvc/coost-project/build"
}
$id = @{
    Version  = (Select-String '^:revnumber: ([0-9.]+) ' docs/ru/book.adoc).Matches[0].Groups[1].Value
    DocsSha  = (git rev-parse HEAD)
    CoostSha = (Get-Content scripts/coost.rev -Raw).Trim()
}
$trial = "$work/build/candidate-$($id.DocsSha)"
./scripts/package.ps1 @inputs @id -Destination $trial -Candidate
./scripts/verify-package.ps1 @id -Candidate -Archive "$trial/coost-docs-$($id.Version)-candidate.zip"
```

Replace the example input paths with your two build directories. Check the version and full Git IDs against the intended release before running the commands. A candidate may include identical local documentation edits. Its filename and `reports/release.json` identify it as a candidate. The library must always be clean. The final mode requires clean documentation sources and unmodified reports from clean builds.

The only accepted skip is the exact Windows 1314 diagnostic for the symbolic link test on both local jobs. For final packaging with this skip, first check both CI logs for a complete pass including that test. Pass the numeric **run ID** from the Actions URL as `-ConfirmedSymlinkRun`. This is your confirmation of the test result. The script uses the public GitHub API to verify the workflow, successful push to main and matching documentation SHA. Offline archive verification checks the recorded reference only. Omit the option for a run without skips.

```powershell
$final = "$work/build/final-$($id.DocsSha)"
$evidence = @{}
# When required, set $evidence.ConfirmedSymlinkRun to the reviewed run ID.
./scripts/package.ps1 @inputs @id -Destination $final @evidence
$archive = "$final/coost-docs-$($id.Version).zip"
./scripts/verify-package.ps1 @id -Archive $archive
```

The packager checks the source fingerprints, both job manifests, compiler targets, expected listing output, generator results, test catalog, statuses and assertion counts by name. Any unexplained difference stops packaging. PDF and HTML must match byte for byte before packaging. The archive contains one copy of each edition, licenses and notices, release metadata and separate compiler reports. Listing records retain the exit status, timeout flag and verification result. Raw process output, scratch paths, binaries and logs stay outside the ZIP. Both summaries retain any skip and its reason.

[verify-package.ps1](scripts/verify-package.ps1) and [package-common.ps1](scripts/package-common.ps1) work together without a checkout, build directory or network. Keep the ZIP and its `.zip.sha256` side by side. Pass the expected version and SHAs from a trusted source. The verifier reads entries without extracting them, derives the allowed file list from the source inventory, checks every internal digest and the external checksum, and validates the reports. Checksums detect corruption. Verify the signed release tag separately for provenance.

Only a verified pair moves into the destination, in one directory rename. No existing directory is replaced. No command uploads files. Compare the edition hashes in `reports/release.json` across builds because ZIP timestamps may differ. After publishing, check the downloaded pair with the [download commands](#download-and-verify-the-book).

Run the [packaging tests](scripts/test-package.ps1) with the same inputs and a fresh scratch directory. The script runs both CLIs as child processes, changes disposable copies, checks diagnostic messages and exit codes and verifies that the original pair survives. It leaves the fixtures and logs in the specified directory.

```powershell
./scripts/test-package.ps1 @inputs @id -Work "$work/tmp/package-$([guid]::NewGuid())"
```

## Independent checks

Run one module or one evidence type after configuring xmake. A filtered run skips the listing sweep and writes case reports to `reports/groups/<group>/`. The `generated` group also refreshes `reports/generator.json`. Evidence filters exclude slow cases. Use `--group=slow` to run those separately.

```powershell
xmake verify --group=strings
xmake verify --group=basics
xmake verify --group=memory
xmake verify --group=containers
xmake verify --group=cli
xmake verify --group=json
xmake verify --group=diagnostics
xmake verify --group=files
xmake verify --group=system
xmake verify --group=encoding
xmake verify --group=random
xmake verify --group=callbacks
xmake verify --group=threads
xmake verify --group=coroutines
xmake verify --group=tasks
xmake verify --group=slow
xmake verify --group=sockets
xmake verify --group=tcp
xmake verify --group=rpc
xmake verify --group=generated
xmake verify --group=tools
xmake verify --group=contract
xmake verify --group=characterization
xmake verify --group=regression
xmake verify-runner
```

The runner discovers named doctest cases and starts each selected case in a fresh process. The working directory and temporary environment point to a unique folder under `../coost-project/tmp/`. The child owns its signal handlers and environment. The default process deadline is 15 seconds. The runner captures both output streams and retains raw XML in the directory recorded in the JSON report.

| Report in `../coost-project/build/reports/` | Interpretation |
| --- | --- |
| `unit-tests.xml` | JUnit with one element per selected case and a separate assertion count |
| `summary.json` | Counts, case names, source files, exit codes, diagnostics and working directories |
| `coverage.csv` | API index with the outcome of each associated check |
| `overloads.csv` | Results for linked declaration/test pairs |
| `scenarios.csv` | Direct results and contextual declarations in the scenario matrix |
| `guide.csv` | Declaration map copied into the reports by the release script after comparing both editions |
| `generator.json` | CLI checks for the schema generator in the main reports directory |
| `coverage.txt` | Reference revision, detected checkout, build toolchain and separate coverage totals |

An empty or entirely skipped selection fails. A skipped case has status `skip`. A known failure (`xfail`) requires exit code 1 and a single failing assertion matching `ExpectedExpression` exactly. An unexpected success (`xpass`), a different failure, an invalid report, a crash or a timeout fails verification. JUnit represents expected failures as skipped and unexpected successes as failures. JSON keeps all outcomes separate.

The runner probes intentionally trigger a wrong expectation, an expected failure, an unexpected success, a skip, an abort and a timeout. They also check isolation and rejection of an empty selection. Their XML describes the deliberate faults. Keep it separate from CI test totals.

## API coverage

The [source index](coverage/api.csv) records a header, signature, book section ID, related listing, test name, evidence type, reference platform, status and rationale. See the [Russian guide and sample API cards](docs/ru/appendices/verification.adoc). The section ID can be appended to the HTML URL after `#`.

The runner compares the inventory with `../coost/include/co/*.h`, checks `gen` separately and validates links to tests, sections and listing files. A `pending` row records a gap. A `mapped` row links evidence to a symbol. Its runtime result is `not-run` when excluded by the current filter.

A header counts once if any linked test passes. A symbol counts only if all its mapped checks pass in the same run. The denominator for symbols is the manually indexed subset, **not an estimate of all public declarations**. For example, the entry for `milo::dtoa` records indirect evidence through `co::dtoa`. The library's own tests and the sibling examples never contribute to these counts.

### Declaration inventory

The [inventory](coverage/inventory.csv) uses stable declaration keys from [coost at c64b156](https://github.com/aqpanaciy/coost/tree/c64b156/include/co) for Windows x64. The update to [0ee31c1](https://github.com/aqpanaciy/coost/commit/0ee31c1245c2f50e2688f0f623693f71553ce4d3) changed three inline comparison bodies in `json.h` and [ad332dd](https://github.com/aqpanaciy/coost/commit/ad332dd9e4c3bb874ee186a33f73a6b70d953aa0) fixed empty pattern searches in `string.h`. [dd7760f](https://github.com/aqpanaciy/coost/commit/dd7760f52268083d7bc876d22e754902f8e3460f) fixed overflow checks in `stou32` and `stou64` in `src/string.cc`. These updates preserved public signatures and header line numbers.

[ee81b29](https://github.com/aqpanaciy/coost/commit/ee81b2939e8af6fc27fab7fe06e2c6fb6829a963) makes `string::npos` constexpr, formats both priority queue adaptors and gives `once_closure` a nontrivial destructor. Rebuild callers together with the library. The inventory keeps the original line keys for joins and updates the affected signatures and decisions. In the new checkout, look up declarations by name and signature in `closure.h` and `stl.h`. The queue overloads at keys 303 and 308 now occupy lines 304 and 309. The one-shot wrapper inherits its callable constructors and bool conversion from `closure`. The inventory records normalized signatures and overloads separately. The runner still reads `coverage/api.csv`. Only rows with a nonempty `Stage` enter the generated guide. Test counts come from the runner.

- Locate an entry by `Source`, `Line` and `Name` in `include/co/` or `gen/`. Multiple values use `|`. Equivalent compiler branches share a row. `cplusplus17` selects the two allocator overloads when `__cplusplus >= 201703L`. MSVC without `/Zc:__cplusplus` selects the legacy signature even in C++17 mode.
- For the Windows declaration count, omit `include`, `generator` and `scenario` kinds, the x86 branch, and decisions `exclude` (implementation details), `alias` (alternate spellings and deduction guides) and `constraint` (deleted operations). Count distinct qualified names separately from signatures.
- `mapped` links to existing evidence. `recheck` flags a skipped case. `required` calls for a documentation and test review, while `defer` records a scope decision. Filter by `Topic` and `Stage` for related entries. A single example can exercise several declarations.
- `ApiLines` refers to one-based lines in [the audited index](https://github.com/aqpanaciy/coost-docs/blob/cbb055b/coverage/api.csv). Use those rows to pair sections, listings and tests. `Book=linked` and `Index=yes` identify an indexed relationship. `Index=family` only locates a related overload. Candidate sections and files are text matches that need review. Blank fields do not establish absence.
- `MinGW` and `MSVC` report the linked cases from [release 0.9.1](https://github.com/aqpanaciy/coost-docs/releases/tag/v0.9.1). `Evidence` distinguishes a direct link, use of a type, indirect behavior, the generator scenario and the absence of `__arch32` on x64. A passing case establishes only the behavior it checks.

### Standalone API probes

These small programs exercise compilation, linkage and capture lifetime outside
the test runner. Use a matching Windows x64 Release build of coost and the
PowerShell environment above. Run the MSVC commands in a Visual Studio x64
developer shell. Compile each variant separately and run only a freshly linked
executable. The examples below build the value variant of the first probe.

```powershell
$bin = "$env:COOST_PROJECT/build/bin"
$dir = New-Item -ItemType Directory -Path "$env:COOST_PROJECT/tmp/probe-$([guid]::NewGuid())"
$src = 'scripts/npos_probe.cc'
$defs = @()
# MinGW-w64
g++ -std=c++17 -O0 -I../coost/include @defs $src "$bin/libco.a" -lws2_32 -lmswsock -ldbghelp -o "$dir/probe.exe"
# Or MSVC
cl /nologo /std:c++17 /EHsc /MD /Od /utf-8 /I../coost/include @defs $src "$bin/co.lib" ws2_32.lib mswsock.lib dbghelp.lib "/Fo:$dir/probe.obj" "/Fe:$dir/probe.exe"
```

Set `$src` to the indicated file. To select a second variant, set `$defs`
to an array such as `@('-DCOOST_DOCS_NPOS_ADDRESS')`. After a successful
build run `& "$dir/probe.exe"` and inspect `$LASTEXITCODE`. The observations
below describe the previous revision `dd7760f` with GCC 16.2.0 and MSVC 19.52.
On `a9f4d39` every variant must build and exit 0 on both compilers.
Run `xmake verify --group=regression` for the permanent checks.

- [npos](scripts/npos_probe.cc) checks the copied value by default (exit 0).
  With `COOST_DOCS_NPOS_ADDRESS`, MinGW-w64 reports an undefined reference
  to `co::string::npos` at link time. MSVC links and exits 0.
- [Queue formatting](scripts/queue_probe.cc) selects `co::priority_queue<int>`
  by default and `std::priority_queue<int>` with `COOST_DOCS_STD_QUEUE`.
  Both compilers reject both variants because the formatter calls `begin()`
  and `end()` on a queue adaptor. To inspect the elements, pop a copy.
- [Capture lifetime](scripts/once_probe.cc) takes one argument per process.
  Run `& "$dir/probe.exe" call`, then repeat with `drop` and `throw`.
  Exit 0 means the captured owner was released. Exit 1 means it survived
  scope exit, as observed for both `drop` and `throw` on the previous revision.

The [string tests](tests/strings/boundaries.cc) compare the address and value
with a [second translation unit](tests/strings/npos.cc). The [queue tests](tests/memory/collections.cc)
check empty, single and repeated elements and the entire remaining pop order.
The [callback tests](tests/concurrency/handoffs.cc) track ownership on scope
exit and exception. The [scheduler test](tests/concurrency/coroutines.cc)
destroys the moved-from wrapper before allowing its task to finish.

### Required API scenarios

[Scenario matrix](coverage/scenarios.csv) defines acceptance criteria for all 494 declarations left without a test link in [the review at e5472fc](https://github.com/aqpanaciy/coost-docs/blob/e5472fc/coverage/review.csv). Each scenario has a stable ID and can span several focused tests. The matrix describes required behavior. Only the test reports establish pass or failure.

- Split `Direct` and `Context` on `|`. Match each number to the **first** source line of every review row with that `Header` and an empty `Test`. Keep the full review key when counting declarations. For example, 397 selects two names in `json.h`, while 16 selects the single `16|98` entry for `co::color` in `print.h`. Each eligible key must occur exactly once across both columns. Use the inventory for signatures and the generated guide for current evidence.
- Exercise every `Direct` entry with its actual argument types or named value. Share input tables across overloads and check at least one observable result for each. Apply boundary cases to every distinct behavior, especially counted and terminated inputs.
- Check `Context` entries through the enclosing scenario. Types and aliases identify the values under test. Exercise lifetime through scope exit and create iterators and sentinels through their owners. Avoid direct construction from internal pointers. Keep these relationships separate from exact test mappings. The `ContextBasis` column records what the enclosing test observes and why the declaration has no independent result.
- Use independent expected values. Record revision-specific results as characterizations and defects as regressions with the intended behavior. For JSON containing U+0000, check encoded bytes as well as decoded values. A round trip through one parser can hide invalid output.
- Verify on Windows x64 with MinGW-w64 and MSVC. Select allocator overloads by the actual value of `__cplusplus`. Values of at least `201703L` select `mem.h:385,388`. Lower values select line 390, including MSVC without `/Zc:__cplusplus`. Require evidence for each branch in a build that compiles it. Both branches use line 395.
- Isolate process-wide changes, filesystem fixtures, fatal diagnostics and potentially blocking probes in child processes with deadlines. Synchronize workers explicitly, join them before releasing shared state and distinguish timeouts from expected failures. Use only loopback, bound I/O below the child deadline and close both endpoints.
- Check existing assertions before adding tests. A scenario can reuse an existing test if the actual overload, inputs and observable result match. Add confirmed links to both coverage maps only after checking the relevant assertions.

| Scope of the review | Scenarios | Direct | Context | Declarations |
|---|---:|---:|---:|---:|
| Strings, JSON and files | 48 | 271 | 19 | 290 |
| Memory and containers (`mem`, `stl`, `clist`) | 15 | 42 | 5 | 47 |
| Concurrency (`atomic`, `closure`, `co`, `thread`, `tasked`) | 13 | 43 | 13 | 56 |
| Networking (`sock`, `tcp`, `rpc`) | 13 | 27 | 14 | 41 |
| Configuration and diagnostics (`flag`, `log`, `print`, `benchmark`) | 6 | 32 | 2 | 34 |
| System utilities (`path`, `os`, `error`, `time`) | 12 | 24 | 2 | 26 |
| **Total** | **107** | **439** | **55** | **494** |

The matrix covers the 494 remaining review entries, not the entire public API. The runner expands it into `reports/scenarios.csv` (or the selected group directory). Filter by `Scenario`. Each `Direct` row carries a linked test, its actual result and the acceptance criteria. One declaration can have multiple rows. A `Context` row has a rationale in `Basis` and empty `Test` and `Result` fields. Count declarations with the full case-sensitive triple, including both names on JSON line 397. A filtered run keeps `not-run` for tests outside the selection. Compare the two release reports to cover both allocator branches.

The release script rejects missing direct results and requires identical PDF and HTML declaration maps. It includes `reports/guide.csv` and `reports/scenarios.csv` in the checksums and CI artifacts. Check the full summary separately for skips, especially the Windows symbolic link test. Use `xmake verify --group=regression` to recheck fixed defects. See the limitations appendix for cases where a passing characterization documents a restriction.

### Guide coverage

[Guide routes](coverage/guide.csv) assign inclusive source line ranges from the inventory to a book section and a related example. The first line in `Line` selects the range. Review the ranges when changing the pinned library revision. The renderer rejects overlaps, empty ranges and missing assignments for entries with a nonempty `Stage`.

Run `xmake docs-html` or `xmake docs-pdf` to generate `guide.csv` alongside the edition. Filter by `Header` and `Line`, then follow `Section` as an HTML fragment. The [overload map](coverage/overloads.csv) binds reviewed declarations to individual tests in [the API index](coverage/api.csv). Match these keys and the test name in `reports/overloads.csv` for the outcome of the current run. A mapping alone does not establish a pass. Check `__cplusplus` in `reports/coverage.txt`. The overload report marks allocator signatures excluded by that build as `not-applicable`, even when the shared test passes. The generated `guide.csv` distinguishes 810 mapped declarations from 55 contextual entries (`Evidence=context`). Follow `Scenario` to the report and read `ContextBasis` for the scope of indirect checks. Contextual entries have no overload result. The remaining entries describe 55 deleted operations, 21 aliases or deduction guides, three generator CLI cases and one privilege-dependent recheck. The renderer rejects unreviewed declarations. For the symbolic link recheck, inspect the actual Windows privilege and test result.

[Declaration review](coverage/review.csv) records the 558 entries that were pending at [c68ed82](https://github.com/aqpanaciy/coost-docs/commit/c68ed82). Join on the case-sensitive triple `Header`, `Line`, `Symbol`. The two names at `json.h:397` share a line. Use the generated guide for current status.

- `mapped` identifies an observable assertion in the named test. `Source` points to a representative call, child program, helper or owner whose destruction is checked. Several overloads can share one test.
- `use` identifies a reference in a test or its support code without a separate assertion for that declaration. `example` identifies a reference in a listing or service. Neither counts as a mapping.
- Other entries are grouped by what needs review. `operation` covers functions and constructors, `lifetime` covers destructors, `declaration` covers types and imports, `value` covers fields and constants, and `macro` covers macros. An empty source means no location was selected. Implicit calls, template instantiations and compiler-specific branches can escape a source scan.

The historical inventory, review and current maps have different scopes. The inventory includes 336 implementation exclusions and five deferrals outside the guide. They cover positive x86 detection, three epoll registrations or removals, and daily recurrence. The API index records the narrower Windows checks. IOCP deletion calls leave a pending read intact. On the pinned Linux implementation use only one registration per socket. Keep their reasons separate from the 55 contextual entries. A successful header or symbol count does not establish coverage of deferred behavior.

The review used Clang 23.1.3 with C++17 and Windows x64 headers to resolve references, followed by inspection of the assertions, child processes and MinGW-w64 object symbols for string comparisons. It does not measure runtime coverage. Keep the two allocator branches separate when comparing MinGW-w64 and MSVC.

See the [verification appendix](docs/ru/appendices/verification.adoc) for reproducible edge cases. Run `xmake verify --group=generated` to check a missing input, five freshly generated field types and both compiled schemas. The CLI results go to `reports/generator.json`. The [second schema](schema/records.proto) uses `-std` and exercises nested values, arrays and default literals. Run `pwsh -File scripts/verify-gen.ps1 -Toolchain msvc` for a disposable incremental MSVC build. Omitting the toolchain selects MinGW-w64.

### Reassess deferred and contextual declarations

[The decision map](coverage/reassessment.csv) assigns one method to each of the five remaining deferred and 55 contextual declarations. The 68 declarations promoted since v1.1.0 cover strings, styles, the allocator protocol, container output and socket events. For Windows connect and UDP event constructors the direct evidence checks availability at compile time. Exercise the corresponding operations through the public socket functions. The allocator tests include 14 compile-time checks of declarations. Read the static assertions separately from the runtime results. Join `Header`, `Line` and `Symbol` to `Header`, `Line` and `Name` in [the inventory](coverage/inventory.csv) for the exact signature. Preserve case, compound line keys and both declarations on a shared line. Apply [transfers](coverage/transfers.csv) only when locating current source. A new declaration needs its own review.

* **direct** requires a runtime observation against the row's independent oracle. Select the declared operand types in the given order, disambiguate overloads with typed pointers where possible and check the result type. For unordered output, check delimiters, multiplicity and membership without relying on iteration order.
* **compile** uses C++17 type checks and exact signatures. Check the allocator members themselves before relying on traits that can supply defaults. A successful type check says nothing about runtime behavior.
* **context** names the owner and an existing test of a direct operation in the same [scenario](coverage/scenarios.csv). Read its `ContextBasis` for the action and observable effect. Stage 32 rechecks this evidence without awarding another overload result.
* **defer** records the impact and a condition for revisiting the runtime contract. The signature can still be checked. The same fields describe a partial platform limitation where applicable.

Stages 25–27 own strings and styles, allocation and containers, and platform operations respectively. P1 checks come first within a stage. P2 checks still need a result or a documented limitation. The map records decisions, never passes. When promoting a declaration, update the inventory, guide, evidence and decision map together.

Use Release and Debug with MinGW-w64 and MSVC on Windows x64, then GCC and Clang on Linux x86-64 for applicable checks. `portable` uses the ordinary runner, `filesystem` a private directory and `child` a bounded subprocess. For `loopback` use local peers, scheduler context for coroutine APIs, readiness signals and a process deadline. `epoll` is Linux-only and `iocp` Windows-only. Windows event removal has no observable deregistration contract. Never construct private completion records. `clock` requires the isolated environment described in the row.

Before adding tests, inspect the existing allocator lifetime counters in `tests/memory/container_api.cc` and architecture checks in `tests/basics/basics.cc`. Reuse assertions that meet the oracle and add exact links only after verification.

### Check declaration consistency

Both release jobs run [the consistency audit](scripts/check_consistency.py) before testing and again after rendering. The first pass matches the compiled test catalog, tagged includes, guide routes, signatures, reviewed decisions and scenario roles. The second pass checks the checkout and build identity, actual results and both editions. It verifies HTML index labels and targets, compares the generated indices and validates PDF named links against page destinations using the locked [PDF reader](scripts/pdf_links.rb). A wrapped PDF link may have several annotations.

The workflow retains `reports/consistency.json` in each Windows Release artifact. Read `status` first. Only `passed` denotes a complete audit. Each impact lists the historical key, current source line, reason, target, chapter anchors, tagged listings, tests, results and review action. The catalog and PDF link counts are job diagnostics. The public ZIP keeps its existing report format. The overload report now includes the reviewed signature.

- **Identity.** Join by the exact header, full historical line key and case-sensitive name. Match the signature before assigning a test. Preserve `operator()`, `operator==` and both names at `json.h:397`. Use the first line only to expand ranges and scenario selectors. [Transfers](coverage/transfers.csv) describe moves, inherited and implicit members, merged internal overloads and new regression evidence. A move never renumbers the original map.
- **Provenance.** [The snapshot](coverage/provenance.json) identifies the original inventory revision, the signed 1.0.0 baseline and the reviewed coost pin. Baseline fingerprints cover sorted key arrays serialized as compact ASCII JSON. Filter out the explicitly listed post-baseline tests for that comparison. Source fingerprints use SHA-256 after CRLF-to-LF conversion. Review a new pin with [the revision comparison](#compare-coost-revisions) before changing any fingerprints. Reconcile each changed name and both sides of ambiguous matches. Add evidence or a reasoned decision, update transfers and keep the original keys. Do not copy new digests over unexplained mismatches.
- **Accounting.** Header, selected name, declaration and scenario counts have different denominators. Generator contracts are separate. Direct links require results on the applicable profile. Context requires a reason and earns no separate pass. Constraints, aliases, exclusions and deferrals retain their reasons. A skip, missing result, expected failure or unexpected pass never satisfies a mandatory direct check. The documented Windows 1314 exception remains visible outside mandatory scenarios. Only the inactive allocator branch is inapplicable among the current mandatory links.

To verify a pin update locally, keep the full comparison tree for the baseline coost SHA and the new pin. Run the following in a completed job checkout with the same toolchain and build directory. The explicit comparison also checks transfer locations against the ASTs. CI uses the reviewed snapshot without installing LLVM or downloading history.

```powershell
$build = (Resolve-Path ../coost-project/build).Path
$docs = git rev-parse HEAD
# Set $trial to the comparison directory and select mingw or msvc.
python -B scripts/check_consistency.py $build $docs mingw --delta "$trial/report.json"
python -B scripts/test_consistency.py $build
```

### Resolve the agent pilot

See the [agent data model](agent/README.md) for record schemas, identity
rules, evidence scope and offline fixture checks.

[The pilot selection](coverage/pilot.csv) groups inventory coordinates by task.
Use the matching coost checkout and the reports from the verified, unpacked
v1.2.0 release. Run from the repository root with `$release` set to the
unpacked directory.

```powershell
python -B scripts/check_pilot.py "$release/reports/mingw"
python -B scripts/check_pilot.py "$release/reports/msvc"
```

The CSV output lists each selected signature, book sections, listings and
passing test references. Inventory line numbers belong to the snapshot.
Consult [transfers](coverage/transfers.csv) before locating a declaration in
a newer header. A passing linked test covers its assertions only. The output
does not certify a complete recipe or count a selection as a published card.

### Compare coost revisions

This optional maintainer check reads two **trusted** commits from the sibling Git object database. It writes isolated source trees and diagnostics to a new directory. No checkout, network fetch, edit to the registry or change to the pinned SHA is required. Use an x64 Visual Studio developer PowerShell with `cl`, w64devkit `g++`, Git supporting `cat-file --batch -Z` and Python 3.14 available. Set `LLVM_BIN` to the absolute WinLibs x64 UCRT LLVM 23.1.3 bin directory containing `clang++.exe` and `libclang.dll`. Keep the matching Clang resource directory and MinGW headers installed. The optional [analysis tools](THIRD-PARTY-NOTICES.md) are independent of normal builds.

```powershell
$project = (Resolve-Path ../coost-project).Path
$env:TEMP = $env:TMP = "$project/tmp"
New-Item -ItemType Directory -Force $env:TEMP | Out-Null
# Install the bindings once.
python -m pip install --only-binary=:all: --no-deps --no-cache-dir --target "$project/api-tools" clang==21.1.7
$old = git -C ../coost rev-parse 'dd7760f^{commit}'
$new = (Get-Content scripts/coost.rev -Raw).Trim()
$trial = "$project/build/api-$([guid]::NewGuid())"
python -B scripts/api_diff.py $old $new $trial
Get-Content "$trial/summary.txt"
python -B scripts/test_api_diff.py "$trial-tests"
```

Supply full lowercase 40-digit commit IDs. The self-test creates synthetic commits only inside its fixture repository. It also needs the pinned commit and the history from `c64b156` to `dd7760f`. An unavailable commit, incomplete compiler profile, unsupported include file or parsing error produces a nonzero exit and an `incomplete` report. A successful comparison can contain changes. Inspect `report.json`, `summary.txt` and the per-side, per-profile `declarations.json`. These local files can contain source excerpts and machine paths. Keep them out of release archives.

- **Scope.** Check all `include/co/**/*.h` files together in sorted order, including top-level headers. GCC and MSVC syntax-check the original headers in x64 C++17 Release mode. The native preprocessors select conditional branches in disposable copies. libclang reads those branches with the corresponding target. The report retains commands, selected macro values, conditions, versions and diagnostics. In particular, MSVC without `/Zc:__cplusplus` selects the legacy allocator branch despite `_MSVC_LANG=201703L`.
- **Matching.** Compare case-sensitive qualified names and declaration kinds within each profile. Retain template parameters, operators, aliases, enum members, variables, macro definitions, defaults, access and qualifiers. Cancel identical declarations first, then match unique signatures or types. A sole remaining pair is a change candidate. Ambiguous overload sets retain both lists. A header change is a move candidate. Line numbers locate evidence only. A body hash difference flags implementation review, including edits to comments or formatting inside a body.
- **Triage.** Start with `files`, `implementationReview` and `reviewHeaders`. Inspect changed source files, inactive branches, macro expansions, inherited members, friends, anonymous scopes and each profile's `manual` entries. These are declaration candidates, including private and internal members. Clang types describe its target model. Parameter names, constructor initializers and spelling changes can require review. The family links in `registryCandidates` point to existing decisions, sections, listings and tests. Confirm individual overloads manually before updating coverage. An empty diff cannot establish ABI or behavioral compatibility.
- **Generator.** Review `gen/` changes separately via `generatorReview` and the `gen` rows of the inventory. Check help, one or more input schemas, `-std`, generated header names, diagnostics and fresh output in a clean directory. Run the independent generator check for changes to grammar, JSON conversion or RPC output. These CLI contracts are outside the header totals.

## Runnable listings

After `xmake verify`, run any listing separately. For help choosing between related calls, see the [overload guide](docs/ru/chapters/guide.adoc). The runner compares both streams against [expected output](tests/process-output.json) after exit for every listing and the printing and static lifetime tests. It normalizes CRLF to LF and checks trailing newlines. A direct executable run omits these parent-process checks. The table shows separate lines with line breaks. Output goes to stderr except for the static lifetime example, which uses stdout.

| PowerShell command | Expected output | Independent tests |
| --- | --- | --- |
| `xmake run hello_example` | `items=3`<br>`ready` | [Console output](tests/basics/basics.cc) |
| `xmake run types_example` | `size_t=64 count=42` | [Widths and architecture](tests/basics/basics.cc) |
| `xmake run buffer_example` | `bytes=512 prefix=CO` | [Allocation and alignment](tests/memory/memory.cc) |
| `xmake run transfer_base_example` | `cost=12 owners=2` | [Ownership across a base conversion](tests/memory/owners.cc) |
| `xmake run owners_example` | `value=7 owners=1` | [Owner lifetime](tests/memory/memory.cc) |
| `xmake run static_lifetime_example` | `leaving main`<br>`destroyed` | [Process exit](tests/memory/memory.cc) |
| `xmake run slot_example` | `7 -> 9` | [Allocator traits and object lifetime](tests/memory/allocator_protocol.cc) |
| `xmake run render_values_example` | `[2,1,2] {1,2} {1:7,2:8}` | [Container output and order](tests/memory/container_output.cc) |
| `xmake run containers_example` | `2=1 4=2` | [Deque and map](tests/containers/containers.cc) |
| `xmake run intrusive_example` | `1`<br>`3` | [Intrusive list](tests/containers/containers.cc) |
| `xmake run cleanup_example` | `CBA/BA` | [Scope exit](tests/memory/memory.cc) |
| `xmake run binary_example` | `AB size=4 C@3` | [Embedded zeros](tests/strings/append.cc) |
| `xmake run append_example` | `Hello, coost!` | [Storage and constructors](tests/strings/storage.cc) |
| `xmake run storage_example` | `ID42 / XD42` | [Copy, move and growth](tests/strings/storage.cc) |
| `xmake run self_append_example` | `ABCDEFCDEF / ABCDEFCDEF` | [Suffixes with and without growth](tests/strings/self_append.cc) |
| `xmake run search_example` | `offset=8 route=prod/api/dev` | [Search and replacement](tests/strings/search.cc) |
| `xmake run byte_search_example` | `prefix=0 full=3 offset=3` | [Counted patterns and byte searches](tests/strings/byte_search.cc) |
| `xmake run binary_key_example` | `bytes=6 keys=2 id=7` | [Binary keys and stream output](tests/strings/value_ops.cc) · [Storage and ownership](tests/strings/buffer_ops.cc) |
| `xmake run read_limit_example` | `limit=4294967295` | [Numbers and formatting](tests/strings/numbers.cc) · [String transformations](tests/strings/editing.cc) |
| `xmake run format_example` | `id=7 value=1.23 raw=3.125` | [Spelling and numerical accuracy](tests/strings/format.cc) |
| `xmake run options_example` | `limit=4 inputs=0` | [Flags and precedence](tests/system/application.cc) |
| `xmake run document_example` | `first=7 note=true` | [JSON types and syntax](tests/system/application.cc) |
| `xmake run json_bytes_example` | `bytes=3 json="A\u0000B"` | [Embedded NUL comparisons and control byte escaping](tests/system/json_strings.cc) |
| `xmake run journal_example` | `warning delivered` | [Severity and flush](tests/system/application.cc) |
| `xmake run path_prefix_example` | `cache// \| cache \| .csv` | [Counted paths](tests/system/path_text.cc) |
| `xmake run disk_example` | `bytes=3` | [File lifecycle](tests/system/platform.cc) |
| `xmake run file_owner_example` | `file=item.bin tail=CD` | [File and directory ownership, cursor and iteration](tests/system/file_owners.cc) |
| `xmake run move_file_example` | `moved=record.bin bytes=3` | [UTF-8 paths, file metadata, recursive creation and moves](tests/system/file_paths.cc) |
| `xmake run write_bytes_example` | `writes=1/3/3/1 bytes=8` | [File write overloads and empty inputs](tests/system/file_write.cc) |
| `xmake run clock_readings_example` | `calendar and timer ready` | [Clocks and process state](tests/system/platform.cc) |
| `xmake run wire_example` | `AAABAg== -> 258` | [Wire bytes and Base64](tests/system/vectors.cc) |
| `xmake run digests_example` | `32/64 bytes=8` | [Hash vectors](tests/system/vectors.cc) |
| `xmake run samples_example` | `first=16385 length=12` | [Seeds and bounds](tests/system/vectors.cc) |
| `xmake run callbacks_example` | `sum=7` | [Binding and lifetime](tests/concurrency/threads.cc) |
| `xmake run workers_example` | `old=1 count=5` | [Events and atomic operations](tests/concurrency/threads.cc) |
| `xmake run shared_count_example` | `total=120` | [Shared completion count after a move](tests/concurrency/coroutines.cc) |
| `xmake run mailbox_example` | `value=17` | [Message delivery](tests/concurrency/coroutines.cc) |
| `xmake run switching_example` | `resume=true timer=true` | [Wake-up and timeout](tests/concurrency/coroutines.cc) |
| `xmake run reuse_example` | `reused=19` | [Resource lifetime](tests/concurrency/coroutines.cc) |
| `xmake run scheduled_example` | `completed=true` | [Timed callbacks and stop](tests/concurrency/tasks.cc) |
| `xmake run sessions_example` | `first=closed copy=B` | [Independent TCP sessions and partial reads](tests/network/tcp.cc) |
| `xmake run frames_example` | `frame=hello` | [TCP frames, EOF and timeout](tests/network/sockets.cc) |
| `xmake run packets_example` | `sizes=3/1` | [UDP messages and sender](tests/network/sockets.cc) |
| `xmake run echo_example` | `echo=X stopped` | [Clients and shutdown](tests/network/tcp.cc) |
| `xmake run manual_example` | `bytes=5` | [Manual registration and failure](tests/network/rpc.cc) |
| `xmake run orders_example` | `amount=21 error=invalid item` | [Generated service and restart](tests/network/rpc.cc) |

### Operation and overload examples

Each command below runs a separate C++17 program. The output fixtures check stderr and require empty stdout. The file examples use temporary directories and remove the entries they create.

| Command | Expected output | Source |
| --- | --- | --- |
| `xmake run bounds_example` | `aligned=16` | [bounds.cc](snippets/guide/bounds.cc) |
| `xmake run transfer_example` | `value=9 owners=2` | [transfer.cc](snippets/guide/transfer.cc) |
| `xmake run splice_example` | `nodes=2` | [splice.cc](snippets/guide/splice.cc) |
| `xmake run keys_example` | `keys=1 top=8 order=[8,2]` | [keys.cc](snippets/guide/keys.cc) |
| `xmake run tokens_example` | `port=8080` | [tokens.cc](snippets/guide/tokens.cc) |
| `xmake run tailroom_example` | `bytes=5` | [tailroom.cc](snippets/guide/tailroom.cc) |
| `xmake run snapshot_example` | `original=2 copy=3` | [snapshot.cc](snippets/guide/snapshot.cc) |
| `xmake run members_example` | `sum=7` | [members.cc](snippets/guide/members.cc) |
| `xmake run json_path_example` | `ids=[null,null,7] source=null` | [Path creation and ownership transfer](snippets/guide/json_path.cc) · [Independent tests](tests/json/tree.cc) |
| `xmake run mask_example` | `old=1 new=4` | [mask.cc](snippets/guide/mask.cc) |
| `xmake run signal_copy_example` | `value=42` | [signal_copy.cc](snippets/guide/signal_copy.cc) |
| `xmake run chunks_example` | `digest bytes=32` | [chunks.cc](snippets/guide/chunks.cc) |
| `xmake run parts_example` | `base=log.txt ext=.txt` | [parts.cc](snippets/guide/parts.cc) |
| `xmake run offset_example` | `slice=BC` | [offset.cc](snippets/guide/offset.cc) |
| `xmake run readiness_example` | `received=A` | [Windows loopback readiness and deadlines](tests/network/sockets.cc) |
| `xmake run endpoint_example` | `valid=true connected=false` | [endpoint.cc](snippets/guide/endpoint.cc) |
| `xmake run palette_example` | `job failed ok retry queued hold idle done` | [Style tags and redirected text](tests/system/diagnostics.cc) |
| `xmake run flush_line_example` | `ready` | [flush_line.cc](snippets/guide/flush_line.cc) |
| `xmake run version_flag_example` | `batch=7` | [version_flag.cc](snippets/guide/version_flag.cc) |
| `xmake run version_flag_example --version` | `1.0` | [Version and visibility](tests/system/configuration.cc) |
| `xmake run elapsed_example` | `timer ready` | [elapsed.cc](snippets/guide/elapsed.cc) |
| `xmake run guard_value_example` | `limit=5` | [guard_value.cc](snippets/guide/guard_value.cc) |
| `xmake run once_example` | `calls=3` | [once.cc](snippets/guide/once.cc) |
| `xmake run gate_example` | `reset=true` | [gate.cc](snippets/guide/gate.cc) |
| `xmake run b64bytes_example` | `encoded=QQBC` | [b64bytes.cc](snippets/guide/b64bytes.cc) |
| `xmake run fields_example` | `count=3 last=B` | [fields.cc](snippets/guide/fields.cc) |
| `xmake run entries_example` | `entries=1` | [entries.cc](snippets/guide/entries.cc) |
| `xmake run pageblock_example` | `zero=true` | [pageblock.cc](snippets/guide/pageblock.cc) |
| `xmake run typed_output_example` | `A:A:65` | [Exact byte, pointer and decimal overloads](tests/strings/typed_output.cc) |
| `xmake run mixed_example` | `before=true bytes=6` | [Mixed string operands](tests/strings/mixed.cc) |
| `xmake run bright_example` | `RGYBMC` twice, with styles on supported terminals | [Bright tags and plain file output](tests/system/diagnostics.cc) |
| `xmake run wordkey_example` | `items=1` | [wordkey.cc](snippets/guide/wordkey.cc) |

### Developer tools

Build the programs with `xmake build`. Run `xmake verify --group=tools` for the five independent checks in [programs.cc](tests/tools/programs.cc). The native runner stays in its own executable. Exit codes below refer to the program itself.

| Command | Expected result |
| --- | --- |
| `xmake run checks_example` | Both groups, `Nice! All tests passed!`, exit 0 |
| `xmake run checks_example -packet` | Only packet, `EXPECT_EQ(bytes, 3) passed`, exit 0 |
| `xmake run checks_example -packet -inject` | Intentional failure in length, `EXPECT_EQ(bytes, 3) failed: 2 vs 3`, exit 1 |
| `xmake run assembly_example` | `verified id=42`, then append and stream with ns/iter, iters/s and speedup, exit 0 |

Use an anchored `ErrPattern` in the output fixtures only for variable stderr such as timings. The child tests also check individual diagnostics and table cells. Do not compare measured speeds to a threshold.

The [reference appendix](docs/ru/appendices/reference.adoc) links to the examples. Each render generates the alphabetical index from [api.csv](coverage/api.csv) and validates the three header tables against [scope.csv](coverage/scope.csv). Keep one scope note per header plus gen, in display order. Update the split and captions when the public inventory changes.

### Loopback and generated RPC

The [Windows loopback harness](snippets/network/local.h) uses one scheduler and an 11-second deadline. It asks Winsock for ephemeral ports on `127.0.0.1` or `::1`. Higher-level servers must bind again after the temporary socket closes. A competing bind can still fail the run. Keep IPv6 loopback enabled.

The IPv6 regression calls `stop()` directly after all three clients disconnect. Windows with coost `9f4986a` previously hung there. Run `./scripts/ipv6-stop.ps1` for isolated IPv4 and IPv6 probes. Add `-IncludeWildcard` only when brief listeners on all interfaces are appropriate. The wildcard probes connect locally and close accepted sockets without exchanging data. Each process has six seconds. See `build/reports/native-stop/result.json` under `../coost-project` for addresses, logs, exit codes and timeout flags.

The [schema](schema/orders.proto) uses coost's own syntax. The `order_header` target builds `gen`, tracks changes to the tool and schema, and creates `../coost-project/build/generated/orders.h` before compiling either consumer. From the configured shell, run the following commands.

```powershell
xmake build -j 6 orders_example
xmake run orders_example schema/prices.conf
xmake run orders_example schema/prices.conf -p=13
pwsh -File scripts/verify-gen.ps1
```

The configuration sets the price to 11 and the CLI overrides it with 13. Expect `amount=33` and `amount=39` respectively, both followed by `error=invalid item` for the second request. Unfiltered verification checks both runs and their logs. The generator script uses a clean export of the local library HEAD and a fresh copy of the documentation sources in `../coost-project/tmp/`. It verifies both the initial build and incremental regeneration after changing the field type in the copy. Run it in a child shell with `pwsh -File scripts/verify-gen.ps1` to keep the current shell environment unchanged.

### Concurrency and timing

The fast run (`xmake verify`) includes immediate tasks. Periodic, delayed and local calendar checks run separately with `xmake verify --group=slow`. Use `xmake check-all` to include all four in the main report and render the book. The calendar tests target a local time four seconds ahead and allow scheduling jitter. The daily task test covers the first firing and capture release on stop. A second due date needs a separate clock fixture. Clock changes can affect this check.

Each coroutine scenario runs in fresh processes with one and four schedulers. Use a host exposing at least four logical CPUs. The tests check the actual scheduler count after flag parsing. The mailbox combines a queue, mutex and event because this coost revision has no public channel type. Tests compare all 64 message IDs and verify timer wake-up and resource reuse independently.

On timeout, inspect `Detail` and `Directory` in `summary.json` for the case parameters, flushed checkpoints and working directory. Reproduce a scenario through the isolated runner. Running the entire native test binary directly shares the global scheduler between cases.

### Windows process checks

Run `xmake run options_example -n=6 in.dat out.dat` for `limit=6 inputs=2`. The [CLI tests](tests/system/application.cc) use fresh processes and private configuration files. The [process tests](tests/system/process.cc) start [system_probe](scripts/system_probe.cc) with a seven-second deadline to check early CLI termination and fatal diagnostics. Use the runner to isolate these checks. Running the probe directly can intentionally abort the process and write crash logs.

The [platform tests](tests/system/platform.cc) also run a fixed local command and temporarily change a signal handler. The symbolic link test uses `FindFirstFileW` to check the reparse attribute and the `IO_REPARSE_TAG_SYMLINK` tag on both compilers. Only Windows error 1314 during symbolic link creation is reported as a privilege-related skip. Other link failures fail the test. See the JSON and JUnit reports for the reason.


## Reading and contributing

See [AGENTS.md](AGENTS.md) for the chapter template and testing conventions.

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

To check diagnostics, work in a disposable copy. In the first chapter replace the `licensing` target of the last cross-reference with `missing-id`, then run `xmake docs-html`. Expect a nonzero exit and an invalid reference diagnostic. Restore the source and repeat with a missing tag or file. The unchanged chapter must build successfully.

Each C++ file under `snippets/` defines a target named after its unique file stem with the suffix `_example`. Add its output to `tests/process-output.json`. Add further test sources under `tests/`. Keep the single doctest entry point in `tests/main.cc`.
