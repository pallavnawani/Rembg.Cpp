# Rembg.Cpp

Rembg.Cpp is a command line program that removes the background from an image and saves the result as a PNG file with transparency. It is written in C++17 and runs on Windows, Linux and macOS. On Windows the executable is named `Rembgcpp.exe`.

Background segmentation is performed by an ONNX model through ONNX Runtime. If you do not want to use an AI model, the program can use OpenCV GrabCut instead. In both cases the output is always an 8-bit RGBA PNG image.

The project is a Windows-first fork of [artisan-build/bg-remover](https://github.com/artisan-build/bg-remover) and is released under the MIT license.

## How it works

The program reads the input image with OpenCV and converts it from BGR to RGB. It then resizes the image to the size expected by the model and scales the pixels to the range 0 to 1. The model mean and standard deviation are applied next, and the result is passed to ONNX Runtime as a single float32 tensor. For models that use float16 weights the input and output element types are detected automatically.

The first output tensor of the model is treated as the alpha mask. When the model is trained to return logits, a sigmoid is applied before the mask is normalised to the range 0 to 1 with a min-max scale. The mask is resized back to the original image size, converted to 8 bits and merged into the alpha channel of the output image.

The program does not download models by itself and it does not contain any model weights. Model files are read from disk and you can supply any compatible ONNX file.

## Supported models

The following model names are registered and can be passed to `--model`. Run `Rembgcpp --list-models` to see the same information on the command line.

| Name | File | Description |
|------|------|-------------|
| `rmbg2` | `rmbg2.onnx` | Bria RMBG-2.0, a BiRefNet based model with dynamic input size and ImageNet normalisation. The model expects `pixel_values` and returns `alphas`. |
| `rmbg2_fp16` | `rmbg2_fp16.onnx` | The same Bria RMBG-2.0 model stored with float16 weights. The graph still uses float32 inputs and outputs. |
| `birefnet` | `birefnet.onnx` | The full BiRefNet model. It expects a 1024 by 1024 input and its output is passed through a sigmoid before normalisation. |
| `birefnet-lite` | `birefnet-lite.onnx` | A smaller and faster version of BiRefNet with the same input and output conventions. |
| `ben2` | `BEN2_Base.onnx` | BEN2 (Background Erase Network 2). It expects a 1024 by 1024 input and uses no mean or standard deviation. |
| `isnet-general-use` | `isnet-general-use.onnx` | A general purpose ISNet model that is useful for photographs of people and objects. |

You can also pass a path to any `.onnx` file with `--model`, or use `--model-file` when you want to be explicit. A custom model must accept a single image tensor with shape `[N,3,H,W]` and produce a single mask output with rank 2, 3 or 4.

Model weights are not included in this repository. The `fetch-models` scripts download them into the local `models` directory, and you can also place the files there yourself. For Bria RMBG-2.0 you may need a Hugging Face account and access token because the download is gated.

## Modes

There are two ways to remove a background.

The first mode is ML segmentation, which is the default. The program loads an ONNX model and uses its output as the alpha mask. You must select a model with `--model` or `--model-file` because no model is bundled.

The second mode is GrabCut, which is enabled with `--grabcut`. It uses the classical OpenCV GrabCut algorithm together with morphological cleanup and edge refinement. It does not need a model, but the ONNX Runtime library is still loaded at startup when the program was built with ML support.

## GPU acceleration

The `--gpu` option asks ONNX Runtime to use a GPU execution provider. The program tries the available providers in this order: CUDA, DirectML, DirectML with graph fusion disabled, Vulkan and finally CPU. A provider that is not compiled into the installed ONNX Runtime is skipped, and a provider that fails during session creation or inference is skipped as well. The program prints a message that shows which provider was actually used.

DirectML is the recommended option on Windows because it works with any Direct3D 12 graphics card and does not require the CUDA toolkit or cuDNN. The `fetch-windows-deps.ps1` script installs the DirectML build of ONNX Runtime and the matching `DirectML.dll` by default. CUDA is used only when ONNX Runtime was built with CUDA support and the NVIDIA CUDA and cuDNN libraries are installed.

The second DirectML attempt disables graph fusion. This is a workaround for models such as the full `birefnet` and `birefnet-lite` models, where a fused node can fail on some drivers.

Use `--gpu-device` to choose a different GPU when more than one adapter is present. OpenCV image loading, resizing and alpha blending always run on the CPU. Only the ONNX graph runs on the GPU.

## Requirements

To build on Windows you need Visual Studio 2022 with the Desktop development with C++ workload and the Windows SDK. You also need OpenCV 4.10 and ONNX Runtime 1.19.2. The helper script `scripts\fetch-windows-deps.ps1` downloads both into the repository, so nothing is installed system wide.

On Linux and macOS you can use the provided `Makefile` or one of the Dockerfiles. The same OpenCV and ONNX Runtime versions are required, and your package manager or a local build can provide them.

At runtime the program needs `opencv_world4100.dll` and `onnxruntime.dll`. When the DirectML build is used it also needs `DirectML.dll`. The Visual C++ runtime libraries are copied next to the executable by the Windows build script, so a separate runtime installation is usually not necessary.

## Building on Windows

```powershell
powershell -ExecutionPolicy Bypass -File scripts\fetch-windows-deps.ps1
.\build-windows.bat
```

The first command downloads OpenCV, ONNX Runtime and DirectML into `third_party`. The second command compiles `src\rembg.cpp` and creates `dist\Rembgcpp-windows-x64\Rembgcpp.exe` together with the required DLL files.

If you prefer CMake, configure the project with `-DREMBGCPP_ONNXRUNTIME_ROOT` pointing at the ONNX Runtime directory. The option `-DREMBGCPP_WITH_ML=OFF` builds the program without ONNX Runtime, in which case only GrabCut is available.

## Building on Linux and macOS

Use `make` after the dependencies are available, or build one of the Docker images. The resulting executable is named `Rembgcpp`.

## Usage

The input and output paths are always required, except when you only ask for help or for the model list.

```powershell
Rembgcpp -i photo.jpg -o output.png --model-dir .\models --model rmbg2
```

To use a GPU, add the `--gpu` option.

```powershell
Rembgcpp -i photo.jpg -o output.png --model-dir .\models --model rmbg2_fp16 --gpu
```

GrabCut does not need a model.

```powershell
Rembgcpp -i photo.jpg -o output.png --grabcut -q quality
```

The program can also read from standard input and write to standard output. This is useful in scripts and pipelines.

```powershell
type photo.jpg | Rembgcpp -i - -o output.png
Rembgcpp -i photo.jpg -o - > output.png
```

## Command line options

### Input and output

| Option | Description |
|--------|-------------|
| `-i, --input <path>` | Path to the input image. Use `-` to read from standard input. |
| `-o, --output <path>` | Path to the output PNG file. Use `-` to write to standard output. |

### General options

| Option | Default | Description |
|--------|---------|-------------|
| `-v, --verbose` | off | Prints details about the model, the execution provider and the tensor shapes. |
| `--list-models` | | Prints the registered model names and the model search path. |
| `-h, --help` | | Prints the help text. |
| `--ml` | on | Forces ML mode, which is already the default. |
| `--grabcut` | off | Uses OpenCV GrabCut instead of an ONNX model. |

### Model options

| Option | Description |
|--------|-------------|
| `--model <path or name>` | Selects a registered model name or a path to an ONNX file. |
| `--model-file <path>` | Selects an ONNX file directly and takes precedence over `--model`. |
| `--model-dir <dir>` | Sets the base directory that is searched first when a model name is resolved. |
| `--mean <r,g,b>` | Sets the per channel mean used for input normalisation. The default depends on the model. |
| `--std <r,g,b>` | Sets the per channel standard deviation used for input normalisation. A value of zero is treated as one. |

The environment variable `REMBGCPP_MODEL_DIR` can also be used to add a model search directory. The program looks in the directory given by `--model-dir`, then in `REMBGCPP_MODEL_DIR`, then next to the executable, then in a `models` folder next to the executable, then in the current working directory.

### GPU options

| Option | Default | Description |
|--------|---------|-------------|
| `--gpu` | off | Tries CUDA, then DirectML, then Vulkan and finally the CPU. |
| `--gpu-device <n>` | 0 | Selects the adapter index for CUDA or DirectML. |
| `--ort-log-level <0-4>` | 3 | Sets the ONNX Runtime log level. Level 3 shows only errors and hides the shape warnings that some models produce. |

### GrabCut options

| Option | Default | Description |
|--------|---------|-------------|
| `-q, --quality <preset>` | `balanced` | Selects one of the presets `fast`, `balanced` or `quality`. |
| `-n, --iterations <n>` | from the preset | Sets the number of GrabCut iterations between 1 and 20. |
| `-m, --margin <pixels>` | automatic | Sets how many pixels are excluded around the image border. |
| `-e, --edge-mode <mode>` | `guided` | Selects `blur`, `bilateral` or `guided` edge refinement. |

## Downloading models

The `fetch-models` scripts download model files into the `models` directory. They accept a comma separated list of model names.

```powershell
.\fetch-models.bat -Models rmbg2,rmbg2_fp16,birefnet,birefnet-lite,ben2
```

The downloader also understands the names `birefnet-lite-fp16`, `birefnet-general`, `birefnet-general-lite` and `ben2-base`, and it accepts `all` to download everything it knows about.

## Output

The output is always an 8-bit RGBA PNG file. The alpha channel contains the segmentation mask, so fully removed areas are fully transparent and kept areas are fully opaque.

## Performance

The following measurements were taken on a Windows 10 machine with an NVIDIA GeForce RTX 3060 Ti. They are single runs and should be treated as a rough guide rather than a benchmark.

| Model | CPU | GPU through DirectML |
|-------|-----|----------------------|
| `rmbg2_fp16` | about 168 seconds | about 13 seconds |
| `birefnet` | not measured | about 31 seconds |
| `birefnet-lite` | not measured | about 25 seconds |
| `ben2` | not measured | about 8 seconds |

The GPU results used the DirectML execution provider. The masks produced on the GPU match the CPU output apart from small differences caused by float16 rounding.

## License

The source code of Rembg.Cpp is released under the MIT license. The original bg-remover project is also MIT licensed, and the full text is available in the `LICENSE` file.

The model files are not part of this repository and have their own licenses. ISNet, BiRefNet and BEN2 are released under the MIT license. Bria RMBG-2.0 is released under a non-commercial license and its download is gated, so check the Bria license terms before using it. OpenCV is licensed under Apache 2.0 and ONNX Runtime is licensed under MIT.
