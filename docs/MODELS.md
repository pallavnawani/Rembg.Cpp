# Models — Rembg.Cpp (`Rembgcpp`)

**Rembg.Cpp** runs **ONNX Runtime 1.19.2** on an external `.onnx`. **`--model`** path or registered name; **`--model-file <path>`** explicit ONNX (overrides `--model`); **`--model-dir <dir>`** base models directory (searched first); `$REMBGCPP_MODEL_DIR`; `<exe-dir>`, `<exe-dir>/models`, `./models`, cwd. `--list-models`. 

**`bria_rembg3` / rembg3 support REMOVED.** (`briaai/RMBG-3.0` not ONNX.) **`rmbg2` (Bria RMBG-2.0) is the supported Bria model.** 

## Registered models
| name | file | normalization | source / license | notes |
|------|------|---------------|------------------|-------|
| **`rmbg2`** | `rmbg2.onnx` | **ImageNet `0.485,0.456,0.406`/`0.229,0.224,0.225`**; `/255`; first output + channel-0 + min-max (rembg `BriaRmBgSession`; **`sigmoid` per export `hasSigmoid` false; `--mean/--std`**); **`inputSize=1024`** | **`briaai/RMBG-2.0` ONNX `onnx/model.onnx`** / rembg `bria-rmbg-2.0.onnx`; **BiRefNet**; `pixel_values→alphas`; dynamic→1024; **NOT bundled; `license:other`/Bria RMBG-2.0 non-commercial CC-BY-NC-4.0 `gated`; NOT MIT; NOT rmbg3** | `docs/RMBG2.md`; `scripts/fetch-models.ps1 rmbg2`. |
| **`rmbg2_fp16`** | `rmbg2_fp16.onnx` | same ImageNet; `inputSize=1024`; `elem_type` read; `hasSigmoid` false | `briaai/RMBG-2.0 onnx/model_fp16.onnx` / rembg; **fp16 weights; float32 IO (`elem_type=1`) or fp16; verify**; gated; NOT bundled | `models\rmbg2_fp16.onnx`; `--model-file`. |
| **`birefnet`** | `birefnet.onnx` | ImageNet; `/255`; **`sigmoid` then min-max** | **`ZhengPeng7/BiRefNet`** + `onnx-community/BiRefNet-ONNX onnx/model.onnx`+`model_fp16`; `[1,3,1024,1024]`; `input_image→output_image`; `outputs[0]`+ch0; **MIT**; not bundled | `docs/BiRefNet.md`; **"bitrefnet"=BiRefNet**. |
| **`birefnet-lite`** | `birefnet-lite.onnx` | ImageNet; `sigmoid` then min-max | `onnx-community/BiRefNet_lite-ONNX`; `ZhengPeng7/BiRefNet_lite`; MIT; not bundled | `birefnet-lite`. |
| **`ben2`** | `BEN2_Base.onnx` (`ben2.onnx`) | **`0,0,0`/`1,1,1`; `/255`; NO mean/std**; min-max; **NOT sigmoid** | **`PramaLLC/BEN2` `BEN2_Base.onnx`**; `[1,3,1024,1024]`; **MIT**; CGM; `refine_foreground` not re-implemented; not bundled | `docs/BACKGROUND_REMOVAL_MODELS.md`. |
| **`isnet-general-use`** | `isnet-general-use.onnx` | `0.5,0.5,0.5`/`1.0,1.0,1.0` | `danielgatis/rembg` v0.0.0; MIT | default recommendation. |

Unregistered `foo`→`foo.onnx`; explicit paths used as-is. **Any single-input `[N,3,H,W]` + single-mask-output rank2/3/4 ONNX**; `--mean/--std`; `hasNorm`; `hasSigmoid`; `inputSize`; **`--gpu`**; see `docs/GPU.md`. **No `rmbg3`.** 

## ML pipeline (exactly)
read input name+shape; `[N,3,H,W]`; dynamic→`inputSize`(rmbg2=1024;else 320); BGR→RGB; `resize`; `/255`; `(x-mean)/std`; NCHW f32 (+fp16); CPU + `--gpu` CUDA→DirectML→Vulkan→CPU (`docs/GPU.md`); first output; rank2/3/4; `sigmoid`(`hasSigmoid`)→min-max→[0,1]; bilinear; `CV_8UC1 255`; alpha; RGBA PNG. No reimplementation; no `trust_remote_code`; no `.safetensors` (convert ONNX). 

## `rmbg2` (Bria RMBG-2.0) honest scope
`hasNorm` ImageNet; `hasSigmoid` **false** (rembg no sigmoid; raw BiRefNet `out[-1].sigmoid`; **verify your export**); `inputSize=1024`; `pixel_values`/`alphas` read; fp16 `elem_type`; **not rmbg3/bria_rembg3; no `rmbg2_fp16` weights committed; no GPU verified; no quantitative accuracy claim; license `other`/Bria non-commercial `gated`; NOT MIT.** `docs/RMBG2.md`. 

## Other ONNX segmentation
U²-Net, ISNet/DIS, Bria RMBG-1.4, BiRefNet variants, BEN/BEN3 (BEN/BEN3 no ONNX!), MODNet(verify), `Trendyol`,`techycoder`, rembg catalog; `--model-file`. **Not `bitrefnet`; no `bria_rembg3`.** `docs/BACKGROUND_REMOVAL_MODELS.md`. 

## `--grabcut`
OpenCV GrabCut + morphology + edge; no model; ORT still required at load on ML builds; `--gpu` ignored. `docs`... 

## Download (inside repo only)
`scripts\fetch-models.ps1` / `fetch-models.bat`; `models\`; `--model-dir`. No outside; no committed weights. 
