# Analysis — Port `bg-remover` → `Rembgcpp` (Windows) + `rmbg2`

Date: 2026-12-02. Scope: everything produced lives **inside `F:\Work\AI\TestProjects\Rembgcpp`**. Rule: **do not download / add / delete any file or directory outside this folder.** No system-wide installs; no writes outside; no deletions anywhere except inside the repo (e.g. `git mv`, our own temp cleanup).

---

## 1. What the upstream project actually is

`https://github.com/artisan-build/bg-remover`, branch `main`, tag `v0.8.0`, latest commit `55991a9 Fix ML preprocessing and bundle ISNet model (#27)`.

- **Language/build**: **C++ (not PHP/Laravel, not Python, not Node).** C++14, **single translation unit** `src/bg-remover.cpp` (≈551 lines, 23 KB), built by a GNU **Makefile**, Dockerfiles (`Dockerfile.ubuntu`, `Dockerfile.ubuntu-arm64`, Debian 12, OpenCV 4.10.0 static + ONNX Runtime 1.19.2 dynamic), and GitHub Actions `.github/workflows/build.yml`. **No CMake.** (Docs reference a Laravel wrapper package only as "TODO pending confirmation"; that's separate. PHP/Node snippets in README are just *callers*.)
- **Function**: `bg-remover -i <in> -o <out.png> [opts]`, reads images via OpenCV (`imread`/`imdecode`; JPEG/PNG/BMP/TIFF…; `-` stdin), writes **8-bit RGBA PNG** (`imwrite`/`imencode`; `-` stdout). **Default mode = ML segmentation** when compiled `-DWITH_ML` (`opts.useML=true`), requiring `--model <path.onnx>`; `--grabcut` opts out; `--ml` no-op. `-q/-n/-m/-e`, `-v`, `-h`. GrabCut pipeline: `grabCut(GC_INIT_WITH_RECT, inset=max(5,dim/50) or -m)` → mask `(GC_FGD|GC_PR_FGD)` → morph close+open → edge refine `guided`(ximgproc if contrib; else bilateral)/`bilateral`/`blur` → merge as alpha.
- **ML path** (`WITH_ML`, ONNX Runtime 1.19.2, `<onnxruntime/onnxruntime_cxx_api.h>`): `Ort::Env`, `Ort::Session`, read **first input name + shape**, dynamic dims→`1/3/320/320`, **BGR→RGB**, `resize`, `/255`, `(x-mean)/std` (`--mean/--std`, default **0.5/1.0**, matching **ISNet**), NCHW f32, CPU, `ORT_ENABLE_EXTENDED`, 1 intra-op thread; **first output**, rank 2/3/4, **min-max normalize→[0,1]**, resize to original, `CV_8UC1 255`, merge alpha. No bundled weights in-repo; latest commit says `isnet-general-use.onnx` is **bundled as a release asset**, default norm `0.5/1.0`.
- **Windows status upstream**: **not supported.** README "There is no official Windows build"; FORKING lists "Windows" under "When to Fork"; official targets Linux x86_64/arm64 (glibc≥2.34, static OpenCV, `$ORIGIN/lib`, dynamic `libonnxruntime.so.1`) + macOS arm64 (Homebrew). **But source already has latent Windows shims**: `#ifdef _WIN32 _setmode(_fileno(stdin/stdout), _O_BINARY)`, `_WIN32`-aware, `NOMINMAX`-unsafe `max/min`, C++14. **No `.vcxproj`, no Windows CI, no `io.h/fcntl.h` includes, no `ORTCHAR_T` handling, `char*` model path, `Ort::Session(env, const char*…)` which does NOT compile against ONNX Runtime on Windows where `ORTCHAR_T=wchar_t`.**

## 2. Constraints honored

1. **Subfolder**: project lives in `F:\Work\AI\TestProjects\Rembgcpp` (cloned there; renamed).
2. **No files/dirs added/deleted outside** this folder. **No downloads outside.** We did NOT `winget`/`choco`/`pip --system`/`npm -g`; no `git clone` elsewhere; cloned INTO the subfolder; venv `.venv`, pip cache `.pip-cache`, `.tmp`, `third_party/_downloads`, `third_party/opencv`, `third_party/onnxruntime`, `build*`, `dist`, outputs all INSIDE. `TMP/TEMP/TMPDIR` pointed inside; `PIP_CACHE_DIR` inside; `VSCMD_SKIP_SENDTELEMETRY=1`. We did NOT modify PowerShell execution policy or system settings. System tools (VS2022 `cl`, MSYS2, curl, tar, 7-Zip, git, Python) used read-only. We did NOT delete anything outside. (`git mv`/`Set-Content` only inside.)
   - **Note:** `git clone`'s default would create `%USERPROFILE%\.gitconfig`? No—we use existing git config; `git` itself may write inside `.git`. Credential prompts for nonexistent repos (`microsoft/onnxruntime`) were **not** answered; we switched to NuGet. Nothing was downloaded outside the folder.
3. **Rename `bg-remover` → `Rembgcpp`**: project, binary (`Rembgcpp`, `Rembgcpp.exe`), source file (`src/rembg.cpp`), CMake project, outputs `Rembgcpp-*`, Docker image names, workflow assets, `Ort::Env` name, CLI `Usage`/`--help`/errors, docs. **Upstream attribution retained**: `Rembgcpp` is a renamed fork of `artisan-build/bg-remover`; `artisan-build/bg-remover` links preserved; MIT `LICENSE` preserved. git `origin` still points at upstream (we don't rename the remote GitHub repo).
4. **Add support for `rmbg2`.**

## 3. What "port to Windows" means here, concretely

Upstream already *intends* to be portable but cannot build on Windows. We add real Windows support **without breaking Linux/macOS**:

- **Source fixes** (`src/rembg.cpp`): `#define NOMINMAX` + `WIN32_LEAN_AND_MEAN` before headers; `#ifdef _WIN32 #include <windows.h> <io.h> <fcntl.h>`; `_setmode(_fileno(stdin/stdout), _O_BINARY)` (now with correct headers); **`ORTCHAR_T` + `toOrtPath()` → UTF-8→UTF-16 `MultiByteToWideChar(CP_UTF8,...)`** for `Ort::Session` on Windows; `__has_include(<onnxruntime/onnxruntime_cxx_api.h>)` vs `<onnxruntime_cxx_api.h>`; `#if defined(__has_include)`; **`std::max/std::min`**; clamped GrabCut rect; `std::filesystem`; `size_t`/`int64_t`→`int` casts; `_CRT_SECURE_NO_WARNINGS`; **`/utf-8`**; **no emoji** (`✅`→`OK`); **C++14→C++17**; plain `std::string`→`Ort::Session` fixed; `#ifdef WITH_ML` both branches.
- **Build**: **`build-windows.bat`** (MSVC `VsDevCmd`, raw `cl`, app-local staging, all-temp-inside-repo) **[executed & verified]**; **`CMakeLists.txt`** (`MSVC /EHsc /utf-8 /W3`, `NOMINMAX`, `_WIN32_WINNT`, C++17, `find_package(OpenCV)`, ONNX Runtime find, `WITH_ML`, POST_BUILD DLL copy, install) **[executed & verified]**; **`scripts/fetch-windows-deps.ps1`** (downloads **inside** repo; OpenCV 4.10.0; **ONNX Runtime 1.19.2 from NuGet `Microsoft.ML.OnnxRuntime`** because `microsoft/onnxruntime` GitHub assets returned 404 in this environment); Makefile keeps Linux/macOS + `windows` target; Dockerfiles renamed; **Windows CI job** added (not executed here); `Makefile` `windows`. 
- **Executable**: `dist\Rembgcpp-windows-x64\Rembgcpp.exe` + `opencv_world4100.dll`, `onnxruntime.dll`, `onnxruntime_providers_shared.dll`, MSVC runtime DLLs (app-local), `models\`, `LICENSE`, `README*`. (No installer/signing; note VC++ 2015-2022 redist fallback.)
- **Unchanged behavior**: CLI flags, GrabCut pipeline, ML pipeline, output contract, `--mean/--std`, `--grabcut`, stdin/stdout piping, exit codes; `libonnxruntime` still required at load time.

## 4. `rmbg2` — interpretation & scope (honest)

**Finding:** there is no public model named exactly `rmbg2`. Closest real artifacts: **`briaai/RMBG-3.0`** (HF; **diffusers + safetensors**, `BriaFibo2Pipeline`, base `briaai/Fibo-2.0-dev`, `library_name=diffusers`, **no ONNX**, `license:other`, arXiv 2511.06876, created 2026-11-10), `briaai/RMBG-3.0-Comfy` (`diffusion-single-file`, `cc-by-nc-4.0`), `1038lab/RMBG-3.0`, `briaai/RMBG-2.0` (has ONNX, Bria license), `briaai/RMBG-1.4`. `rembg` upstream calls its Bria model `bria-rmbg`. `rmbg2` is not a rembg-registered name; upstream `bg-remover` has **no model registry** (only `--model <path>`).

**We implement `rmbg2` as a first-class registered model name** (new registry; upstream had none) **without inventing weights or accuracy:**

- `--model rmbg2` → `rmbg2.onnx`, searched in `$REMBGCPP_MODEL_DIR`, exe-dir, `models\`, cwd; `REMBGCPP_MODEL_DIR`. **Not bundled.** `--list-models`.
- Same pipeline; **normalization default `0.5/1.0`, tunable `--mean/--std`; NOT asserted correct for real Bria RMBG-3 weights.**
- Upstream `briaai/RMBG-3.0` is diffusers/safetensors & diffusion-matting, **not** directly loadable; convert to ONNX matching contract. **No GPU; no extra ops; no SAM/ViTMatte.**
- **Code-path verified** with a **synthetic** `tests/fixtures/rmbg2.onnx` (`ReduceMean`→mask; opset 13; `X[1,3,64,64]→Y[1,1,64,64]`) — proves alias+ORT+RGBA, **not accuracy**; **not shipped as real weights**.
- **License:** repo MIT ≠ model license; check Bria (`other`/`cc-by-nc`/BRIA commercial). See `docs/MODELS.md`.

## 5. Environment found

- Windows 10/11 x64 PowerShell; **VS 2022 Community** `C:\Program Files\Microsoft Visual Studio\2022\Community`, MSVC `14.44.35207`, `VsDevCmd.bat`, Windows Kits `10.0.22621/26100`; **also VS Build Tools**; `C:\Program Files\MSBuild`.
- `git 2.45.2`, `curl.exe`, `tar.exe`, `C:\Program Files\7-Zip\7z.exe`, **Node 26** (npm blocked by policy; unused), **Python 3.10.11 + pip 26.2.2** (system; we used a repo `.venv`, installed `pillow onnx cmake ninja`, cache inside; transient network timeouts retried).
- **MSYS2 UCRT64 `g++ 16.2.0` + cmake + ninja + pkg-config** at `C:\msys64\ucrt64`; **no system `g++`/`clang++` on PATH; no system OpenCV; `microsoft/onnxruntime` GitHub repo 404 in this sandbox → NuGet ONNX Runtime; system `onnxruntime.dll`s exist (Firefox/Edge/Windows AI) but no headers/lib.** No PHP/composer. No docker check (Linux Docker paths unaffected but untested).
- **Network**: GitHub, raw.githubusercontent, NuGet, PyPI reachable; `websearch` unavailable; `microsoft/onnxruntime` repo not found.

## 6. Deliverables (this task)

- **Analysis** → this file.
- **Plan** → `PLAN.md`.
- **Checklists for tracking** → `CHECKLIST.md`.
- **Git commit policy** → `GIT_COMMIT_POLICY.md` (+ applied; `CONTRIBUTING` refs).
- **Subfolder** → `F:\Work\AI\TestProjects\Rembgcpp`.
- **Executed** → renamed + Windows-ported + `rmbg2`, **built `Rembgcpp.exe` (MSVC raw `cl` AND CMake+Ninja)**, ran `--help`, `--list-models`, `--grabcut`, **ML `rmbg2`**, verified **RGBA PNG** outputs; committed per policy. See `CHECKLIST.md` results + `EXECUTION-REPORT.md`.

## 7. What is explicitly NOT done (honest limits)

- No real Bria `rmbg2.onnx`/RMBG-3.0 conversion; **accuracy unverified**; no network model download in our runs; no GPU; no signing/installer/ARM64/Windows Alpine; **Windows GitHub Actions job + renamed Linux Docker workflow added but NOT executed** (no Actions/Docker runner here); Linux/macOS builds unchanged & untested in this Windows env; `microsoft/onnxruntime` GitHub source unreachable → NuGet used; **no claim `rmbg2` == `briaai/RMBG-3.0`** beyond alias+contract; no `rembg` reimplementation.
