# Rembg.Cpp

**Rembg.Cpp** — self-hosted **C++17 Windows + Linux + macOS** background-removal CLI. Binary **`Rembgcpp`** (`Rembgcpp.exe` on Windows). Outputs **8-bit RGBA PNG**. 

**Formerly `aimann_rembg`; Windows-first fork of [`artisan-build/bg-remover`](https://github.com/artisan-build/bg-remover).** (Project renamed **Rembg.Cpp**.) ML segmentation via **ONNX Runtime 1.19.2**; **CPU** + **`--gpu` CUDA→DirectML→Vulkan→CPU**; OpenCV GrabCut opt-out. **`bria_rembg3`/rembg3 support removed.** **`rmbg2` (Bria RMBG-2.0), `birefnet`, `birefnet-lite`, `ben2`, `isnet-general-use` supported.** MIT. 

**GitHub upload ready** (see *GitHub* below): clean `.gitignore`, `LICENSE`, `CONTRIBUTING`, `GIT_COMMIT_POLICY`, no secrets, no committed binaries/models; **nothing downloaded/added/deleted outside this folder.** 

Docs: `README-WINDOWS.md` · `docs/MODELS.md` · `docs/RMBG2.md` · `docs/BiRefNet.md` · `docs/BACKGROUND_REMOVAL_MODELS.md` · `docs/GPU.md` · `ANALYSIS.md` · `PLAN.md` · `CHECKLIST.md` · `GIT_COMMIT_POLICY.md` · `INTEGRATION.md` · `FORKING.md`.

---

## Build (Windows, MSVC)

```powershell
# repo-local; downloads ONLY inside this folder
powershell -ExecutionPolicy Bypass -File scripts\fetch-windows-deps.ps1   # OpenCV 4.10.0 + ONNX Runtime 1.19.2 (in-repo)
.\build-windows.bat        # -> dist\Rembgcpp-windows-x64\Rembgcpp.exe + DLLs
```
Or CMake (`cmake -S . -B build ... -DOpenCV_DIR=... -DREMBGCPP_ONNXRUNTIME_ROOT=... -DREMBGCPP_WITH_ML=ON`), see `CMakeLists.txt` + `README-WINDOWS.md`. Requires **Visual Studio 2022 C++ + Windows SDK; OpenCV 4.10.0; ONNX Runtime 1.19.2**. Linux/macOS: `make`/Docker (`Makefile`,`Dockerfile.ubuntu*`) — binary renamed `Rembgcpp`.

**Runtime**: `opencv_world4100.dll`,`onnxruntime.dll`,`onnxruntime_providers_shared.dll`, **`DirectML.dll`** (for `--gpu` on the DirectML build), MSVC runtime (app-local + VC++ 2015-2022 Redist); **ONNX Runtime required at load time even `--grabcut`.**

---

## Supported **modes**

| Mode | Flag | What |
|------|------|------|
| **ML segmentation (default)** | (none) or `--ml` | ONNX Runtime; **requires `--model <path\|name>`** or `--model-file`; `--model-dir`. `WITH_ML`. |
| **GrabCut (opt-out)** | `--grabcut` | OpenCV `grabCut` + morphology + edge refine; **no model**; ORT still needed at load time on ML builds. `-q/-n/-m/-e`. |
| **CPU** | (default) | ONNX Runtime `CPUExecutionProvider`. |
| **GPU `--gpu`** | `--gpu` | **try CUDA → DirectML → DML(no fusion) → Vulkan → CPU**; `Ort::GetAvailableProviders`; `Ort::Exception` retry + fallback; prints `[gpu]` and `[gpu] inference ran on …`. **DirectML works out of the box on Windows (NVIDIA/AMD/Intel, no CUDA install); CUDA needs a CUDA-enabled ORT + CUDA 12.x/cuDNN 9.** Verified: `rmbg2_fp16` 167.8 s CPU → 13.1 s GPU (RTX 3060 Ti). See `docs/GPU.md`. |
| **stdin/stdout piping** | `-i -` / `-o -` | binary-safe `_O_BINARY` on Windows; verbose suppressed on `-o -`. |
| **Registered model names** | `--model NAME` | `rmbg2`, `rmbg2_fp16`, `birefnet`, `birefnet-lite`, `ben2`, `isnet-general-use`, … `--list-models`. `REMBGCPP...`→`$REMBGCPP_MODEL_DIR`. |
| **Explicit model file** | `--model-file PATH` | ONNX `.onnx`; **overrides `--model`.** |
| **Model directory** | `--model-dir DIR` | base models dir; searched first. |
| **PNG RGBA output** | `-o out.png` | always. |

---

## Supported **ML models** (ONNX Runtime 1.19.2; **not committed; download inside repo**)

`--list-models`. **`scripts\fetch-models.ps1` / `fetch-models.bat`** downloads ONNX **inside `<repo>\models\`** (no outside; no system installs; gated `briaai/RMBG-2.0` note). `--model-dir`, `$REMBGCPP_MODEL_DIR`, `<exe-dir>\models`, `.\models`, cwd. `--model-file`. 

| `--model` | file | source | notes |
|-----------|------|--------|-------|
| **`rmbg2`** | `rmbg2.onnx` | **`briaai/RMBG-2.0`** ONNX `onnx/model.onnx` / **rembg `bria-rmbg-2.0.onnx`** | **Bria RMBG-2.0; `BiRefNet`; `pixel_values[1,3,H,W]→alphas[1,1,H,W]`; dynamic→1024; ImageNet `0.485,0.456,0.406/0.229,0.224,0.225`; `/255`; first output + channel-0 + min-max (rembg; `sigmoid` per export `hasSigmoid` false; `--mean/--std`); `inputSize=1024`.** **license `other`/Bria RMBG-2.0 non-commercial CC-BY-NC-4.0 `gated`; NOT MIT.** **NOT rmbg3.** `docs/RMBG2.md`. |
| **`rmbg2_fp16`** | `rmbg2_fp16.onnx` | `briaai/RMBG-2.0 onnx/model_fp16.onnx` / rembg | RMBG-2.0 **fp16**; `elem_type` read; float32 IO + fp16 weights **verify**; `inputSize=1024`; `hasNorm`; not sigmoid-asserted; gated may need token. |
| **`birefnet`** | `birefnet.onnx` | **`ZhengPeng7/BiRefNet`** + `onnx-community/BiRefNet-ONNX onnx/model.onnx`/`model_fp16` | BiRefNet; `[1,3,1024,1024]`; `input_image→output_image`; ImageNet; `/255`; **`sigmoid` then min-max**; `hasSigmoid`; **MIT**. `docs/BiRefNet.md`. **"bitrefnet"=BiRefNet.** |
| **`birefnet-lite`** | `birefnet-lite.onnx` | `onnx-community/BiRefNet_lite-ONNX onnx/model.onnx`/`model_fp16` (`ZhengPeng7/BiRefNet_lite`) | BiRefNet-Lite; same; MIT. |
| **`ben2`** | `BEN2_Base.onnx` (`ben2.onnx`) | **`PramaLLC/BEN2` `BEN2_Base.onnx`** | **BEN2 Background Erase Network 2; CGM; `[1,3,1024,1024]`; `/255`; NO mean/std `0/1`; min-max; NOT sigmoid; `refine_foreground` not re-implemented; `0.5/1.0`... no; `hasNorm 0/1`. MIT.** `docs/BACKGROUND_REMOVAL_MODELS.md`. |
| **`isnet-general-use`** | `isnet-general-use.onnx` | `danielgatis/rembg` v0.0.0 | ISNet; `0.5/1.0`; MIT. |
| *(any `.onnx`)* | `--model-file`/`--model-dir` | yours | any **single-input `[N,3,H,W]`, single-mask-output rank 2/3/4** ONNX; `--mean/--std`; `--gpu`. |

**Removed:** `bria_rembg3` (rembg3) — **not supported.** (`briaai/RMBG-3.0` diffusers not ONNX; **RMBG-2.0 `rmbg2` is the supported Bria model.**) 

**`rmbg2`+`birefnet-lite`+`ben2`+`birefnet` real-weights tested on real images → RGBA; quantitative accuracy not benchmarked.**

```powershell
.\fetch-models.bat -Models rmbg2,rmbg2_fp16,birefnet,birefnet-lite,ben2
.\dist\Rembgcpp-windows-x64\Rembgcpp.exe -i in.jpg -o out.png --model-dir .\models --model rmbg2
```

---

## ML pipeline (exactly what code does)
ONNX input name + shape read; `[N,3,H,W]`; dynamic→`inputSize` (**1024 for rmbg2**; else 320; model-fixed wins); **BGR→RGB**; `resize`; `/255`→[0,1]; `(x-mean)/std` (**`--mean`/`--std`; per-model `hasNorm`; `std==0`→1**); NCHW f32 (**fp16 `elem_type` supported**); CPU ORT + `--gpu` providers; **first output** rank 2/3/4; **`sigmoid` (`hasSigmoid`) then min-max→[0,1]**; bilinear; resize; `CV_8UC1 255`; merge alpha; RGBA PNG. **No model re-implementation; no download inside binary; no `trust_remote_code`.** 

---

## **All arguments** (`Rembgcpp --help`; `--list-models`)

### Required (unless `--help`/`--list-models`)
| arg | meaning |
|-----|---------|
| `-i, --input <path\|->` | input image (`-` stdin; OpenCV JPEG/PNG/BMP/TIFF…). |
| `-o, --output <path\|->` | output PNG RGBA (`-` stdout; verbose suppressed). |

### Core
| arg | default | meaning |
|-----|---------|---------|
| `-h, --help` | — | help. |
| `-v, --verbose` | off | detailed info (model, provider, shapes, `[gpu]`). |
| `--list-models` | — | print registered models + search path. |
| `--ml` | (ML default) | force ML on. no-op. |
| `--grabcut` | off | GrabCut instead of ML. |
| `--gpu` | off | **CUDA→DirectML→DML(no fusion)→Vulkan→CPU.** `docs/GPU.md`. |
| `--gpu-device <n>` | `0` | CUDA/DirectML adapter index. |
| `--ort-log-level <0-4>` | 3 | ONNX Runtime log severity; **3=ERROR silences ORT `Shape mismatch`/`MergeShapeInfo` warnings**; 2=WARNING, 4=FATAL, 0/1 verbose. |

### ML model selection
| arg | default | meaning |
|-----|---------|---------|
| `--model <path\|name>` | — | ONNX path OR registered (`rmbg2`,`rmbg2_fp16`,`birefnet`,`birefnet-lite`,`ben2`,`isnet-general-use`,…). |
| `--model-file <path>` | — | **explicit ONNX file; overrides `--model`.** |
| `--model-dir <dir>` | — | **base models directory; searched first.** |
| `--mean <r,g,b>` | model/`0.5,0.5,0.5` | `(x-mean)/std`, RGB; `--mean 0.485,0.456,0.406`; `--mean 0,0,0` (ben2); `--mean 0,0,0`. |
| `--std <r,g,b>` | model/`1.0,1.0,1.0` | `--std 0.229,0.224,0.225`; `--std 1,1,1`; `std==0`→1. |
| env `REMBGCPP_MODEL_DIR` | — | model search dir. |
| env `REMBGCPP_WITH_ML=OFF` (build) | ON | compile without ORT. |

### GrabCut
| arg | default | meaning |
|-----|---------|---------|
| `-q, --quality <fast\|balanced\|quality>` | `balanced` | preset; `fast`(5,blur,0.5x),`balanced`(8,guided,1x),`quality`(12,guided,1.5x). |
| `-n, --iterations <1-20>` | 8 / preset | `grabCut`. |
| `-m, --margin <px>` | auto `max(5,dim/50)` | inset; clamped. |
| `-e, --edge-mode <blur\|bilateral\|guided>` | `guided` | guided(ximgproc; else bilateral); `bilateral`; `blur`. |

### `--gpu` (provider) 
CUDA→DirectML→DML(no fusion)→Vulkan→CPU; ORT-only; **`docs/GPU.md`**; CPU OpenCV always. `--gpu-device <n>` selects the adapter. DirectML needs the `Microsoft.ML.OnnxRuntime.DirectML` package + `DirectML.dll` (staged by `fetch-windows-deps.ps1`; do not rely on the old `System32\DirectML.dll`).

### `fetch-models.ps1` args
`-Models` (`rmbg2`,`rmbg2_fp16`,`birefnet`,`birefnet-lite`,`birefnet-lite-fp16`,`birefnet-general`,`birefnet-general-lite`,`ben2`,`ben2-base`,`all`,`none`,comma-lists); `-ModelDir` (**inside repo**). `fetch-models.bat` passes `%*`. `-ExecutionPolicy Bypass`. 

### Exit codes
`0` success; non-zero error (missing input/model/runtime lib, ORT failure after fallback, etc.). 

---

## Examples
```powershell
Rembgcpp -i in.jpg -o out.png                                   # ML default (+ --model...)
Rembgcpp -i in.jpg -o out.png --model-dir .\models --model rmbg2
Rembgcpp -i in.jpg -o out.png --model-file .\models\rmbg2_fp16.onnx --gpu
Rembgcpp -i in.jpg -o out.png --model birefnet --model-dir .\models --gpu -v
Rembgcpp -i in.jpg -o out.png --model ben2 --model-dir .\models
Rembgcpp -i in.jpg -o out.png --grabcut -q quality -n 12 -e guided -m 20
Rembgcpp -i in.jpg -o out.png --model rmbg2 --mean 0.485,0.456,0.406 --std 0.229,0.224,0.225
type in.jpg | Rembgcpp -i - -o - > out.png        # cmd; PS7 use -AsByteStream / cmd
```

---

## GitHub upload (prepared; nothing pushed; no secrets)

**Upload these** (all source, docs and config; no binaries, no model weights):

```
.gitattributes  .gitignore  LICENSE  README.md  README-WINDOWS.md
CONTRIBUTING.md  FORKING.md  INTEGRATION.md  GIT_COMMIT_POLICY.md
CMakeLists.txt  Makefile  build-windows.bat  fetch-models.bat
Dockerfile.ubuntu  Dockerfile.ubuntu-arm64
src/rembg.cpp
scripts/fetch-models.ps1  scripts/fetch-windows-deps.ps1
docs/MODELS.md  docs/RMBG2.md  docs/BiRefNet.md
docs/BACKGROUND_REMOVAL_MODELS.md  docs/GPU.md
tests/README.md  tests/fixtures/README.md  tests/fixtures/sample.png
.github/workflows/build.yml
```

**Skip these** (generated, downloaded or machine-local — already in `.gitignore`):

```
dist/            built exe + DLLs + DirectML.dll (publish as a GitHub Release instead)
build/ build-cmake/   object files, CMake cache
third_party/     OpenCV, ONNX Runtime, DirectML, .nupkg downloads
models/          *.onnx weights (rmbg2_fp16.onnx, birefnet.onnx, ben2.onnx, …)
.tmp/ .pip-cache/ .venv/   temp files, pip cache, Python venv
*.exe *.dll *.lib *.obj *.pdb   binaries
.env* and keys   secrets
```

Optional: the upstream `.github/workflows/claude*.yml` templates are not used by this project — skip them unless you actually run Claude Code on GitHub.

```powershell
git add .
git commit -m "Rembg.Cpp"
git remote add origin <url>
git push -u origin main
```

## License
**Rembg.Cpp MIT** + upstream `bg-remover` MIT + `aimann_rembg` MIT; **OpenCV Apache-2.0; ONNX Runtime MIT; model weights separate** (ISNet MIT; **RMBG-2.0 `other`/Bria non-commercial `gated`; BiRefNet MIT; BEN2 MIT; verify per variant**); no rembg3. `LICENSE`.
