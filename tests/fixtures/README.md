# Fixtures

- `sample.png` — synthetic 96×96 RGB test image (Pillow; dark bg + light square).

Real ONNX segmentation weights are **not** committed. `rmbg2`, `rmbg2_fp16`, `birefnet`, `birefnet-lite`, `ben2`, … are downloaded **inside `<repo>\models\`** via `scripts\fetch-models.ps1`, or supplied with `--model-file` / `--model-dir`. See `docs/RMBG2.md`, `docs/BiRefNet.md`, `docs/MODELS.md`.

`rmbg2` upstream `briaai/RMBG-2.0` is BiRefNet + ONNX; **not** RMBG-3 (`briaai/RMBG-3.0`; `bria_rembg3` support removed).
