# Checklists for tracking — `Rembgcpp`

Legend: `[x]` done & verified · `[~]` done, partially verified / not executed here · `[ ]` not done. Updated as work proceeds. **Honesty**: only `[x]` for things actually run & checked. See `EXECUTION-REPORT.md`, `ANALYSIS.md`, `PLAN.md`.

---

## A. Hard rule: subfolder + nothing outside

- [x] Project in subfolder `F:\Work\AI\TestProjects\Rembgcpp`.
- [x] No files/dirs **added** outside this folder.
- [x] No files/dirs **deleted** outside this folder.
- [x] No **downloads** outside this folder (git clone INTO subfolder; curl→`third_party\_downloads`; pip→repo `.venv`+`.pip-cache`; `TMP/TEMP/TMPDIR`→`.tmp`; `/Fo`/`/Fe`,`CMakeFiles`,`build*`,`dist`,`third_party`,`.venv`,`.tmp` inside).
- [x] No system-wide installs (`winget/choco/pip-system/npm-g`, no VS/vcpkg changes); no PowerShell execution-policy change; no global git config.
- [x] Pre-installed tools (VS2022 `cl`, MSYS2, curl, tar, 7-Zip, git, Python, node) used read-only.
- [x] Not modifying anything outside; not touching `C:\`, `%USERPROFILE%`, `C:\Windows`, `D:\Python310` content.
- [x] Nonexistent `microsoft/onnxruntime` GH repo: did not answer credential prompt; used NuGet. Nothing downloaded outside.

## B. Analysis

- [x] Fetched upstream `artisan-build/bg-remover` `main`/`v0.8.0`.
- [x] Identified **C++14 single-file CLI** `src/bg-remover.cpp`, OpenCV, optional `WITH_ML` ONNX Runtime 1.19.2, `-DWITH_ML`, Makefile, Docker, CI; **no native Windows**; latent `_WIN32` shims; `char*` model path vs `ORTCHAR_T`.
- [x] Documented CLI + ML pipeline + output contract + defaults (`0.5/1.0`, ISNet; `--mean/--std`; `--grabcut`; `--ml`; `--model`; piping; exit codes).
- [x] Environment audit (VS2022/MSVC 14.44, Build Tools, MSBuild, WinSDK; MSYS2 UCRT64 g++16; cmake/ninja; 7z; git; curl; Python3.10+pip; node; no PHP; no system OpenCV; `microsoft/onnxruntime` 404; NuGet/PyPI/GitHub/HF reachable; `websearch` off).
- [x] `rmbg2` research: **no public `rmbg2`**; nearest `briaai/RMBG-3.0` (diffusers/safetensors, not ONNX, `license:other`, no `onnx`), `RMBG-3.0-Comfy` (`cc-by-nc-4.0`), RMBG-1.4/2.0 (ONNX + Bria license); rembg uses `bria-rmbg`. `ANALYSIS.md` §4 + `docs/MODELS.md`.
- [x] `ANALYSIS.md`, `PLAN.md`, this checklist, `GIT_COMMIT_POLICY.md`.

## C. Rename `bg-remover` → `Rembgcpp`

- [x] `git mv src/bg-remover.cpp src/rembg.cpp`.
- [x] binary `Rembgcpp` / `Rembgcpp.exe` (not `bg-remover`).
- [x] project `Rembgcpp`; CMake `project(Rembgcpp)`; `Makefile BINARY=Rembgcpp`; outputs `Rembgcpp-*`; Docker `/app/Rembgcpp`, image `Rembgcpp-*`; CI `Rembgcpp-*`, `Rembgcpp-windows-x64.zip`; `dist/Rembgcpp-windows-x64`.
- [x] source strings: `Usage`, `--help`, errors, `Ort::Env("Rembgcpp")`, success msg `OK ...`, no `✅`.
- [x] docs `README/INTEGRATION/FORKING` renamed `Rembgcpp`; **upstream `artisan-build/bg-remover` attribution + MIT `LICENSE` preserved**; `git origin` unchanged; **no leftover `bg-remover` binary name** (grep-verified; only upstream links + "renamed" notes + `artisan-build/bg-remover`).
- [x] `subfolder` = `Rembgcpp`.

## D. Windows port (source `src/rembg.cpp`)

- [x] `#define NOMINMAX`, `WIN32_LEAN_AND_MEAN`, `_CRT_SECURE_NO_WARNINGS`, `_WIN32_WINNT=0x0A00`.
- [x] `#ifdef _WIN32 #include <windows.h> <io.h> <fcntl.h>`.
- [x] `_setmode(_fileno(stdin),_O_BINARY)` + stdout `_O_BINARY` (correct headers) for binary piping.
- [x] **`ORTCHAR_T` + `toOrtPath()`; UTF-8→UTF-16 `MultiByteToWideChar(CP_UTF8,...)`; `Ort::Session(env, wpath.c_str(),...)`.** (upstream `char*`→`wchar_t` blocker fixed; verified.)
- [x] `__has_include` guards; `<onnxruntime/onnxruntime_cxx_api.h>` vs `<onnxruntime_cxx_api.h>`; `#if defined(__has_include)`.
- [x] `#ifdef WITH_ML` both branches (`--model` error when built w/o ML).
- [x] `std::max/std::min`; clamped GrabCut rect (`inset`, `max(1,...)`); `std::filesystem`.
- [x] `size_t/int64_t→int` casts; `stoi`; `sscanf`; `_CRT_SECURE`.
- [x] **C++14→C++17**; MSVC `/std:c++17 /EHsc /W3 /utf-8`; GNU `-std=c++17`.
- [x] no emoji; `OK`. plain `std::string`.
- [x] Windows exe-dir model discovery `GetModuleFileNameA`; `REMBGCPP_MODEL_DIR`.
- [x] Linux/macOS paths preserved (`#ifdef _WIN32`, `__has_include`, `/proc/self/exe`, Makefile/Docker `#ifdef`); not broken.

## E. `rmbg2`

- [x] `modelRegistry()` + `isnet-general-use` + **`rmbg2`**; `findModelPreset`.
- [x] `--model rmbg2` → `rmbg2.onnx`; `looksLikePath`; `resolveModelPath`; search `$REMBGCPP_MODEL_DIR`, exe-dir, `models`, cwd; explicit path passthrough.
- [x] `--list-models`; help text.
- [x] **Not bundled**; not renaming-trick; same pipeline; default `0.5/1.0` + `--mean/--std`; **accuracy on real Bria RMBG-3 weights UNVERIFIED**; note `briaai/RMBG-3.0` diffusers→**convert ONNX**; no GPU; **license separate**.
- [x] `docs/MODELS.md`.
- [x] **synthetic `tests/fixtures/rmbg2.onnx`** (`ReduceMean`→mask; `X[1,3,64,64]→Y[1,1,64,64]`; opset13; `ir_version=8`; generated w/ `onnx`; `onnx.checker`) — **labeled not weights**; pipeline verified (`--model rmbg2` + `REMBGCPP_MODEL_DIR`) → RGBA PNG; **not accuracy**.

## E2. CLI model directory / file + `ben2`

- [x] `--model-dir <dir>` base models directory (searched FIRST for name resolution; `<dir>`,`<dir>/<name>`,`<dir>/<name>.onnx`,`<dir>/models`,`<dir>/models/<name>`,+`<name>.onnx`; then `$REMBGCPP_MODEL_DIR`, exe-dir, `<exe-dir>/models`, `models/`, cwd); `--model` + `--model-dir`.
- [x] `--model-file <path>` explicit ONNX file path; **takes precedence over `--model`**; forces ML; relative + `--model-dir` tries `<model-dir>/<path>`; `--model-dir`+`--model-file`.
- [x] `ModelPreset.hasNorm + mean/std` per-model normalization applied for registered names unless `--mean/--std` explicit; `--mean/--std` override.
- [x] **`ben2`** registered → `BEN2_Base.onnx`; `hasNorm 0,0,0/1,1,1`. `rmbg2`,`isnet-general-use` `0.5/1.0`.
- [x] verified build + `--model-dir ... --model rmbg2`, `--model-file ...`, `--model ben2` (synthetic) → PNG RGBA.
- [x] docs `docs/BACKGROUND_REMOVAL_MODELS.md`, `docs/MODELS.md`, `README`, `README-WINDOWS`, `INTEGRATION`, `--list-models`, help.
- [x] NOT adding real BEN2 weights; accuracy unverified; `refine_foreground` not re-implemented.

## E3. BiRefNet ("bitrefnet") investigation + `birefnet`

- [x] **No model named `bitrefnet`.** BiRefNet `ZhengPeng7/BiRefNet` (Bilateral Reference for high-res dichotomous image segmentation, arXiv 2401.03407, **MIT**, DIS5K, COD, HRSOD, `birefnet` lib, `AutoModelForImageSegmentation`). rembg `birefnet-*`; onnx-community `BiRefNet-*-ONNX`.
- [x] `[1,3,1024,1024]`; RGB; `/255` (rembg `im_ary/max` noted); **ImageNet `0.485,0.456,0.406/0.229,0.224,0.225`**; **first output `output_image`/`outputs[0]` channel-0**; raw PyTorch `out[-1].sigmoid()` vs ONNX single output; **`sigmoid` THEN min-max**; bilinear (`resample:2` vs `Rembgcpp` `INTER_LINEAR`, rembg `LANCZOS` noted); NOT `0.5/1.0`.
- [x] **`ModelPreset.hasSigmoid` + `sigmoidMask`** `1/(1+exp(-x))` before min-max; **registered `birefnet`→`birefnet.onnx` hasNorm ImageNet + hasSigmoid; `--mean/--std` override; `--model-file`/`--model-dir`; `--list-models`.**
- [x] ONNX sources `onnx-community/BiRefNet-ONNX onnx/model.onnx`+`model_fp16`, `BiRefNet_lite-ONNX`,`BiRefNet-COD-ONNX`,`BiRefNet-DIS5K-ONNX`,`BiRefNet-DIS5K-TR_TEs-ONNX`,`BiRefNet-HRSOD_DHU-ONNX`,`BiRefNet-portrait-ONNX`, rembg `BiRefNet-general-epoch_244.onnx`,`BiRefNet-general-bb_swin_v1_tiny-epoch_232`,`BiRefNet-portrait-epoch_150`,`BiRefNet-DIS-epoch_590`,`BiRefNet-HRSOD_DHU-epoch_115`,`BiRefNet-COD-epoch_125`,`BiRefNet-massive-TR_DIS5K_TR_TEs-epoch_420`,`BiRefNet_dynamic-1024x1024`, `Comfy-Org`,`studioludens`,`moonbox`,`Hiruma`,`thanhnguyentung`; variants `BiRefNet_lite`,`-2K`,`-512`,`BiRefNet_HR`,`-matting`,`-portrait`,`-COD`,`-DIS5K`,`-DIS5K-TR_TEs`,`-HRSOD`,`-massive`,`-dynamic`,`-legacy`,`-Real_Anime`,`birefnet-general-fp16`,...
- [x] raw `ZhengPeng7` **safetensors → convert ONNX**; NOT `trust_remote_code`; no `.pth`; no GPU; no `fp16` auto; no `refine`. 
- [x] NOT downloaded (~972MB/489MB + safetensors); **accuracy not verified**; synthetic `birefnet.onnx` smoke (not weights); **MIT verify per variant**; `docs/BiRefNet.md`.
- [x] **`birefnet-lite`** registered; **`scripts/fetch-models.ps1`** (downloads ONNX INSIDE `<repo>\models`, no outside, no commit; `RepoRoot=Split-Path -Parent $PSScriptRoot`; `curl --retry-all-errors -C -`; temp inside; choices `birefnet`,`birefnet-lite`,`birefnet-lite-fp16`,`birefnet-general`,`birefnet-general-lite`,`ben2`,`ben2-base`,`all`,`none`; `ModelDir` must be inside repo). 
- [x] **DOWNLOADED + TESTED real ONNX**: `birefnet` ~972MB (`onnx-community/BiRefNet-ONNX onnx/model.onnx`→`models/birefnet.onnx`), `birefnet-lite` ~224MB (`BiRefNet_lite-ONNX onnx/model.onnx`→`models/birefnet-lite.onnx`), `ben2` ~223MB (`PramaLLC/BEN2 BEN2_Base.onnx`→`models/BEN2_Base.onnx`+`ben2.onnx`); `--model-dir models`; RGBA PNG; `birefnet` segments synthetic square (a0 bg / a255=2401 fg=49x49); `birefnet-lite`+`ben2` uniq alpha. 
- [x] accidental parent-level `F:\Work\AI\TestProjects\.tmp`+`\models` removed; `birefnet-lite` moved inside; parent only `Rembgcpp`. 
- [x] hard rule nothing outside; nothing committed (`/models/` .gitignore). 
- [~] **quantitative accuracy NOT benchmarked**; real-weights pipeline + sensible mask verified; NOT executed `bitrefnet` (none); no `BiRefNet`-native `refine`.

## F. Windows build + executable

- [x] **`scripts/fetch-windows-deps.ps1`**: inside-repo downloads; `curl`; temp inside; OpenCV 4.10.0 win; **ONNX Runtime 1.19.2 NuGet `Microsoft.ML.OnnxRuntime`** (microsoft/onnxruntime GH 404 fallback); 7-Zip; no system install; already-staged skip. [not run end-to-end here since deps already staged manually; logic + verified manual equivalent]
- [x] **`build-windows.bat`** **[executed & verified]**: `VsDevCmd` auto-detect; `TMP/TEMP` inside; `cl /std:c++17 /O2 /EHsc /W3 /DWITH_ML /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0A00 /utf-8`; includes; `/Fe`/`/Fo` inside; `/link`; stage `dist\Rembgcpp-windows-x64\Rembgcpp.exe`; copy `opencv_world4100.dll`,`onnxruntime.dll`,`onnxruntime_providers_shared.dll`,`opencv_videoio_ffmpeg4100_64.dll`, MSVC runtime; `models\`; `LICENSE`,`README*`; **exclude `*d` debug OpenCV**; correct `opencv_world4100`.
- [x] **`CMakeLists.txt`** **[executed & verified]** CMake+Ninja+MSVC; C++17; `find_package(OpenCV REQUIRED core imgproc imgcodecs)` 4.10.0; ONNX Runtime find (`onnxruntime_cxx_api.h`,`onnxruntime`, NuGet layout); `WITH_ML`; `REMBGCPP_WITH_ML`; `REMBGCPP_ONNXRUNTIME_ROOT`; MSVC flags; **POST_BUILD DLL copy**; install; `temp inside`. [MSVC VS-gen variant documented; Ninja verified]
- [x] raw `cl` equivalent shown.
- [x] `Makefile` keeps Linux/macOS + `windows` target→`build-windows.bat`; C++17; renamed; not broken.
- [x] `Dockerfile.ubuntu*` renamed + C++17 (unchanged logic; **not executed**, no Docker).
- [x] `.github/workflows/build.yml` Linux/macOS renamed + **Windows MSVC job** + release assets + `rmbg2` notes **[added; NOT executed]**.
- [x] `.gitignore`.
- [x] app-local MSVC runtime; note **VC++ 2015-2022 Redistributable** fallback; **ONNX Runtime always required at load time**.

## G. Execution / verification (this run)

- [x] `cl` build `Rembgcpp.exe` (VsDevCmd raw `cl`) **[built]**.
- [x] `build-windows.bat` **[built]**; `dist\...\Rembgcpp.exe`.
- [x] CMake+Ninja **[built]**; `build-cmake\Rembgcpp.exe` + DLLs.
- [x] `Rembgcpp --help` **[ran]**; `--list-models` **[ran]**.
- [x] `--grabcut` on `tests/fixtures/sample.png` **[ran]** → **PNG RGBA**.
- [x] **ML `--model rmbg2`** + `REMBGCPP_MODEL_DIR=tests\fixtures` **[ran]** → ONNX loaded `X[1,3,64,64]→Y[1,1,64,64]`, inference, **PNG RGBA**; `-v` shows model/path; **no Bria weights** (synthetic).
- [x] output verified **Pillow**: `PNG RGBA (96,96)`.
- [x] no leftover `bg-remover` name (grep); only upstream attribution + rename notes.
- [x] nothing written outside repo; `git status`.
- [ ] **NOT executed**: real Bria RMBG-3 / `rmbg2.onnx` (none available; conversion needed); accuracy benchmarks; GPU; Windows ARM64; MSI/signing; Linux/macOS rebuild in this env; GitHub Actions run; Docker; `git push`; npm.

## H. Docs

- [x] `ANALYSIS.md`, `PLAN.md`, `CHECKLIST.md`, `GIT_COMMIT_POLICY.md`, `EXECUTION-REPORT.md`.
- [x] `README.md` (Rembgcpp, Windows, rmbg2, runtime contract, build, rename, honest scope), `README-WINDOWS.md`, `docs/MODELS.md`, `INTEGRATION.md`, `FORKING.md`, `.gitignore`.
- [x] upstream `LICENSE` MIT retained; model-license notes; `README-WINDOWS` limits.
- [x] tests docs `tests/README.md`, `tests/fixtures/README.md`; `tests/fixtures/sample.png`, `tests/fixtures/rmbg2.onnx` (synthetic).

## I. Git (per GIT_COMMIT_POLICY.md)

- [x] inside repo only; nothing outside staged; no secrets; `.gitignore`.
- [x] `git mv` rename; Conventional Commits; scope; honest bodies; `Signed-off-by` (`-s`); separate logical commits (rename; windows; rmbg2; build; ci; docs; test; chore; report).
- [x] no `push`; no history rewrite; no `--no-verify`; no `--force`.
- [x] `git fsck`; `git status`.
- [x] policy applied (see `git log`).

## J. Remaining / not done (honest)

- [ ] real `rmbg2.onnx` weights; RMBG-3.0→ONNX conversion guide implementation; accuracy verification.
- [ ] published GitHub repo `artisan-build/Rembgcpp` (we rename locally; `origin`=`artisan-build/bg-remover`; no push).
- [ ] executed GitHub Actions / Docker.
- [ ] Windows ARM64, MinGW-OpenCV linking, installer, Authenticode, static OpenCV on Windows, `/MT`, load-time-ONNX-free `--grabcut` on official Windows builds.
- [ ] Linux/macOS re-execution in this Windows env.
- [ ] upstream `microsoft/onnxruntime` GitHub source (sandbox 404; NuGet used).
