# GPU acceleration — `--gpu`

**Rembg.Cpp** (`Rembgcpp`) runs ONNX inference through **ONNX Runtime execution providers (EP)**. OpenCV pre/post-processing (decode, resize, BGR→RGB, alpha merge) always runs on the **CPU**; only the ONNX graph can run on a GPU.

## `--gpu`

Default (no flag): **CPU only**.

`--gpu` tries, in order:

| # | Provider | When it is used |
|---|----------|-----------------|
| 1 | **CUDA** | ORT build is `Microsoft.ML.OnnxRuntime.Gpu` / `onnxruntime-win-x64-gpu` **and** NVIDIA CUDA 12.x + cuDNN 9 runtime DLLs are available. Fastest on NVIDIA. |
| 2 | **DirectML** | ORT build is `Microsoft.ML.OnnxRuntime.DirectML`. Uses Direct3D 12, works on **NVIDIA / AMD / Intel** GPUs, needs **no CUDA toolkit / cuDNN**. |
| 3 | **DML (graph fusion off)** | Same as above, retried with `ep.dml.disable_graph_fusion=1` when a model trips a bad fused DML node (`887A0001`, e.g. full `birefnet`). |
| 4 | **Vulkan** | Only for custom ORT builds that actually ship `VulkanExecutionProvider` (official 1.19.2 does **not**). |
| 5 | **CPU** | Always available, always the final fallback. |

Mechanics:
1. `Ort::GetAvailableProviders()` is read first; a provider that is not compiled into the linked ORT is **skipped** (name matched case-insensitively, e.g. `DmlExecutionProvider`).
2. **Session creation *and* `session.Run` are retried** on the next provider if one throws `Ort::Exception`.
3. Every attempt prints a `[gpu]` line. On success (non-verbose) you get:
   `[gpu] inference ran on DML (device 0)`.
4. If everything fails, the last ORT error is printed plus a hint about what each provider needs.
5. `--gpu-device <n>` picks the CUDA/DirectML adapter index (default `0`).
6. `--grabcut` ignores `--gpu` (there is no ORT inference in GrabCut mode), but the ORT DLL is still loaded at startup on ML-enabled builds.

## What is verified in this repository

Tested on **Windows 10 22H2 (19045), NVIDIA GeForce RTX 3060 Ti, driver 32.0.16.1062**, with the staged `Microsoft.ML.OnnxRuntime.DirectML 1.19.2` package + `Microsoft.AI.DirectML 1.15.2`:

| model | CPU | `--gpu` (DirectML) | speed-up |
|-------|-----|--------------------|----------|
| `rmbg2_fp16` (1024²) | **167.8 s** | **13.1 s** | ~12.8× |
| `birefnet` (1024²) | n/a | 31 s (DML fusion retry) | — |

`GetAvailableProviders()` for the staged package:
`DmlExecutionProvider, CPUExecutionProvider`.

Mask fidelity check (`rmbg2_fp16`, same image): GPU alpha vs CPU alpha differ only by fp16 rounding (`a0` 1 024 864 vs 1 024 885, `a255` 381 703 vs 381 716) — i.e. DirectML output is correct, not just fast.

**CUDA** is implemented but **not exercised here**: the staged ORT is the DirectML package, and although CUDA 12.6 is installed on this machine, **cuDNN is not**, so the CUDA EP would fail. Build with `Microsoft.ML.OnnxRuntime.Gpu` plus CUDA 12.x + cuDNN 9 to enable it.

## Why DirectML instead of Vulkan

ONNX Runtime 1.19.2 has **no official `VulkanExecutionProvider`**. The `--gpu` chain still *attempts* `AppendExecutionProvider("Vulkan", …)` for forks that ship it, but stock NuGet ORT rejects it and the code moves on. DirectML is the supported, driver-only GPU path on Windows.

> **Note:** the `DirectML.dll` that ships in `C:\Windows\System32` may be very old (e.g. 2020 / DirectML 1.4). With it, ORT fails with `887A0004 DXGI_ERROR_UNSUPPORTED`. Ship the **`DirectML.dll` from `Microsoft.AI.DirectML` 1.15.2** next to the executable (the build script copies it into `dist\`).

## Fetching GPU dependencies (inside the repo only)

```powershell
# default: DirectML ORT + DirectML.dll
powershell -ExecutionPolicy Bypass -File scripts\fetch-windows-deps.ps1

# or ask for the CUDA package instead (you still need CUDA/cuDNN installed)
powershell -ExecutionPolicy Bypass -File scripts\fetch-windows-deps.ps1 -OrtFlavor gpu
```

Everything is downloaded into `third_party\_downloads` and staged into `third_party\` — nothing outside the repository, nothing installed system-wide.

## Performance notes

- DirectML compiles shaders on first use; the first inference after a fresh process is slower than the steady state.
- `birefnet` triggers a broken DML fused node; the automatic fusion-off retry costs one failed compile (~10 s) before the successful run.
- DirectML is usually slower than CUDA on large NVIDIA GPUs, but it requires zero extra runtime installs.
- For small images the fixed 1024² input dominates; GPU gains are smaller than on large inputs.
