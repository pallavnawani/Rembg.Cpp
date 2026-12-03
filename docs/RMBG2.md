# RMBG-2.0 (`rmbg2`) — Rembg.Cpp

**`rmbg2` is first-class.** **`bria_rembg3` / rembg3 support has been removed.** (`briaai/RMBG-3.0` is not used; not ONNX.) 

## Model
- **`briaai/RMBG-2.0`** — Bria RMBG-2.0. **Architecture `BiRefNet`** (`AutoModelForImageSegmentation`, `BiRefNet_config`, `birefnet.py`). **"RMBG-2.0"**, SOTA. 
- **ONNX** (`onnx` tag): **`onnx/model.onnx`**, `onnx/model_fp16.onnx`, `onnx/model_int8.onnx`, `onnx/model_q4.onnx`, `onnx/model_q4f16.onnx`, `onnx/model_quantized.onnx`, `onnx/model_uint8.onnx`, `onnx/model_bnb4.onnx`; also `model.safetensors`/`pytorch_model.bin` (convert); rembg **`bria-rmbg-2.0.onnx`** (`danielgatis/rembg` v0.0.0, ungated; `bria-rmbg`; sha256 `5b486f08200f513f460da46dd701db5fbb47d79b4be4b708a19444bcd4e79958`). 
- **Input `pixel_values`**, `[1,3,H,W]`, **dynamic `height`/`width`**; **output `alphas` `[1,1,H,W]`.** 
- **Preprocessing**: RGB; `resize(1024,1024)`; `/255`; **ImageNet `0.485,0.456,0.406 / 0.229,0.224,0.225`.** 
- **Output**: `ort_outs[0][:,0,:,:]` **first output + channel-0 + min-max** (rembg `BriaRmBgSession`; raw BiRefNet `out[-1].sigmoid` for PyTorch; **`aimann`/`rembgcpp` `sigmoid` per your export; `hasSigmoid` default false for `rmbg2`; verify; `--mean/--std`.**); `*255`; `LANCZOS`/bilinear; `putalpha`. 
- **FP16**: `model_fp16.onnx` here is **elem_type FLOAT (float32 I/O) + fp16 weights**; `Rembg.Cpp` reads `elem_type` and also supports `ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16` in/out. `rmbg2_fp16` registered. **CPU fp16 note.** 
- **Dynamic `height`/`width`**: `Rembg.Cpp` uses model value else **`inputSize=1024`** for `rmbg2`. 

## License (read!)
- **`license: other`, `license_name bria-rmbg-2.0`, `license_link https://creativecommons.org/licenses/by-nc/4.0/`, `gated: auto`, non-commercial** ("Bria AI Model weights are open source for non commercial use only..."). **NOT MIT.** Check Bria license for commercial. rembg's republished `bria-rmbg-2.0.onnx` — verify terms. 

## Use in Rembg.Cpp
```powershell
.\fetch-models.bat -Models rmbg2,rmbg2_fp16        # downloads inside <repo>\models\
.\Rembgcpp.exe -i in.jpg -o out.png --model-dir .\models --model rmbg2
.\Rembgcpp.exe -i in.jpg -o out.png --model-file .\models\rmbg2_fp16.onnx
.\Rembgcpp.exe -i in.jpg -o out.png --model rmbg2_fp16 --model-dir .\models --gpu   # CUDA->Vulkan->CPU
```
- `--model rmbg2`, `rmbg2_fp16`, `rmbg2_fp16`...; **not `rmbg3`, not `bria_rembg3`.** 
- `--model-dir`, `$REMBGCPP_MODEL_DIR`, `--model-file`. 

## `fetch-models.ps1`
- `rmbg2` → rembg `bria-rmbg-2.0.onnx` (`bria-rmbg-2.0`... output name `bria-rmbg-2.0.onnx`/`rmbg2.onnx`?) hmm — inspect `scripts/fetch-models.ps1`. **`rmbg2_fp16`** → `models\rmbg2_fp16.onnx`. User-supplied `models\rmbg2_fp16.onnx` works via `--model-file`. 
- **`rmbg2_fp16`** registered; `hasNorm` ImageNet; `inputSize=1024`. 

## Honest scope
- `rmbg2` registered; `hasNorm` ImageNet; `inputSize=1024`; `hasSigmoid` default false (rembg no sigmoid) **verify your export**; **not** rmbg3; **no `bria_rembg3`.** 
- **`rmbg2_fp16` ONNX `elem_type` inspected (float32 IO + fp16 weights); `sigmoid` not asserted; accuracy not quantitatively benchmarked** (synthetic test not sufficient; real-image tested). 
- **`--gpu`** adds CUDA→DirectML→Vulkan→CPU. Verified on this repo: `rmbg2_fp16` **167.8 s CPU → 13.1 s on an RTX 3060 Ti via DirectML**, with mask differences only from fp16 rounding; see `docs/GPU.md`. 
