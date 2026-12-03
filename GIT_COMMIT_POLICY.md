# Git Commit Policy — `Rembgcpp`

This policy governs commits to `Rembgcpp`. It is **hard rule compatible**: it never requires writing anything outside this repository folder. **Do not download / add / delete files outside this folder**; `git` operations run inside; nothing outside is staged/committed; no secrets; no rewriting shared history.

If instructions elsewhere conflict with this document, **this document wins** (it reflects the maintainer's requirements), unless a higher-priority instruction explicitly overrides it.

---

## 1. Scope & boundaries

- **Repository root**: `F:\Work\AI\TestProjects\Rembgcpp`. Only files inside are tracked. No submodule adds pulling external code unreviewed. No `git clone` of others' repos into tracked paths (deps go to ignored `third_party/`, inside repo). 
- **Nothing outside this folder** is added/deleted/downloaded/modified; commits never include `../`. `git fsck`; `git status`.
- **`.gitignore`**: `build/`, `build-*/`, `dist/`, `third_party/_downloads/`, `third_party/_opencv_extract/`, `third_party/opencv/`, `third_party/onnxruntime/`, `.venv/`, `.pip-cache/`, `.tmp/`, `*.obj`, `*.exe`, `*.dll`, `*.lib`, `*.pdb`, `*.exp`, `*.ilk`, `CMakeCache.txt`, `CMakeFiles/`, `cmake_install.cmake`, `*.cmake` (generated, NOT `CMakeLists.txt`), `Makefile` generated… (careful: top-level `Makefile` tracked; ignore `CMakeFiles`, `cmake-build-*`). `NUL`. 
- **Do NOT ignore** source `src/`, `tests/fixtures/`, `docs/`, `scripts/`, `CMakeLists.txt`, `Makefile`, `*.bat`, `*.ps1`, `*.md`, `LICENSE`. `tests/fixtures/rmbg2.onnx` (synthetic, labeled) **tracked**.
- **Never commit** secrets/tokens/keys/passwords, `.env`, `git-credentials`, `id_rsa`, `*.pem`, ONNX **model weights** (unless explicitly approved & <size; not by default), `third_party` downloads, venvs, caches, binaries. (HF/Bria/OpenCV/ONNX Runtime licenses noted separately; not secrets.)

## 2. Identity

- Commits use repo `user.name`/`user.email`. Currently `Daoist LastWish <pallavnawani@gmail.com>`. If unset, `git config user.name`/`user.email` **inside repo only** (not global). No fake identities. 
- **`git` does NOT add "Co-authored-by" trailers or AI attribution unless requested.** (No hidden co-author lines.) 

## 3. Branching

- `main` = stable renamed `Rembgcpp`. 
- Feature branches `type/short-desc`, e.g. `feat/windows-port`, `feat/bria-rembg3`, `rename/rembgcpp`, `build/windows-msvc`, `docs/windows`. 
- **This task branch**: `feat/rembgcpp-windows-bria-rembg3`. 
- **No rewriting shared history.** No `push --force` to `main`; no `git filter-branch`/`filter-repo` on shared; no `git reset --hard` discarding others' work. `git mv` for renames (recorded). Merge `--no-ff` or squash per maintainer; **never merge unreviewed.** 

## 4. Commit message format — Conventional Commits

```
<type>(<scope>): <subject>

[optional body: what & why, not how; wrap ~72]

[optional footer: BREAKING CHANGE: ... ; Refs: #... ; Reviewed-by: ... ; Signed-off-by: Name <email>]
```

**Types**: `feat`, `fix`, `docs`, `build`, `ci`, `refactor`, `perf`, `test`, `chore`, `style`, `revert`. 

**Scope**: `Rembgcpp`, `windows`, `rename`, `rmbg2`, `model`, `ml`, `grabcut`, `cli`, `build`, `cmake`, `make`, `docker`, `ci`, `docs`, `tests`, `source`, `onnx`, `fork`. 

**Subject**: imperative, lowercase-ish, no period, ≤ ~72 chars, concise. 

### Examples

```
rename!: rename bg-remover to Rembgcpp

Project, binary (Rembgcpp / Rembgcpp.exe), source
(src/bg-remover.cpp -> src/rembg.cpp), build targets, Docker
images, workflow assets, Ort::Env name, CLI text all renamed. Upstream
artisan-build/bg-remover attribution + MIT LICENSE preserved; git
origin unchanged. git mv used.

BREAKING CHANGE: binary is now Rembgcpp; no `bg-remover` name.
```

```
feat(windows): port to Windows MSVC (NOMINMAX, _O_BINARY, ORTCHAR_T)

- NOMINMAX + WIN32_LEAN_AND_MEAN; include io.h/fcntl.h; _setmode _O_BINARY
- Ort::Session takes ORTCHAR_T* (wchar_t on Windows); convert UTF-8->UTF-16
  via MultiByteToWideChar; support flat vs onnxruntime/ headers
- __has_include guards; std::max/min; clamp GrabCut rect; C++17;
  /EHsc /utf-8 /D_CRT_SECURE_NO_WARNINGS; app-local DLLs; no emoji output
```

```
feat(rmbg2): add first-class rmbg2 model support

model registry; `--model rmbg2` -> rmbg2.onnx; search
$REMBGCPP_MODEL_DIR/models; `--list-models`. Not bundled; upstream
briaai/RMBG-3.0 is diffusers->convert ONNX; default 0.5/1.0 + --mean/--std;
accuracy unverified; license separate. synthetic tests/fixtures
rmbg2.onnx (not weights).
```

```
build(windows): add build-windows.bat + CMake + fetch-windows-deps.ps1

MSVC VsDevCmd raw cl AND CMake/Ninja; stage dist Rembgcpp-windows-x64
+ DLLs; deps downloaded INSIDE repo; TMP/TEMP inside; no system installs.
ONNX Runtime 1.19.2 via NuGet (microsoft/onnxruntime GH 404); OpenCV 4.10.0.
```

```
ci(windows): add Windows MSVC job + rename assets to Rembgcpp
```

```
docs(windows): add README-WINDOWS, ANALYSIS/PLAN/CHECKLIST, MODELS, ...
```

```
test(windows): synthetic rmbg2.onnx fixture + RGBA checks
```

## 5. Sign-off (DCO-style)

- **Recommended**: `Signed-off-by: Name <email>` footer (Developer Certificate of Origin) on every commit. `git commit -s`. Here: `Signed-off-by: Daoist LastWish <pallavnawani@gmail.com>`. Not mandatory in this local exercise but preferred. 
- Only sign what you actually authored/reviewed. 

## 6. What goes in ONE commit

- **One logical change.** Rename in its own commit (`git mv`, no behavior change). Windows source portability separate from `rmbg2`. Build-script vs CI vs docs separate. Tests with the feature they test. 
- **No drive-by** unrelated edits; no formatting-only mixed with logic. 
- **No generated artifacts**, no `dist/`, no `third_party`, no `.venv`, no `*.exe`, no downloaded model weights. 
- **No partial/WIP** committed to `main`; feature branch may have WIP clearly labeled, squashed before merge. 
- **Atomic & reversible**: `git revert <sha>` should cleanly undo. 

## 7. Pre-commit checks (required before every commit)

1. `git status` — only intended inside-repo paths; nothing outside; `.gitignore` applied. 
2. `git diff --staged` review; **no secrets**; no absolute outside paths; no `../`. 
3. Source builds; on Windows `build-windows.bat` / CMake still works; `--help`; `--list-models`; `--grabcut`; `--model rmbg2` (with `REMBGCPP_MODEL_DIR` + synthetic fixture); output PNG RGBA. 
4. Linux/macOS paths not broken (`#ifdef`, Makefile/Docker `Rembgcpp`, no new Windows-only includes outside `#ifdef _WIN32`). 
5. **Rename completeness**: no leftover `bg-remover` binary/name except upstream attribution `artisan-build/bg-remover`; `src/bg-remover.cpp` renamed. 
6. Honesty: don't claim unrun checks; `rmbg2` accuracy/weights not claimed; **"not executed"** items labeled in `CHECKLIST.md`. 
7. **Rule recheck**: nothing downloaded/added/deleted outside this folder. 

## 8. Commit mechanics (non-interactive, inside repo)

```powershell
git -C F:\Work\AI\TestProjects\Rembgcpp add <paths>     # only inside repo
git commit -s -m "type(scope): subject" -m "body"
# set TMP/TEMP inside if scripting git hooks; no external downloads
```

No `push` is performed unless the maintainer asks. No `git config --global`. No `git update-index` tricks hiding content. No `--no-verify` to skip checks. 

## 9. Line endings & encoding

- `*.cpp/h` LF; `*.bat` CRLF; `*.ps1` UTF-8 BOM optional; Markdown UTF-8; `/utf-8` for MSVC. No committed CRLF-only conflicts; `.gitattributes` optional. Source is MSVC-`/utf-8`-clean; **no emoji in output**. 

## 10. `git mv` for renames

- `git mv src/bg-remover.cpp src/rembg.cpp`; update all references in the SAME commit; don't delete-then-add. 

## 11. Non-goals

- Not committing build outputs. Not vendoring `third_party`. Not renaming the upstream GitHub remote. Not rewriting upstream history. Not hiding failures. Not adding hooks that download outside. Not a `GIT_COMMIT_POLICY`-bypass. 

## 12. This exercise

- We created repo content inside `F:\Work\AI\TestProjects\Rembgcpp`, cloned upstream INTO it, committed **only inside**. We did **not** push (no `origin` write). `origin` remains `https://github.com/artisan-build/bg-remover.git`. 
- We applied this policy to produce the commits below (see `git log`).
