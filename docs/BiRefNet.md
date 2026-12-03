# BiRefNet ("bitrefnet") — investigation for `Rembgcpp`

**Bottom line:** there is **no model named `bitrefnet`.** The model you mean is almost certainly **BiRefNet** — ***"Bilateral Reference for High-Resolution Dichotomous Image Segmentation"***, `ZhengPeng7/BiRefNet`, **arXiv 2401.03407**, **CAAI AIR 2024**, **MIT**. (`https://huggingface.co/ZhengPeng7/BiRefNet`, `https://github.com/ZhengPeng7/BiRefNet`, `birefnet.top`.) Searching Hugging Face for `bitrefnet`/`BitRefNet` returns **nothing**; `BiRefNet` returns the model + variants. We call it **BiRefNet**, **not** `bitrefnet`. **Nothing below is a `bitrefnet`.**

`Rembgcpp` does not re-implement BiRefNet; it can **load a BiRefNet ONNX segmentation export** through the standard pipeline. **Added registered alias `birefnet` (+ `birefnet-lite`).** Weights are **not committed**; `scripts/fetch-models.ps1` **downloads ONNX inside `<repo>\models\`** (`birefnet`, `birefnet-lite`, `ben2`, …) honoring "nothing outside this folder"; `--model-dir`/`$REMBGCPP_MODEL_DIR`. Pipeline-verified on real downloaded weights (RGBA + sensible mask); **quantitative accuracy not benchmarked**; nothing outside this repo.

---

## 1. What BiRefNet is

- **Title:** *Bilateral Reference for High-Resolution Dichotomous Image Segmentation*; `ZhengPeng7/BiRefNet`.
- **Task:** **Dichotomous Image Segmentation (DIS)** high-resolution salient-object/foreground extraction + **Camouflaged Object Detection (COD)** + **Salient Object Detection (SOD)**; mask-generation; **image matting**; background removal.
- **Architecture:** **Bilateral Reference** module giving the decoder a high-res reference of the input; "BiRefNet"; `library_name:birefnet`, `transformers`, `AutoModelForImageSegmentation(trust_remote_code=True)`, `models.birefnet.BiRefNet`, `pytorch_model_hub_mixin`. **State-of-the-art** on DIS/HRSOD/COD (per paper). 
- **Trained** on **DIS-TR**; validated **DIS-TEs/DIS-VD**; variants fine-tuned for COD/HRSOD/matting/portrait/anime/etc. 
- **MIT** license. 
- **Base `ZhengPeng7/BiRefNet`** = `BiRefNet-General` (`BiRefNet-general-epoch_244`; rembg `birefnet-general` = `BiRefNet-general-epoch_244.onnx`). **`BiRefNet-general`** = `BiRefNet-General-epoch_244`. 

## 2. Exact reference preprocessing (verified against sources)

BiRefNet official `extract_object` (HF `ZhengPeng7/BiRefNet`) **and** `onnx-community/BiRefNet-ONNX` `preprocessor_config.json` **and** rembg `BiRefNetSessionGeneral` agree:

- **RGB** (`img.convert("RGB")`). 
- **resize `(1024, 1024)`.** official `transforms.Resize((1024,1024))`; `onnx-community` `size {height:1024,width:1024}`, `resample:2` (**bilinear**); rembg `LANCZOS`. `Rembgcpp` `resize` (**OpenCV `INTER_LINEAR`** bilinear; model `H,W` read from ONNX; `BiRefNet_dynamic` supports 256–2304 but export runs 1024; `BiRefNet_lite-512` 512; `birefnet-lite-512` 512). 
- **scale `/255`→[0,1]** (`ToTensor`; `onnx-community` `do_rescale`, `rescale_factor 0.00392156862745098=1/255`). **rembg nuance:** `im_ary / max(np.max(im_ary), 1e-6)` (not hard `/255`; `/max`); `/255` for 8-bit max=255. `Rembgcpp` uses **`/255`**. 
- **normalize ImageNet `[0.485,0.456,0.406] / [0.229,0.224,0.225]`.** (`onnx-community` `image_mean`/`image_std`, `do_normalize:true`.) **NOT `0.5/1.0`.** 

## 3. CRITICAL output handling (NOT just "min-max"; `sigmoid`!)

Raw PyTorch (`ZhengPeng7/BiRefNet`): 
```python
preds = birefnet(input_images)[-1].sigmoid().cpu(); pred = preds[0].squeeze()
pred_pil = transforms.ToPILImage()(pred); mask = pred_pil.resize(image.size); image.putalpha(mask)
```
- `birefnet(input)[-1]` — **`out[-1]`, the LAST output**, because raw `BiRefNet.forward` returns a **list of `scaled_preds`** (multi-scale/deep-supervision outputs); inference takes the **last** + **`sigmoid`.** 

But **ONNX exports wrap this into a SINGLE output** (we don't receive the Python list):

rembg `BiRefNetSessionGeneral` (**`danielgatis/rembg`**, `rembg/sessions/birefnet_general.py`; variants `birefnet_general_lite`,`birefnet_portrait`,`birefnet_dis`,`birefnet_hrsod`,`birefnet_cod`,`birefnet_massive`,`birefnet_dynamic`,`birefnet_general_fp16`,`bria...` no):
```python
ort_outs = self.inner_session.run(None, self.normalize(img,(0.485,0.456,0.406),(0.229,0.224,0.225),(1024,1024)))
pred = self.sigmoid(ort_outs[0][:,0,:,:])            # FIRST output, channel 0, sigmoid!
ma=np.max(pred); mi=np.min(pred); pred=(pred-mi)/(ma-mi); pred=np.squeeze(pred)
mask = Image.fromarray((pred*255).astype('uint8'),'L').resize(img.size, LANCZOS)
```
`onnx-community/BiRefNet-ONNX` (transformers.js): `model({input_image})` → **`output_image`**; `output_image[0].sigmoid().mul(255)`; `.resize`. 

**So for BiRefNet ONNX:** 
- `outputs[0]` **first output**; **channel 0**. 
- **`sigmoid`.** 
- then **min-max** `(p-mi)/(ma-mi)`. 
- `*255`, resize (bilinear/LANCZOS), alpha. 

## 4. `Rembgcpp` fit — `birefnet` alias + `sigmoid` added

`Rembgcpp` pipeline matches BiRefNet **except it didn't apply `sigmoid`.** We added **`ModelPreset.hasSigmoid` + `sigmoidMask`**: `1/(1+exp(-x))` on first output channel-0 **before min-max**, then min-max→alpha + bilinear. 

- **Registered `birefnet` + `birefnet-lite`** → `birefnet.onnx`; **`hasNorm` ImageNet `0.485,0.456,0.406 / 0.229,0.224,0.225`**; **`hasSigmoid`**; `--mean/--std` override; **not bundled**; `--list-models`. 
- **`--model birefnet`** + supply ONNX `birefnet.onnx` (or `--model-file .../onnx/model.onnx`, `--model-dir <dir>`). 
- **`--model-file`** explicit; **`--model-dir`** base dir. 

```powershell
.\Rembgcpp.exe -i photo.jpg -o out.png --model-dir .\models --model birefnet
.\Rembgcpp.exe -i photo.jpg -o out.png --model-file .\models\onnx\model.onnx   # onnx-community/BiRefNet-ONNX; ImageNet+sigmoid applied
# rembg-style weights: --model-file .\models\BiRefNet-general-epoch_244.onnx
```

**`Rembgcpp` reads `input_image`/`output_image` names + shape dynamically** (`GetInputNameAllocated`/`GetOutputNameAllocated`, `GetShape`). `input_image`,`output_image`. `outputs[0]`. `[1,3,1024,1024]`. 

**Use ONNX variants, NOT raw safetensors.** `ZhengPeng7/BiRefNet*` (`license:mit`,`safetensors`,`custom_code`) are **PyTorch; convert to ONNX** (`optimum`,`torch.onnx.export`,`onnxsim`) producing **single-input `[1,3,H,W]` + single mask output**; **ensure `sigmoid` + last→first-output wiring** (`onnx-community`/rembg ONNX already correct); verify. 

## 5. ONNX-ready sources (`onnx`/`onnxruntime`, **MIT**; not bundled; **verify**)

- **`onnx-community/BiRefNet-ONNX`**: `onnx/model.onnx` (~972MB), `onnx/model_fp16.onnx` (~489MB); `preprocessor_config.json`; `output_image`; needs `sigmoid`. 
- **`onnx-community/BiRefNet_lite-ONNX`**; **`BiRefNet-COD-ONNX`**; **`BiRefNet-DIS5K-ONNX`**; **`BiRefNet-DIS5K-TR_TEs-ONNX`**; **`BiRefNet-HRSOD_DHU-ONNX`**; **`BiRefNet-portrait-ONNX`**; **`BiRefNet-COD`...** `onnx-community`; `studioludens/birefnet-lite-512`; `moonbox-dev/BiRefNet-ONNX`; `Hiruma/birefnet_ort`; `thanhnguyentung/birefnet_jit`. 
- **rembg v0.0.0 ONNX** (`danielgatis/rembg`, rembg `birefnet-*`; **rembg applies sigmoid+min-max**; `birefnet-general-fp16` converts fp16 on first use; note `model_path` must be inside rembg model dir for rembg — irrelevant for `Rembgcpp`):
  - `BiRefNet-general-epoch_244.onnx` (`birefnet-general`; rembg md5 `7a35a0141cbbc80de11d9c9a28f52697`)
  - `BiRefNet-general-bb_swin_v1_tiny-epoch_232.onnx` (`birefnet-general-lite`; `4fab47adc4ff364be1713e97b7e66334`)
  - `BiRefNet-portrait-epoch_150.onnx` (`birefnet-portrait`)
  - `BiRefNet-DIS-epoch_590.onnx` (`birefnet-dis`)
  - `BiRefNet-HRSOD_DHU-epoch_115.onnx` (`birefnet-hrsod`)
  - `BiRefNet-COD-epoch_125.onnx` (`birefnet-cod`)
  - `BiRefNet-massive-TR_DIS5K_TR_TEs-epoch_420.onnx` (`birefnet-massive`)
  - `BiRefNet_dynamic-1024x1024.onnx` (`birefnet-dynamic`; `BiRefNet_dynamic` 256–2304; export 1024)
- **`Comfy-Org/BiRefNet`** (`diffusion-single-file`, comfy) — **verify** it is plain segmentation ONNX, not Comfy-packaged. 

## 6. Variants / model zoo (`ZhengPeng7`, all **MIT**; **safetensors/PyTorch → convert to ONNX**; verify)

`BiRefNet` (general/`-epoch_244`/`BiRefNet-General`), `BiRefNet_lite`, `BiRefNet_lite-2K`, `BiRefNet_lite-512`, `BiRefNet_HR`, `BiRefNet_HR`(`2K`?), `BiRefNet-portrait`, `BiRefNet-matting`, `BiRefNet-COD`, `BiRefNet-DIS5K`, `BiRefNet-DIS5K-TR_TEs`, `BiRefNet-HRSOD`, `BiRefNet-massive`, `BiRefNet_dynamic`, `BiRefNet-legacy`, `BiRefNet-Real_Anime`, `birefnet-dis`, `birefnet-hrsod`, `birefnet-cod`, `birefnet-massive`, `birefnet-dynamic`, `birefnet-general`, `birefnet-general-lite`, `birefnet-general-fp16`, `birefnet-portrait`, `birefnet-matting`, `birefnet-general-epoch_244`, `BiRefNet-DIS-epoch_590`, `BiRefNet-HRSOD_DHU-epoch_115`, `BiRefNet-COD-epoch_125`, `BiRefNet-portrait-epoch_150`, `BiRefNet-massive-TR_DIS5K_TR_TEs-epoch_420`, `BiRefNet_dynamic-1024x1024`, `BiRefNet_lite-epoch_232`, `BiRefNet-matting-epoch_...`, `manga-text-mask-birefnet`, `BiRefNet-Real_Anime`, etc. rembg **`birefnet-*`**. 

## 7. `Rembgcpp` vs reference — honest deltas

- `Rembgcpp` uses **`/255`** (not rembg `im_ary/max(max,1e-6)`). 
- `Rembgcpp` `resize` **`INTER_LINEAR`** (not `LANCZOS`; onnx-community `resample:2` bilinear; official `transforms.Resize` bilinear default). 
- `Rembgcpp` outputs `outputs[0]` + channel-0 + `sigmoid`(added) + min-max; **not** raw `out[-1]`; ONNX single-output exports OK. 
- `Rembgcpp` `CPU`, no GPU; `fp16` ONNX on CPU may need conversion; **not** `birefnet-general-fp16` auto-convert. 
- `Rembgcpp` does **not** re-implement BiRefNet; no `trust_remote_code`; no `.safetensors`; no `matting` extra `refine`; no video. 

## 8. NOT done / NOT claimed

**No `bitrefnet`.** `scripts/fetch-models.ps1` **downloads ONNX inside `<repo>\models\`** (not committed); **real weights pipeline-verified** (`birefnet` ~972MB `onnx-community/BiRefNet-ONNX onnx/model.onnx`, `birefnet-lite` ~224MB `BiRefNet_lite-ONNX`, `ben2` ~223MB `BEN2_Base.onnx`); **quantitative accuracy not benchmarked**; raw PyTorch `out[-1].sigmoid` vs ONNX `outputs[0]` noted; norm `/255` vs `/max` noted; `sigmoid` added for `birefnet`; **license MIT but verify per variant**; synthetic smoke + real downloaded tested. See `docs/BACKGROUND_REMOVAL_MODELS.md`, `docs/MODELS.md`. 
