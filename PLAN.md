# Plan — `Rembgcpp` Windows port + rename + `rmbg2`

Track progress in **[CHECKLIST.md](CHECKLIST.md)**. Commits follow **[GIT_COMMIT_POLICY.md](GIT_COMMIT_POLICY.md)**. Analysis in **[ANALYSIS.md](ANALYSIS.md)**. Outcome in **EXECUTION-REPORT.md**.

## 0. Invariants (hard rules)

- **Subfolder only**: everything inside `F:\Work\AI\TestProjects\Rembgcpp`. Working dir set there.
- **No downloads/adds/deletes outside**: no system installs, no `winget/choco/pip-system/npm-g`, no `git clone` elsewhere, no writes outside; `TMP/TEMP/TMPDIR`, `PIP_CACHE_DIR`, git temp, CMake `build*`, `dist`, `third_party`, `.venv`, `.tmp`, outputs all inside; no `rm` outside; don't touch system dirs/settings. Pre-installed tools used read-only.
- **Rename**: `bg-remover`→`Rembgcpp` (project, binary, source, build, docs); keep upstream attribution + MIT.
- **Add `rmbg2`.** Don't claim unverified accuracy/weights.
- **Don't break Linux/macOS** (keep Makefile/Docker/conditional code); **don't break CLI contract**.
- **Commit policy** honored; small, reversible, honest commits; nothing outside folder committed; no secrets.

## 1. Phases

### Phase A — Analyze (done)
1. Fetch upstream into subfolder (no outside writes); inspect tree, `src`, `Makefile`, README/INTEGRATION/FORKING, Dockerfiles, `build.yml`, git log/tags. 
2. Determine language/build/CLI/model contract. Identify Windows blockers. 
3. Determine environment (compilers, VS, libs, network). 
4. Research `rmbg2` (find real artifacts; no public ONNX named `rmbg2`). 
5. Write `ANALYSIS.md`.

### Phase B — Rename (`bg-remover`→`Rembgcpp`)
1. `git mv src/bg-remover.cpp src/rembg.cpp`.
2. Source strings: `Usage`, `--help`, errors, `Ort::Env("Rembgcpp")`, success msg, no emoji; `WITH_ML` text.
3. `Makefile` `BINARY/SOURCE/OUTPUT`/docker/`clean`/`windows`; `CMakeLists project(Rembgcpp)`; outputs `Rembgcpp-*`; `Rembgcpp.exe`.
4. `Dockerfile.ubuntu*`: source path, output, image; keep Linux; C++17.
5. `.github/workflows/build.yml`: rename + keep Linux/macOS + add Windows; rename release assets; `--list-models`,`rmbg2`.
6. Docs `README/INTEGRATION/FORKING` rename; preserve upstream `artisan-build/bg-remover` attribution + MIT.

### Phase C — Windows port (source)
1. `NOMINMAX`,`WIN32_LEAN_AND_MEAN`,`_CRT_SECURE_NO_WARNINGS`,`_WIN32_WINNT`; `<windows.h>`,`<io.h>`,`<fcntl.h>`.
2. `_setmode(_O_BINARY)` stdin/stdout piping on Windows.
3. **`ORTCHAR_T` + UTF-8→UTF-16 `toOrtPath`**; `MultiByteToWideChar`; `Ort::Session(env, wpath.c_str(),…)`.
4. `__has_include` guards; `onnxruntime/` vs flat headers; `#ifdef WITH_ML`.
5. `std::max/min`; clamped rect; casts; `/std:c++17`,`/EHsc`,`/utf-8`; no emoji; `std::filesystem`; exe-dir model discovery (`GetModuleFileNameA` Windows; `/proc/self/exe` Linux).
6. Cross-platform `resolveModelPath` + `REMBGCPP_MODEL_DIR`.

### Phase D — `rmbg2`
1. `modelRegistry()`; `isnet-general-use` + **`rmbg2`**; `findModelPreset`; `looksLikePath`; `resolveModelPath`; `--list-models`; help text.
2. `rmbg2`→`rmbg2.onnx`; not bundled; note `briaai/RMBG-3.0` diffusers→ONNX conversion; normalization `0.5/1.0` default + `--mean/--std`, **accuracy unverified**; license; `docs/MODELS.md`.
3. **Synthetic test fixture** `tests/fixtures/rmbg2.onnx` (labeled; not weights).

### Phase E — Windows build + executable
1. **`scripts/fetch-windows-deps.ps1`**: download INSIDE repo; OpenCV 4.10.0 win; ONNX Runtime 1.19.2 **NuGet**; temp inside; no system install. (microsoft/onnxruntime GH 404 fallback.)
2. **`build-windows.bat`**: VsDevCmd auto-detect; temp inside; `cl /std:c++17 /O2 /EHsc /W3 /DWITH_ML /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0A00 /utf-8`; include/lib; stage `dist\Rembgcpp-windows-x64\`; copy `opencv_world4100.dll`,`onnxruntime*.dll`,MSVC runtime; `models\`; LICENSE/README.
3. **`CMakeLists.txt`**: C++17, MSVC flags, `find_package(OpenCV)`, ONNX Runtime, `WITH_ML`, POST_BUILD DLL copy, install.
4. Keep Makefile Linux/macOS + `windows`; rename Docker; CI Windows job.

### Phase F — Verify / execute
1. Build raw `cl` (VsDevCmd) → `Rembgcpp.exe`. 
2. Build CMake+Ninja. 
3. Run `--help`, `--list-models`. 
4. Run `--grabcut` on `tests/fixtures/sample.png`. 
5. Run ML `--model rmbg2` with `REMBGCPP_MODEL_DIR=tests/fixtures`. 
6. Verify outputs **PNG RGBA** (Pillow); confirm no leftover `bg-remover` binary name; confirm nothing written outside repo. 
7. Runtime DLL staging; `VCRUNTIME`. 
8. Write `EXECUTION-REPORT.md` + update `CHECKLIST.md` honestly (incl. not-done).

### Phase G — Docs + commits
1. `ANALYSIS.md`,`PLAN.md`,`CHECKLIST.md`,`GIT_COMMIT_POLICY.md`,`README.md`,`README-WINDOWS.md`,`docs/MODELS.md`,`INTEGRATION`,`FORKING`,`EXECUTION-REPORT`. 
2. `.gitignore`. 
3. **Commit per `GIT_COMMIT_POLICY.md`** (Conventional Commits, renamed scope `Rembgcpp`, sign-off, no secrets, `git mv`, separate commits: rename; windows; rmbg2; build; docs; test; chore). 
4. `git fsck`/`git status` clean-ish; nothing outside.

## 2. Build strategy decision

- **Supported Windows path**: MSVC 2022 + prebuilt OpenCV 4.10.0 win-x64 + ONNX Runtime 1.19.2 win-x64; **two** scripts (`build-windows.bat`, CMake). 
- **Primary verified**: raw `cl` via `build-windows.bat` **and** CMake+Ninja. 
- **Deps fetched inside repo**; **all temp inside**; app-local DLLs. 
- Linux/macOS: unchanged Makefile/Docker/source `#ifdef`, not executed here.

## 3. Risks & mitigations

| Risk | Mitigation |
|------|------------|
| `microsoft/onnxruntime` GitHub 404 | NuGet `Microsoft.ML.OnnxRuntime` 1.19.2; doc fallback. |
| MSVC `ORTCHAR_T=wchar_t` | `toOrtPath` UTF-16; verified. |
| `max/min` macros, emoji, `__has_include`, CRT secure warnings | `NOMINMAX`, plain text, guards, `_CRT_SECURE_NO_WARNINGS`, `/utf-8`. |
| C++14 vs MSVC | C++17. |
| `pip` network timeouts | `--retries`, retry; repo `.pip-cache`; **not** `pip-system`. |
| PowerShell execution policy | primary `.bat`; `-ExecutionPolicy Bypass` only for our own script; no system change. |
| `microsoft/onnxruntime` credential prompt | noninteractive; don't answer; use NuGet. |
| tiny images GrabCut negative rect | clamp (added). |
| not downloading outside | everything inside; `TMP`/`TEMP` inside; no global installs. |
| `rmbg2` ambiguity | registry alias + contract + honest scope; synthetic fixture; no fabricated weights/accuracy; docs. |
| **temp inside** for git/pip/compiler | `TMP`/`TEMP`,`PIP_CACHE_DIR`,`/Fo`,`/Fe`,CMake `B`,`.tmp`. |

## 4. Git plan (see policy)

Repo inside subfolder. `git mv` rename. Conventional Commits. Branch `windows-port/Rembgcpp-rmbg2` off `main`. Commits per phase. `.gitignore` build/deps/venv. Don't commit `dist`/`third_party`/`.venv`/`.tmp`. No secrets. `git config user.*` already set in repo. `git fsck`. Nothing outside committed.
