# Background-removal networks — investigation for `Rembgcpp`

What can be added **easily**? `Rembgcpp` needs (see `docs/MODELS.md`):

> **ONNX Runtime 1.19.2 CPU** · single image input `[N,3,H,W]` float32 · model's `H,W` (falls back `320`, `batch=1`,`C=3`) · **BGR→RGB** · `resize` · `/255`→[0,1] · `(x-mean)/std` (per-preset/default `0.5`/`1.0`, `--mean/--std`, per-model `hasNorm`) · **NCHW** · one **first output** · rank 2/3/4 · **min-max→[0,1]** · **bilinear** resize to original · alpha · RGBA PNG. No GPU. No multi-input. No recurrent state. No diffusion pipeline. optional per-model `sigmoid` (`hasSigmoid`, e.g. BiRefNet) then min-max; no other extra stage.

Findings (2026-12-02; HF API + model `README`/`*.py`; **accuracy NOT independently benchmarked here**). Nothing downloaded except reading; no writes outside repo.

---

## BEN family (`PramaLLC`, "Background Erase Network")

**"ben" in the question = BEN / BEN2 / BEN3.** (`PramaLLC`, arXiv **2501.06230**; BEN3 arXiv 2611.38399 + 2510.21605.) BEN2 repo `PramaLLC/BEN2`, **MIT**; `ben2` python lib; **Confidence Guided Matting (CGM)** refiner. 

| model | ONNX? | license | format | normalization | add easily? |
|-------|-------|---------|--------|---------------|-------------|
| **PramaLLC/BEN** (BEN Base) | **No** (`BEN_Base.pth`, no `onnx` tag; `inference.py` uses `model.BEN_Base()`) | **Apache-2.0** | PyTorch | (not ONNX; convert yourself; **unknown exact**) | Not without ONNX conversion; outputs `mask`+`foreground`. |
| **PramaLLC/BEN2** ("BEN2 Base", **Background Erase Network 2**) | **YES — `BEN2_Base.onnx`** (~223 MB, LFS; `onnx_run.py` uses `onnxruntime.InferenceSession`) | **MIT** | ONNX single `X`, output `outputs[0]`; `PramaBEN_Base` | **`/255`→[0,1]; NO mean/std**; `Resize((1024,1024))`; **`[1,3,1024,1024]`**; output min-max `(r-mi)/(ma-mi)`, bilinear `F.interpolate`, `*255`, `putalpha`; CGM refiner inside graph | **YES — easiest; ADDED.** Registered **`ben2`→`BEN2_Base.onnx`**, `hasNorm` **`0,0,0`/`1,1,1`**; `--mean 0,0,0 --std 1,1,1`. Use `--model-file ...\BEN2_Base.onnx` or `--model-dir <dir> --model ben2`. |
| **PramaLLC/BEN3** ("ben3", Background... / **video**) | **No ONNX listed** (`pytorch`, `pytorch_model_hub_mixin`, `dinov3`, `multi-hypothesis`, `video-background-removal`, `mask-generation`; `BEN3.py`; no `onnx` tag) | **MIT** | PyTorch | **unknown** (not ONNX; **multi-hypothesis** output; **video**; `dinov3`) | **Not easily** without ONNX export + confirming single-mask output + video handling. Investigate. |

### BEN2 reference `onnx_run.py` (official) vs `Rembgcpp`

- `transforms.Resize((1024,1024))` + `transforms.ToTensor()` (`[0,1]`, C=3) → `session.run(None, {input_name: img})`. **Our** `read input_shape`→`1024`, BGR→RGB→`/255`, `mean=0,std=1`. (`onnx_run.py` doesn't `.convert("RGB")`; our app forces RGB.)
- `postprocess_image`: `unsqueeze`, `F.interpolate(size=[w,h],mode='bilinear')`, **min-max**, `*255`, `permute`, `uint8`, `squeeze`, `mask.resize`, `putalpha`. **Our** min-max + `CV_8UC1 255` + `resize` + alpha. 
- **NOT re-implemented**: `refine_foreground=True/False` **extra** post-processing stage from the `ben2` Python API (`BEN_Base.inference(..., refine_foreground=...)`); `onnx_run.py` (raw ONNX) doesn't use it. **No `model.safetensors`/`.pth`** loading; **ONNX `BEN2_Base.onnx` only**; **no CGM source reimplementation** (it's in the ONNX graph); no **video** (`segment_video`); no batch; no GPU provider. 
- **Unverified in `Rembgcpp`**: we did not download `BEN2_Base.onnx`; **accuracy on real BEN2 not tested here**. Code-path would use the same pipeline; honest "added alias" only. (A synthetic `BEN2_Base.onnx` `ReduceMean` smoke test verified alias→ORT→RGBA, not segmentation.) Check BEN2 MIT + `refine_foreground` semantics for production.

**To use BEN2 now** (place `BEN2_Base.onnx` inside repo `models\` or use `--model-dir`):

```powershell
.\Rembgcpp.exe -i photo.jpg -o out.png --model-dir .\models --model ben2
# equivalent explicit file + norm:
.\Rembgcpp.exe -i photo.jpg -o out.png --model-file .\models\BEN2_Base.onnx --mean 0,0,0 --std 1,1,1
```

---

## `--model-dir` / `--model-file` (added this change)

- **`--model <path|name>`** (existing): explicit `.onnx` path OR registered name (`rmbg2`,`isnet-general-use`,`ben2`,…).
- **`--model-file <path>`** (added): **explicit ONNX file path**; takes precedence over `--model`. Relative + `--model-dir` tries `<model-dir>/<path>`. Forces ML. 
- **`--model-dir <dir>`** (added): **base models directory**. For name resolution, searched **first** (`<dir>`, `<dir>/<name>`, `<dir>/<name>.onnx`, `<dir>/models`, `<dir>/models/<name>`, +`<name>.onnx`); then `$REMBGCPP_MODEL_DIR`, exe-dir, `<exe-dir>/models`, `models/`, cwd. `--model-file` + `--model-dir`: file wins. 
- **`--model-dir` + `--model-file`** combos supported; **`--model-dir` alone** needs `--model <name>` or `--model-file`. 

**Which is "better"?** Both. `--model-file` = unambiguous explicit path (no name resolution); `--model-dir` = base directory + name. Keep `--model`. `--model-file` wins. `--model-dir` composes with `--model`. 

---

## Other background-removal networks that fit easily

**Already work** (ONNX segmentation + tunable `--mean/--std`, no per-preset needed): 

- **U²-Net** `u2net`, `u2netp`, `u2net_human_seg`, `u2net_cloth_seg`, **Silueta** (`*.onnx`; ImageNet `0.485,0.456,0.406/0.229,0.224,0.225` or model-specific; **verify**). 
- **ISNet / DIS** `isnet-general-use`, `isnet-anime`, DIS (`0.5/1.0`; MIT/Apache). **Registered `isnet-general-use`.**
- **Bria RMBG** `bria-rmbg`/RMBG-1.4 ONNX, **RMBG-2.0 ONNX** (`briaai/RMBG-2.0`, Bria license; `0.5/1.0` or ImageNet, **verify**); **`rmbg2`** (registered; RMBG-3.0 diffusers→ONNX convert; `license:other`). 
- **BiRefNet** ("bitrefnet"; `ZhengPeng7/BiRefNet`, *Bilateral Reference for High-Res Dichotomous Image Segmentation*, arXiv 2401.03407, **MIT**): ONNX `onnx-community/BiRefNet-ONNX onnx/model.onnx`+`fp16`, rembg `BiRefNet-*-epoch_*.onnx`, `BiRefNet_lite`, `BiRefNet_dynamic`, etc.; **`[1,3,1024,1024]`; `input_image`; ImageNet `0.485,0.456,0.406/0.229,0.224,0.225`; `/255`; FIRST output `output_image` + channel-0 + `sigmoid` THEN min-max** (rembg `ort_outs[0][:,0,:,:]`→sigmoid→min-max; raw PyTorch `out[-1].sigmoid()`; onnx-community `output_image[0].sigmoid()`); NOT plain `0.5/1.0`. **Registered `birefnet` + `sigmoid`.** `refine`/`.safetensors`→convert; accuracy **unverified**. See `docs/BiRefNet.md`. 
- **`Trendyol/background-removal`** (`onnx`, **is-net**, `image-segmentation`, `image-matting`, **cc-by-sa-4.0**; **verify** tensor contract/norm). 
- **`techycoder/isnet-background-removal`** (`onnx`, `onnxruntime-web`, `isnet`, **apache-2.0**; **verify**). 
- **rembg** model catalog (`u2net`,`isnet`,`bria-rmbg`,`birefnet-*`,…) — any ONNX-exported single-input/single-mask variant.

**Added presets**: `ben2`, `birefnet`, `birefnet-lite`. **Download ONNX inside repo**: `scripts/fetch-models.ps1 -Models birefnet,birefnet-lite,ben2` → `models\`; `--model-dir`. 

### NOT added (not "easy" under current contract; honest)

| model | why not easily |
|-------|----------------|
| **PramaLLC/BEN** | no ONNX (`.pth`, convert); outputs `mask`+`foreground`; norm unknown. |
| **PramaLLC/BEN3** | no ONNX; `dinov3`; **multi-hypothesis** output; **video**; newest (2026-12-01); norm unknown. |
| **Bria RMBG-3.0** (`briaai/RMBG-3.0`) | **diffusers + safetensors, `BriaFibo2Pipeline`, NOT ONNX**; **diffusion/alpha-matting** pipeline, not single-call segmentation; `license:other`. (`rmbg2` alias expects your ONNX conversion.) RMBG-3.0-Comfy `diffusion-single-file`. |
| **MODNet** | ONNX exists in forks; **portrait**; `(x-0.5)/0.5` in ref; **verify** output/contract; not verified here. |
| **Robust Video Matting** | **recurrent state** inputs/outputs; needs RVM session state; not single-call. |
| **SAM / HQ-SAM / SAM2** | multi-input (image + **prompts**); separate encoder/decoder; not single-call. |
| **FBA Matting** | **multi-input** (image + trimap/foreground/background); needs trimap. |
| **CascadePSP** | needs initial mask input + stages. |
| **PaddleSeg**/general segmentation | not background-specific; verify contract; often Paddle inference. |
| **Diffusion matting / `RMBG-3.0`** | generative; needs diffusers; not ONNX segmentation. |
| **`rembg` `withoutbg`/`atlascloud`** | **cloud API**, not ONNX; can't add without network/keys (and we don't add network inference). |

## Bottom line

- **Best easy add: BEN2** (`PramaLLC/BEN2`, **MIT**, **`BEN2_Base.onnx`**, `[1,3,1024,1024]`, `/255`, **no mean/std**, min-max+bilinear, first output). **Registered `ben2`.** 
- **BEN** = no ONNX; **BEN3** = no ONNX + multi-hypothesis + video + DINOv3. 
- Lots of other ONNX segmentation nets fit via `--model-file`/`--model-dir` + `--mean/--std`; **contract + normalization + license must be verified per model; accuracy not claimed.** 
- `--model-dir`,`--model-file` make wiring a new network a one-flag operation.
