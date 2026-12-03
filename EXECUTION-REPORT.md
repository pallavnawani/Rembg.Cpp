# Execution Report — `Rembgcpp`

Date: 2026-12-02. Environment: Windows 11 x64, PowerShell; VS 2022 Community **MSVC 14.44.35207** (`cl.exe`, `VsDevCmd.bat`, WinSDK), git 2.45.2, Python 3.10.11 + repo `.venv`, OpenCV **4.10.0** win-x64, ONNX Runtime **1.19.2** win-x64, CMake+Ninja. Everything inside `F:\Work\AI\TestProjects\Rembgcpp`. **No downloads/adds/deletes outside; no system installs; no external modifications.**

## What was done

1. **Analyzed** upstream `artisan-build/bg-remover` v0.8.0 (C++14 single-file OpenCV CLI + optional ONNX Runtime; no native Windows) → `ANALYSIS.md`.
2. **Renamed** `bg-remover`→`Rembgcpp` (project, `Rembgcpp.exe`, `src/rembg.cpp` via `git mv`, build outputs, Docker, CI, docs, CLI); upstream `artisan-build/bg-remover` attribution + MIT `LICENSE` preserved.
3. **Ported to Windows** (MSVC, C++17): `NOMINMAX`,`WIN32_LEAN_AND_MEAN`,`_CRT_SECURE_NO_WARNINGS`,`_WIN32_WINNT`,`io.h/fcntl.h`,`_O_BINARY`, **`ORTCHAR_T`+UTF-8→UTF-16 `MultiByteToWideChar`**, `__has_include`, `std::max/min`, clamped rect, `std::filesystem`, no emoji, `/utf-8`, app-local DLLs, exe-dir model discovery. Linux/macOS preserved.
4. **Added `rmbg2`** first-class model alias (registry; `--list-models`; `REMBGCPP_MODEL_DIR`; `models\`; `--mean/--std`; honest scope; `docs/MODELS.md`) + synthetic `tests/fixtures/rmbg2.onnx`.
5. **Built executable** `dist\Rembgcpp-windows-x64\Rembgcpp.exe` (+DLLs).
6. **Docs/tracking**: `ANALYSIS.md`,`PLAN.md`,`CHECKLIST.md`,`GIT_COMMIT_POLICY.md`,`README*`,`docs/MODELS.md`,`EXECUTION-REPORT.md`,`.gitignore`.
7. **Git**: per `GIT_COMMIT_POLICY.md`; branch; Conventional Commits; `git mv`; sign-off; **no push**.

## Builds executed & verified

### A) MSVC raw `cl` (VsDevCmd) — verified
```
call VsDevCmd.bat -arch=x64 -host_arch=x64 -no_logo
cl /nologo /std:c++17 /O2 /EHsc /W3 /DWITH_ML /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0A00 /utf-8
   /I"third_party\opencv\build\include" /I"third_party\onnxruntime\build\native\include"
   src\rembg.cpp /Fe:...\Rembgcpp.exe
   /link /LIBPATH:"third_party\opencv\build\x64\vc16\lib" /LIBPATH:"third_party\onnxruntime\runtimes\win-x64\native" opencv_world4100.lib onnxruntime.lib
```
→ `rembg.cpp` compiled; `Rembgcpp.exe` linked; **no warnings/errors**; runs.

### B) `build-windows.bat` — verified `[executed]`
`cmd /c build-windows.bat` → compiled+linked; staged `dist\Rembgcpp-windows-x64\Rembgcpp.exe` + `opencv_world4100.dll`,`onnxruntime.dll`,`onnxruntime_providers_shared.dll`,`opencv_videoio_ffmpeg4100_64.dll`,`vcruntime140*.dll`,`msvcp140*.dll`,`models\`,`LICENSE`,`README*`; **excluded `opencv_world4100d.dll` debug**; exe runs. (fixed `NOMINMAX`-style `for` issues + `findstr` no-space; `opencv_world4100` release lib chosen over `*d`.)

### C) CMake + Ninja + MSVC — verified `[executed]`
```
VsDevCmd -arch=x64 -no_logo
cmake -S . -B build-cmake -G Ninja -DCMAKE_BUILD_TYPE=Release
  -DOpenCV_DIR=third_party/opencv/build/x64/vc16/lib -DREMBGCPP_ONNXRUNTIME_ROOT=third_party/onnxruntime
cmake --build build-cmake
```
→ `Found OpenCV 4.10.0`, ONNX Runtime found, `[2/2] Linking CXX executable Rembgcpp.exe`; **POST_BUILD copied** `onnxruntime.dll`,`onnxruntime_providers_shared.dll`,`opencv_world4100.dll`; exe runs.

### D) Windows deps fetch script — written; manual equivalent verified
`scripts\fetch-windows-deps.ps1` (downloads INSIDE repo; OpenCV 4.10.0; **NuGet ONNX Runtime 1.19.2** since `microsoft/onnxruntime` GH=404; 7-Zip; temp inside). Deps in this run staged manually with the same `curl`+7-Zip into `third_party\`. `[script not run end-to-end]`

## Runtime tests executed & verified

| Test | Command (abridged) | Result |
|------|--------------------|--------|
| help | `Rembgcpp.exe --help` | usage `Rembgcpp`, ML section, `rmbg2`, `--list-models`; rc=0 |
| list models | `Rembgcpp.exe --list-models` | `isnet-general-use`, **`rmbg2`** (file `rmbg2.onnx`, source, notes); search path; rc=0 |
| GrabCut | `... -i tests/fixtures/sample.png -o out.png --grabcut` | `OK Background removed successfully -> ...`; **PNG RGBA (96,96)**; rc=0 |
| **ML rmbg2** | `REMBGCPP_MODEL_DIR=tests\fixtures; ... -i sample.png -o out.png --model rmbg2 -v` | `Model: rmbg2`, `Model path: ...\tests\fixtures\rmbg2.onnx`, input `X [1,3,64,64]`, output `Y [1,1,64,64]`, `ML inference completed`, `OK...`; **PNG RGBA (96,96)**; rc=0 |
| verify PNG | Pillow `Image.open(...)` | `PNG RGBA (96,96)`; `has_alpha=True`; outputs inside repo |
| dist exe | `dist\Rembgcpp-windows-x64\Rembgcpp.exe ...` | works; DLLs app-local; `REMBGCPP_MODEL_DIR`; RGBA |
| rename check | `Select-String` `bg-remover` | only upstream `artisan-build/bg-remover` + "renamed" notes; no leftover binary name |
| **no outside writes** | inspection | all artifacts inside `Rembgcpp\`; `TMP/TEMP/PIP_CACHE_DIR` inside; no global installs; no deletions outside; nothing pushed |

## Test fixtures

`tests/fixtures/sample.png` (synthetic 96×96 RGB Pillow). **`tests/fixtures/rmbg2.onnx` — SYNTHETIC, NOT Bria weights**: `X[1,3,64,64]→Y[1,1,64,64]`, `ReduceMean(X,axes=[1],keepdims=1)`, opset13, `ir_version=8`, `onnx.checker`-valid; verifies pipeline, **not accuracy**. `tests/README.md`,`tests/fixtures/README.md`.

## Known model-resolution behavior

`--model`: existing path passthrough; paths w/ separators / drive / `.onnx` passthrough; registered `rmbg2`→`rmbg2.onnx`; `isnet-general-use`; unknown `name`→`name.onnx`; search `$REMBGCPP_MODEL_DIR`, exe-dir, exe-dir/`models`, `models/<name>`, cwd, `cwd/models`; not found→canonical name→ONNX Runtime clear error; `--model` empty→"ML mode (default) requires --model". `--grabcut` ignores model.

## Git

Per `GIT_COMMIT_POLICY.md`: inside repo only; `.gitignore`; Conventional Commits + `Signed-off-by`; `git mv`; no secrets; no generated artifacts; no `push`; no rewrite. `git fsck`. (No `origin` write.)

## Honest limits (not done / not claimed)

- **No real `rmbg2.onnx` / `briaai/RMBG-3.0` weights; accuracy UNVERIFIED.** RMBG-3.0 upstream is diffusers/safetensors→convert ONNX; tensor contract must match; `0.5/1.0` default + `--mean/--std`; license separate (not MIT).
- No GPU; ONNX Runtime CPU. No SAM/ViTMatte/alpha-matting. No installer/signing; app-local DLLs + VC++ redist note. No Windows ARM64/MinGW-OpenCV/static-CRT. **GitHub Actions + Docker + renamed Linux Docker + Makefile Linux/macOS + `--grabcut`-without-ORT rework NOT executed** (no runner/docker). No `git push`. No `websearch`. `microsoft/onnxruntime` GH unreachable→NuGet.
- `npm` blocked by policy here; not used. `node` unused.

See `CHECKLIST.md` §J, `docs/MODELS.md`, `README-WINDOWS.md`, `ANALYSIS.md` §7.

---

## Follow-up (2026-12-02): `--model-dir` / `--model-file` + background-removal-network investigation

### CLI additions (implemented, built, verified)

- **`--model-dir <dir>`**: base models directory. For `--model <name>`, searched FIRST; then `$REMBGCPP_MODEL_DIR`, exe-dir, `<exe-dir>/models`, `models/`, cwd. `--model-dir` + `--model-file`: file wins.
- **`--model-file <path>`**: explicit ONNX file path; takes precedence over `--model`; forces ML; relative + `--model-dir` tries `<model-dir>/<path>`.
- **`--model <path|name>`** unchanged.
- **Per-model normalization**: `ModelPreset.hasNorm + mean/std`; applied for registered names UNLESS `--mean`/`--std` explicitly passed.
- **`ben2`** registered -> `BEN2_Base.onnx`, `0,0,0/1,1,1`, `hasNorm`.
- Built `Rembgcpp.exe` (MSVC `build-windows.bat`); `--list-models`; verified `--model-dir`+`--model rmbg2`, `--model-file`, `--model ben2` (synthetic) -> PNG RGBA. No accuracy claim.

### Investigation: other background-removal networks (docs/BACKGROUND_REMOVAL_MODELS.md)

Contract for "adds easily": ONNX Runtime CPU; single `[N,3,H,W]` f32 input; model `H,W`; BGR->RGB; `/255`; `(x-mean)/std`; NCHW; single first output rank2/3/4; min-max->alpha; bilinear; no multi-input/recurrent/diffusion.

- **BEN family** (`PramaLLC`, arXiv 2501.06230; Background Erase Network):
  - **BEN** `PramaLLC/BEN`: no ONNX (`BEN_Base.pth`, outputs mask+foreground, norm unknown); Apache-2.0.
  - **BEN2** `PramaLLC/BEN2` Background Erase Network 2, Confidence Guided Matting (CGM), MIT: `BEN2_Base.onnx` (~223MB); `onnx_run.py`: `Resize((1024,1024))`+`ToTensor()`; `[1,3,1024,1024]`; `/255`->[0,1]; NO mean/std; `outputs[0]`; `F.interpolate(bilinear)`; min-max; `*255`; `putalpha`. Matches `Rembgcpp`. Registered `ben2`. NOT re-implemented: `refine_foreground`; CGM inside ONNX; not video; no `.pth`/`.safetensors`; no GPU. Not downloaded; accuracy NOT verified.
  - **BEN3** `PramaLLC/BEN3` (ben3, DINOv3, multi-hypothesis, video-background-removal, MIT): no ONNX; multi-output; video; norm unknown; not easily added.
- **Other ONNX segmentation nets that fit** (verify contract+norm+license): U2-Net u2net/u2netp/u2net_human_seg/u2net_cloth_seg, Silueta, ISNet/DIS, Bria RMBG + rmbg2, BiRefNet ONNX, Trendyol (cc-by-sa-4.0), techycoder (Apache-2.0), rembg catalog.
- **Not easy / not added**: BEN/BEN3 no ONNX; Bria RMBG-3.0 diffusers+safetensors not ONNX; MODNet verify; Robust Video Matting recurrent; SAM/HQ-SAM/SAM2 multi-input; FBA trimap; CascadePSP; PaddleSeg; diffusion; cloud withoutbg/atlascloud.
- No model weights downloaded/added; nothing outside repo; accuracy not claimed.
