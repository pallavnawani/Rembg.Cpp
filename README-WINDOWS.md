# Rembg.Cpp on Windows (`Rembgcpp.exe`)

`Rembgcpp` is ported to **Windows x64**. It builds with **MSVC (Visual Studio 2022, v143)**, C++17, producing `Rembgcpp.exe`, and runs on Windows 10/11 x64. Output is 8-bit RGBA PNG.

> **Hard rule honored:** *Do not download / add / delete any files or directory outside this folder.* All dependency downloads (`scripts\fetch-windows-deps.ps1`), venvs, pip caches, temp dirs, object files, binaries, and outputs are created **inside this repository**. Build scripts set `TMP`/`TEMP`/`TMPDIR` inside the repo and never touch system locations. No system-wide `winget`/`choco`/`vcpkg` installs; Visual Studio, MSYS2, curl, tar, and 7-Zip are used as pre-installed read-only tools.

## What "ported to Windows" changed (source-level)

The upstream `bg-remover` only shipped Linux/macOS. In `src/rembg.cpp` (renamed from `bg-remover.cpp`):

| Issue | Upstream | `Rembgcpp` (Windows) |
|-------|----------|--------------------------|
| `max`/`min` macros | `std::max` unqualified | `#define NOMINMAX` + `std::max/std::min`, `WIN32_LEAN_AND_MEAN` |
| Binary-safe pipes | `_setmode` w/o headers | `#ifdef _WIN32 #include <io.h> <fcntl.h> _setmode(_fileno(...),_O_BINARY)` |
| **ONNX Runtime path type** | `session(env, modelPath.c_str(), ...)` (fails on MSVC; Windows uses `wchar_t`) | `ORTCHAR_T` + `toOrtPath()`; **UTF-8→UTF-16** `MultiByteToWideChar(CP_UTF8,...)`; flat vs `onnxruntime/` header `__has_include` |
| ONNX header layout | `<onnxruntime/onnxruntime_cxx_api.h>` only | `__has_include(<onnxruntime/onnxruntime_cxx_api.h>)` else `<onnxruntime_cxx_api.h>` |
| `__has_include` | unguarded | `#if defined(__has_include)` |
| emoji output `✅` | UTF-8 source + emoji | plain `OK ... ->`; `/utf-8` for MSVC; `_CRT_SECURE_NO_WARNINGS` |
| C++ standard | C++14 | **C++17** (MSVC `/std:c++17`, `std::filesystem`); GNU `-std=c++17` |
| GrabCut rect on tiny images | could go negative | clamped inset + `std::max(1,...)` |
| Windows app-local runtime | n/a | `VsDevCmd` + app-local `vcruntime140*.dll`/`msvcp140*.dll`, `onnxruntime*.dll`, `opencv_world4100.dll`; `NOMINMAX`,`_WIN32_WINNT=0x0A00` |
| model path | `char*` | wide `ORTCHAR_T*`; registered names + `REMBGCPP_MODEL_DIR` + `models\` next to exe |
| exe name | `bg-remover` | **`Rembgcpp.exe`** |
| `stoi`, `sscanf`, `size_t` casts | fine on GCC | MSVC-clean casts; `_CRT_SECURE_NO_WARNINGS` |

Everything else (CLI flags, GrabCut pipeline, ML preprocessing, output contract) is unchanged.

## Prerequisites

- **Visual Studio 2022** (Community/Build Tools) with **"Desktop development with C++"**: MSVC v143 + a Windows 10/11 SDK. `cl.exe`, `link.exe`, `VsDevCmd.bat`. (We build on VS 2022 17.x / MSVC 14.4x; toolset 14.3+ also OK. MinGW-w64 UCRT64 can compile the source but prebuilt OpenCV is MSVC — **MSVC is the supported Windows path**.)
- **OpenCV 4.10.0** Windows prebuilt (`opencv_world4100`, incl. contrib/ximgproc `opencv_world`).
- **ONNX Runtime 1.19.2** win-x64 (headers + `onnxruntime.lib` + `onnxruntime.dll` + `onnxruntime_providers_shared.dll`).
- `curl.exe`, `tar.exe`, **7-Zip** (for `fetch-windows-deps.ps1`). `git`. **CMake** + **Ninja** only if using the CMake path.
- For local testing of fixtures, a **Python 3.10+ venv inside the repo** (`.venv`) with `pillow` + `onnx` (optional).

## Layout (all inside this repo)

```
third_party\
  _downloads\                 # fetched archives (inside repo)
  opencv\build\x64\vc16\...   # OpenCV prebuilt (vc16; vc17 used if present)
  onnxruntime\build\native\include\...
  onnxruntime\runtimes\win-x64\native\onnxruntime.lib / onnxruntime.dll / onnxruntime_providers_shared.dll
build\windows-x64\            # intermediates
dist\Rembgcpp-windows-x64\ # FINAL: Rembgcpp.exe + DLLs + models\ + LICENSE
.tmp\                         # TMP/TEMP inside repo
```

## Build — Option A: batch script (no CMake needed)  [verified]

```bat
rem Fetch deps inside the repo (downloads ONLY into .\third_party):
powershell -ExecutionPolicy Bypass -File scripts\fetch-windows-deps.ps1

rem Build + stage dist\Rembgcpp-windows-x64\Rembgcpp.exe + runtime DLLs:
build-windows.bat

rem optional args: build-windows.bat "C:\Program Files\Microsoft Visual Studio\2022\Community" build\win
```

`build-windows.bat` auto-detects `VsDevCmd.bat`, sets `TMP`/`TEMP` inside the repo, calls `cl`, and stages `dist\`. Equivalent raw command it runs:

```bat
call "...\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
cl /nologo /std:c++17 /O2 /EHsc /W3 /DWITH_ML /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0A00 /utf-8 ^
   /I"third_party\opencv\build\include" /I"third_party\onnxruntime\build\native\include" ^
   src\rembg.cpp /Fe:dist\Rembgcpp.exe ^
   /link /LIBPATH:"third_party\opencv\build\x64\vc16\lib" /LIBPATH:"third_party\onnxruntime\runtimes\win-x64\native" opencv_world4100.lib onnxruntime.lib
```

## Build — Option B: CMake + Ninja  [verified]

```powershell
# cmake/ninja available on PATH, or use a repo-local .venv:
.\.venv\Scripts\pip.exe install --cache-dir .pip-cache cmake ninja

cmd /c '"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\Tools\VsDevCmd.bat" -arch=x64 -no_logo && cmake -S . -B build-cmake -G Ninja -DCMAKE_BUILD_TYPE=Release -DOpenCV_DIR=third_party/opencv/build/x64/vc16/lib -DREMBGCPP_ONNXRUNTIME_ROOT=third_party/onnxruntime && cmake --build build-cmake'
```

With `-G "Visual Studio 17 2022" -A x64`, run `cmake --build build-cmake --config Release`. CMake copies ONNX Runtime + `opencv_world4100.dll` next to the exe (`POST_BUILD`).

Disable ML: `-DREMBGCPP_WITH_ML=OFF` (then no ONNX Runtime needed; `--grabcut` still works; `--model` errors at runtime).

## Runtime DLLs (next to `Rembgcpp.exe`)

`opencv_world4100.dll`, `onnxruntime.dll`, `onnxruntime_providers_shared.dll` (+`onnxruntime_providers_cpu.dll` if present), `opencv_videoio_ffmpeg4100_64.dll` (optional video I/O; not needed for PNG/JPEG/BMP/TIFF), MSVC runtime (`vcruntime140.dll`,`vcruntime140_1.dll`,`msvcp140.dll`,`msvcp140_1.dll`,`msvcp140_2.dll`, staged app-local **or** install *Microsoft Visual C++ 2015-2022 Redistributable x64*).

**ONNX Runtime is required at load time even for `--grabcut`.**

## Run

```powershell
.\Rembgcpp.exe --help
.\Rembgcpp.exe --list-models

# ML (default): registered name `rmbg2` -> .\models\rmbg2.onnx (or $REMBGCPP_MODEL_DIR / <exe-dir>\models\rmbg2.onnx)
.\Rembgcpp.exe -i photo.jpg -o out.png --model rmbg2 -v

# ML with an explicit ONNX path
.\Rembgcpp.exe -i photo.jpg -o out.png --model C:\models\u2net.onnx
.\Rembgcpp.exe -i photo.jpg -o out.png --model-file C:\models\u2net.onnx        # explicit file (overrides --model)
.\Rembgcpp.exe -i photo.jpg -o out.png --model-dir .\models --model rmbg2  # base models dir + name
.\Rembgcpp.exe -i photo.jpg -o out.png --model-dir .\models --model ben2          # BEN2_Base.onnx; no mean/std 0/1

# GrabCut (no model)
.\Rembgcpp.exe -i photo.jpg -o out.png --grabcut -q quality

# GPU: CUDA -> DirectML -> CPU. DirectML works on any DX12 GPU with no CUDA install.
.\Rembgcpp.exe -i photo.jpg -o out.png --model-dir .\models --model rmbg2_fp16 --gpu
.\Rembgcpp.exe -i photo.jpg -o out.png --model-dir .\models --model birefnet --gpu --gpu-device 0 -v

# pipes (binary-safe on Windows; NUL not relevant, stdin/stdout switched to _O_BINARY)
Get-Content photo.jpg -AsByteStream | .\Rembgcpp.exe -i - -o - > out.png   # PowerShell 7; use `cmd /c "type photo.jpg | ..."` in cmd.exe
```

Env: `REMBGCPP_MODEL_DIR=<dir>` adds an ONNX model search path. `REMBGCPP_WITH_ML=OFF` at build disables ML.

## `rmbg2` on Windows

`rmbg2` is registered; place an **ONNX segmentation** export at `dist\Rembgcpp-windows-x64\models\rmbg2.onnx` (or `$REMBGCPP_MODEL_DIR\rmbg2.onnx`, or `models\rmbg2.onnx`, or pass `--model C:\path\rmbg2.onnx`). **Weights are not bundled.** Upstream `briaai/RMBG-3.0` is diffusers/safetensors — convert to ONNX. Tune `--mean/--std` to your export; verify accuracy yourself. `tests\fixtures\rmbg2.onnx` is a **synthetic test fixture**, not Bria weights. See [docs/MODELS.md](docs/MODELS.md).

## Windows path notes

- Windows paths, spaces, and UTF-8 model paths are supported; ONNX Runtime receives UTF-16 (`ORTCHAR_T`). Input/output images use OpenCV `imread/imwrite`.
- On `cmd.exe`, quote paths with spaces. On PowerShell, mind `$` and backtick escaping.
- Binary-safe stdin/stdout uses `_setmode(...,_O_BINARY)`; on PowerShell prefer `-AsByteStream`/`cmd /c type`, or write to a file.

## What is NOT done on Windows

- No MSI/NSIS installer (zip + app-local DLLs instead). No Authenticode signing. No Windows ARM64 prebuilt (source portable; only win-x64 ONNX Runtime staged). No OpenCV static; `opencv_world4100.dll` is app-local. No `--grabcut`-without-ONNX-Runtime load-time trick (matches upstream). GitHub Actions Windows job added but not executed here (see CHECKLIST.md).

## License

MIT for `Rembgcpp` + upstream `bg-remover`. OpenCV Apache-2.0; ONNX Runtime MIT; model weights separate. See [LICENSE](LICENSE).
