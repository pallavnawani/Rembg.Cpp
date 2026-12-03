# Contributing to Rembg.Cpp

## Rules
- **Do not download / add / delete any file or directory outside this repository.** All downloads, venvs, caches, temp, builds, outputs, models inside. No system-wide installs. No modifying system settings.
- **No secrets** committed. No model weights committed (`models/`,`third_party/` ignored).
- Keep Windows + Linux/macOS working; keep CLI contract; don't reintroduce `bria_rembg3`.
- **C++17**, MSVC `/utf-8`, `NOMINMAX`, ORT `ORTCHAR_T`, etc. See `README-WINDOWS.md`.
- **Rename**: `Rembg.Cpp`, binary `Rembgcpp`.

## Commits
Follow **[GIT_COMMIT_POLICY.md](GIT_COMMIT_POLICY.md)** (Conventional Commits; `git mv`; `Signed-off-by`; inside-repo only; no push w/o maintainer; no rewrite; pre-commit checks; honest — **`--gpu` CUDA/Vulkan not GPU-verified**; `rmbg2` license; accuracy not claimed).

## Build & test
```powershell
.\build-windows.bat
.\dist\Rembgcpp-windows-x64\Rembgcpp.exe --help
.\dist\Rembgcpp-windows-x64\Rembgcpp.exe -i tests\fixtures\sample.png -o .tmp\o.png --grabcut
```
Download models inside repo: `.\fetch-models.bat -Models rmbg2,birefnet,birefnet-lite,ben2`.
