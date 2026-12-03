# Tests — `Rembg.Cpp` (`Rembgcpp`)

Manual/offline smoke tests on Windows. **No network needed** for `--grabcut`. Everything inside this repo. Checklist `CHECKLIST.md`; report `EXECUTION-REPORT.md`.

## Fixtures (`tests/fixtures/`)

- `sample.png` — synthetic 96×96 RGB test image (Pillow; dark bg + light square). Generated inside repo.

## Windows smoke test

```powershell
$exe = ".\dist\Rembgcpp-windows-x64\Rembgcpp.exe"   # or your build output

& $exe --help
& $exe --list-models

# GrabCut (no model)
& $exe -i tests\fixtures\sample.png -o .tmp\out_grabcut.png --grabcut

# ML real ONNX (downloaded inside repo): .\fetch-models.bat -Models rmbg2,rmbg2_fp16,birefnet,birefnet-lite,ben2
& $exe -i tests\fixtures\sample.png -o .tmp\out_rmbg2.png --model-dir .\models --model rmbg2_fp16 -v

# verify RGBA PNG (repo-local venv with pillow)
.\.venv\Scripts\python.exe -c "from PIL import Image; print(Image.open('.tmp/out_rmbg2.png').mode)"   # RGBA
```

## What is verified

- `[x]` `--grabcut`, `--help`, `--list-models`, builds.
- `[x]` real `rmbg2_fp16`/`birefnet`/`birefnet-lite`/`ben2` ONNX → RGBA (run real images).
- `[x]` **`--gpu` verified on a real GPU (RTX 3060 Ti)**: CUDA skipped → **DirectML** used → `rmbg2_fp16` 167.8 s CPU vs 13.1 s GPU; full `birefnet`/`birefnet-lite` fall back to DML with graph fusion off; Vulkan skipped (no official EP in ORT 1.19.2); CPU still the final fallback. See `docs/GPU.md`.
- `[ ]` quantitative accuracy benchmarks.
