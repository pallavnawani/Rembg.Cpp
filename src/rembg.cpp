// Rembgcpp - self-hosted C++ background-removal CLI (PNG with alpha output).
//
// Windows-first fork of artisan-build/bg-remover, renamed `Rembgcpp`.
// Portable across Windows (MSVC/MinGW), Linux and macOS. Optional ML
// segmentation via ONNX Runtime (compile with -DWITH_ML); OpenCV GrabCut
// remains available as an opt-out mode (`--grabcut`).
//
// Added in this fork:
//   * Windows portability fixes (NOMINMAX, _setmode, ORTCHAR_T wide paths,
//     no emoji in output, MSVC-safe standard, C++17).
//   * Renamed project/binary `bg-remover` -> `Rembgcpp`.
//   * First-class model registry + `rmbg2`/`birefnet`/`ben2` support; `rmbg2` removed.

// ---- Windows portability shims (must come before any system headers) -------
#ifdef _WIN32
#  ifndef NOMINMAX
#    define NOMINMAX            // keep windows.h `max`/`min` macros away
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  ifndef _CRT_SECURE_NO_WARNINGS
#    define _CRT_SECURE_NO_WARNINGS
#  endif
#  include <windows.h>
#  include <io.h>      // _setmode
#  include <fcntl.h>   // _O_BINARY
#endif

#include <opencv2/opencv.hpp>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>

// Check if opencv_contrib is available
#if CV_VERSION_MAJOR >= 3 && defined(__has_include)
#  if __has_include(<opencv2/ximgproc.hpp>)
#    define HAVE_OPENCV_CONTRIB
#    include <opencv2/ximgproc.hpp>
#  endif
#endif

#ifdef WITH_ML
// ONNX Runtime ships its headers either flat or under an `onnxruntime/`
// subdirectory depending on the package; support both layouts.
#  if defined(__has_include)
#    if __has_include(<onnxruntime/onnxruntime_cxx_api.h>)
#      include <onnxruntime/onnxruntime_cxx_api.h>
#    else
#      include <onnxruntime_cxx_api.h>
#    endif
#  else
#    include <onnxruntime_cxx_api.h>
#  endif

// DirectML execution provider: Windows GPU via Direct3D 12, works on NVIDIA,
// AMD and Intel GPUs and needs NO CUDA toolkit / cuDNN. Present only when
// ONNX Runtime was staged from `Microsoft.ML.OnnxRuntime.DirectML`.
#  if defined(__has_include)
#    if __has_include(<dml_provider_factory.h>)
#      include <dml_provider_factory.h>
#      define REMBGCPP_HAVE_DML 1
#    endif
#  endif
#endif

using namespace cv;
using namespace std;

namespace fs = std::filesystem;

// ---------------------------------------------------------------------------
// Windows path helpers for ONNX Runtime.
// On Windows ONNX Runtime's `Ort::Session` takes `ORTCHAR_T*` == `wchar_t*`,
// so UTF-8/ANSI C strings must be converted to UTF-16. On Linux/macOS
// `ORTCHAR_T` == `char`.
// ---------------------------------------------------------------------------
#ifdef WITH_ML
#  ifdef _WIN32
static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), nullptr, 0);
    if (len <= 0) {
        // Fall back to a byte-wise widening for non-UTF-8 input.
        return std::wstring(s.begin(), s.end());
    }
    std::wstring out((size_t)len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), (int)s.size(), &out[0], len);
    return out;
}
#  endif

// Convert a `std::string` path to whatever `ORTCHAR_T` is on this platform.
static std::basic_string<ORTCHAR_T> toOrtPath(const std::string& s) {
#  ifdef _WIN32
    return utf8ToWide(s);
#  else
    return s;
#  endif
}
#endif // WITH_ML

// Path of the running executable (empty if it cannot be determined).
static std::string currentExecutablePath() {
#ifdef _WIN32
    char buf[32768];
    DWORD n = GetModuleFileNameA(nullptr, buf, (DWORD)sizeof(buf));
    if (n == 0 || n >= sizeof(buf)) return std::string();
    return std::string(buf, n);
#elif defined(__APPLE__)
    // Keep it simple: argv[0]-free fallback for macOS/Linux.
    return std::string();
#else
    std::error_code ec;
    fs::path p = fs::read_symlink("/proc/self/exe", ec);
    if (ec) return std::string();
    return p.string();
#endif
}

// ---------------------------------------------------------------------------
// Model registry. `--model` accepts EITHER a filesystem path to an .onnx file
// OR a registered model name. Names resolve to `<name>.onnx` searched in a
// small set of model directories (see `resolveModelPath`).
// ---------------------------------------------------------------------------
struct ModelPreset {
    std::string name;         // CLI alias
    std::string onnxFile;     // expected .onnx filename
    std::string displayName;  // human readable
    std::string source;       // where weights come from (informational)
    std::string notes;        // normalization / licensing notes
    bool hasNorm = false;     // model-specific default normalization (below)
    double mean[3] = {0.5, 0.5, 0.5};   // RGB, applied after /255; --mean overrides
    double stdv[3] = {1.0, 1.0, 1.0};   // RGB; --std overrides
    bool hasSigmoid = false;  // model-specific: apply sigmoid to output before min-max (e.g. BiRefNet, RMBG-2.0)
    int64_t inputSize = -1;   // preferred square input size for DYNAMIC models (e.g. rmbg2=1024); -1 = model/320
};

static const std::vector<ModelPreset>& modelRegistry() {
    static const std::vector<ModelPreset> kRegistry = {
        // Bundled default recommendation; normalization mean 0.5 / std 1.0.
        { "isnet-general-use", "isnet-general-use.onnx", "ISNet (general use)",
          "https://github.com/danielgatis/rembg/releases/download/v0.0.0/isnet-general-use.onnx",
          "mean 0.5,0.5,0.5 std 1.0,1.0,1.0; MIT. Bundled as a release asset.",
          true, {0.5,0.5,0.5}, {1.0,1.0,1.0} },

        // ---- RMBG-2.0 (Bria RMBG-2.0; BiRefNet architecture) ---------------
        // briaai/RMBG-2.0 (ONNX onnx/model.onnx + model_fp16 + quantized;
        // rembg `bria-rmbg` `bria-rmbg-2.0.onnx`), pixel_values -> alphas,
        // [1,3,1024,1024]; BGR->RGB /255; ImageNet (0.485,0.456,0.406)/(0.229,0.224,0.225);
        // first output + channel 0 + min-max (rembg `BriaRmBgSession`; raw BiRefNet
        // out[-1].sigmoid -- ONNX single output; verify your export; `--mean/--std`).
        // Dynamic height/width -> default 1024 (matches rembg + preprocessor_config).
        // NOT bundled; `scripts/fetch-models.ps1`. LICENSE `other`/Bria RMBG-2.0
        // non-commercial (CC-BY-NC-4.0) per HF card; NOT rmbg3.
        { "rmbg2", "rmbg2.onnx", "RMBG-2.0 (Bria RMBG-2.0)",
          "https://huggingface.co/briaai/RMBG-2.0 onnx/model.onnx (+model_fp16) / rembg bria-rmbg-2.0.onnx; not bundled",
          "ONNX pixel_values[1,3,H,W]; ImageNet 0.485,0.456,0.406/0.229,0.224,0.225; /255; "
          "alphas first output + channel0 + min-max; dynamic size->1024; sigmoid per your export (--mean/--std); "
          "license other Bria RMBG-2.0 non-commercial; see docs/RMBG2.md; NOT rmbg3",
          true, {0.485,0.456,0.406}, {0.229,0.224,0.225}, false, 1024 },

        // RMBG-2.0 FP16 ONNX export (elem float IO; weights fp16); user-supplied `models\rmbg2_fp16.onnx`.
        { "rmbg2_fp16", "rmbg2_fp16.onnx", "RMBG-2.0 (Bria RMBG-2.0, fp16)",
          "https://huggingface.co/briaai/RMBG-2.0 onnx/model_fp16.onnx; not bundled; elem float32 IO + fp16 weights (verify); `rmbg2_fp16`",
          "ONNX pixel_values[1,3,H,W]; ImageNet; /255; alphas first output + channel0 + min-max; dynamic->1024; fp16 weights; verify sigmoid; license other Bria; NOT rmbg3",
          true, {0.485,0.456,0.406}, {0.229,0.224,0.225}, false, 1024 },

        // ---- BEN2 (Background Erase Network 2) -----------------------------
        // PramaLLC/BEN2, MIT. `BEN2_Base.onnx` (single input [1,3,1024,1024],
        // single mask output, /255->[0,1], NO mean/std normalization; min-max
        // output; bilinear resize; Confidence-Guided-Matting refiner is part of
        // the ONNX graph). NOT bundled. Preprocessing taken from BEN2's own
        // onnx_run.py; accuracy in THIS app NOT independently verified.
        { "ben2", "BEN2_Base.onnx", "BEN2 (Background Erase Network 2)",
          "https://huggingface.co/PramaLLC/BEN2 (BEN2_Base.onnx; MIT; not bundled)",
          "ONNX [1,3,1024,1024] /255 [0,1] no mean/std; --mean 0,0,0 --std 1,1,1; "
          "min-max output; refine_foreground extra stage NOT re-implemented; see docs/BACKGROUND_REMOVAL_MODELS.md",
          true, {0.0,0.0,0.0}, {1.0,1.0,1.0} },

        // ---- BiRefNet (Bilateral Reference for high-resolution DIS) ---------
        // ZhengPeng7/BiRefNet, MIT, arXiv 2401.03407. ONNX exports:
        // onnx-community/BiRefNet-ONNX `onnx/model.onnx`, rembg
        // `BiRefNet-general-epoch_244.onnx`, `BiRefNet_lite-ONNX`, etc.
        // [1,3,1024,1024]; BGR->RGB /255; ImageNet (0.485,0.456,0.406)/(0.229,0.224,0.225);
        // FIRST output (output_image/outputs[0]), channel 0; **sigmoid** then min-max;
        // bilinear resize. NOT bundled. rembg applies sigmoid+min-max; raw PyTorch
        // `out[-1].sigmoid()`. accuracy NOT independently verified here.
        { "birefnet", "birefnet.onnx", "BiRefNet (Bilateral Reference DIS)",
          "https://huggingface.co/ZhengPeng7/BiRefNet + onnx-community/BiRefNet-ONNX (ONNX; MIT; not bundled)",
          "ONNX [1,3,1024,1024]; ImageNet mean 0.485,0.456,0.406 std 0.229,0.224,0.225; "
          "sigmoid output then min-max; first output; see docs/BiRefNet.md; accuracy unverified; "
          "scripts/fetch-models.ps1 downloads onnx-community/BiRefNet-ONNX onnx/model.onnx",
          true, {0.485,0.456,0.406}, {0.229,0.224,0.225}, true },

        // BiRefNet-Lite (ZhengPeng7/BiRefNet_lite; onnx-community/BiRefNet_lite-ONNX; swin; MIT)
        { "birefnet-lite", "birefnet-lite.onnx", "BiRefNet-Lite (Bilateral Reference DIS, lite)",
          "https://huggingface.co/onnx-community/BiRefNet_lite-ONNX (onnx/model.onnx; MIT; base ZhengPeng7/BiRefNet_lite; not bundled)",
          "ONNX [1,3,1024,1024]; ImageNet; sigmoid then min-max; first output; ~224MB model.onnx (+~114MB fp16); "
          "scripts/fetch-models.ps1 downloads; accuracy unverified",
          true, {0.485,0.456,0.406}, {0.229,0.224,0.225}, true },
    };
    return kRegistry;
}

static const ModelPreset* findModelPreset(const std::string& name) {
    for (const auto& p : modelRegistry()) {
        if (p.name == name) return &p;
    }
    return nullptr;
}

static bool looksLikePath(const std::string& s) {
    // Contains a path separator, a drive letter, or ends in .onnx => treat as path.
    if (s.find('/') != std::string::npos || s.find('\\') != std::string::npos) return true;
    if (s.size() >= 2 && s[1] == ':') return true;                       // Windows drive
    if (s.size() >= 4 && s.compare(s.size() - 4, 4, ".onnx") == 0) return true;
    return false;
}

static std::string envOrEmpty(const char* name) {
    const char* v = std::getenv(name);
    return v ? std::string(v) : std::string();
}

// Resolve `--model` value to a concrete .onnx filesystem path.
//   * A path that exists is returned unchanged.
//   * A registered name (e.g. `rmbg2`) is resolved to `<name>.onnx`
//     searched under: `modelDir` (--model-dir), $REMBGCPP_MODEL_DIR,
//     exe-dir, exe-dir/models, <name>.onnx / models/<name>.onnx, cwd, cwd/models.
// `modelDir`, when non-empty (--model-dir), is searched FIRST as the base
// models directory. It is combined with <name>.onnx / <name> and a `models/`
// subdirectory.
static std::string resolveModelPath(const std::string& modelArg, const std::string& modelDir = "") {
    if (modelArg.empty()) return modelArg;

    std::error_code ec;
    // 1) Already an existing path (relative or absolute).
    if (fs::exists(fs::path(modelArg), ec)) return modelArg;
    // Also allow a path relative to --model-dir.
    if (!modelDir.empty()) {
        std::error_code ecRel;
        fs::path joined = fs::path(modelDir) / modelArg;
        if (fs::exists(joined, ecRel)) return joined.string();
    }

    // 2) A bare path that just isn't checked yet / a path with .onnx:
    //    return it unchanged; ONNX Runtime will report a clear error.
    if (looksLikePath(modelArg)) return modelArg;

    // 3) Registered model name -> find its .onnx.
    std::string onnxFile = modelArg + ".onnx";
    const ModelPreset* preset = findModelPreset(modelArg);
    if (preset) onnxFile = preset->onnxFile;

    std::vector<std::string> names;
    names.push_back(onnxFile);                 // <name>.onnx
    names.push_back(modelArg);                 // raw name
    if (preset) names.push_back(preset->name + ".onnx");

    std::vector<fs::path> dirs;
    // --model-dir (CLI) takes precedence as base models directory.
    if (!modelDir.empty()) {
        dirs.push_back(fs::path(modelDir));
        dirs.push_back(fs::path(modelDir) / modelArg);
        dirs.push_back(fs::path(modelDir) / onnxFile);
        dirs.push_back(fs::path(modelDir) / "models");
        dirs.push_back(fs::path(modelDir) / "models" / modelArg);
    }
    std::string modelDirEnv = envOrEmpty("REMBGCPP_MODEL_DIR");
    if (!modelDirEnv.empty()) {
        dirs.push_back(fs::path(modelDirEnv));
        dirs.push_back(fs::path(modelDirEnv) / modelArg);
        dirs.push_back(fs::path(modelDirEnv) / onnxFile);
    }
    std::string exe = currentExecutablePath();
    if (!exe.empty()) {
        fs::path exeDir = fs::path(exe).parent_path();
        dirs.push_back(exeDir);
        dirs.push_back(exeDir / "models");
        dirs.push_back(exeDir / "models" / modelArg);
    }
    std::error_code ec2;
    fs::path cwd = fs::current_path(ec2);
    if (!ec2) {
        dirs.push_back(cwd);
        dirs.push_back(cwd / "models");
        dirs.push_back(cwd / "models" / modelArg);
    }

    for (const auto& d : dirs) {
        for (const auto& n : names) {
            fs::path candidate = d / n;
            std::error_code ec3;
            if (fs::exists(candidate, ec3)) return candidate.string();
        }
    }

    // Not found: return the canonical name so ONNX Runtime emits a clear
    // "model file not found" error referencing what we looked for.
    return onnxFile;
}

// ---------------------------------------------------------------------------
// Processing options
// ---------------------------------------------------------------------------
struct ProcessingOptions {
    string quality = "balanced";
    int iterations = 8;
    int margin = -1;  // -1 = auto
    string edgeMode = "guided";
    bool verbose = false;
    double kernelScale = 1.0;
    bool useML = false;
    string modelPath = "";
    string modelName = "";  // original --model token (alias or path), informational
    string modelFile = "";  // --model-file: explicit ONNX file path (takes precedence over --model)
    bool sigmoid = false;   // apply sigmoid to ML output before min-max (set by model preset; e.g. birefnet, rmbg2)
    bool gpu = false;       // --gpu: try CUDA first, then DirectML, then Vulkan, then CPU
    int gpuDevice = 0;      // --gpu-device: provider device index (CUDA / DirectML)
    int64_t inputSize = 320; // preferred square input size for DYNAMIC models (rmbg2=1024; else 320); model-fixed wins
    int ortLogLevel = 3;     // ONNX Runtime log severity; 3=ERROR (silence warnings); --ort-log-level
    string modelDir  = "";  // --model-dir: base models directory for name resolution
    // ML input normalization (RGB order, applied after scaling to [0,1]).
    // Defaults match Bria RMBG / ISNet models (mean 0.5, std 1.0).
    double mean[3] = {0.5, 0.5, 0.5};
    double stdv[3] = {1.0, 1.0, 1.0};
};

// Apply quality preset to options
void applyPreset(ProcessingOptions& opts) {
    if (opts.quality == "fast") {
        opts.iterations = 5;
        opts.edgeMode = "blur";
        opts.kernelScale = 0.5;
    } else if (opts.quality == "quality") {
        opts.iterations = 12;
        opts.edgeMode = "guided";
        opts.kernelScale = 1.5;
    }
    // balanced is default (iterations=8, edgeMode="guided", kernelScale=1.0)
}

// Load image from file or stdin
Mat loadImage(const string& path) {
    if (path == "-") {
        // Read from stdin
        #ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
        #endif

        // Read entire stdin into buffer
        vector<uchar> buffer(istreambuf_iterator<char>(cin), {});

        if (buffer.empty()) {
            cerr << "Error: No data received from stdin" << endl;
            exit(1);
        }

        // Decode image from buffer
        Mat img = imdecode(buffer, IMREAD_COLOR);

        if (img.empty()) {
            cerr << "Error: Could not decode image from stdin" << endl;
            exit(1);
        }

        return img;
    } else {
        // Read from file
        Mat img = imread(path, IMREAD_COLOR);

        if (img.empty()) {
            cerr << "Error: Could not open or find the image: " << path << endl;
            exit(1);
        }

        return img;
    }
}

#ifdef WITH_ML
// Run ML-based segmentation using ONNX model.
//
// Execution provider selection:
//   * `gpu=false` (default): CPU only.
//   * `gpu=true`  (--gpu):   try CUDA first, then DirectML, then Vulkan, then CPU.
//                 `Ort::GetAvailableProviders` is checked; providers that are
//                 not present in this ORT build are skipped. Session creation
//                 AND inference are retried on the next provider if one throws
//                 `Ort::Exception`. A clear message is printed for each attempt.
//
// NOTE (honest):
//   - CUDA requires a CUDA-enabled ORT build (onnxruntime-win-x64-gpu /
//     Microsoft.ML.OnnxRuntime.Gpu) + NVIDIA CUDA 12.x/cuDNN 9 runtime DLLs.
//   - DirectML is the practical Windows GPU path: the staged ORT package is
//     `Microsoft.ML.OnnxRuntime.DirectML`, it uses Direct3D 12 and the inbox
//     `DirectML.dll` (Windows 10 1903+), so it needs no CUDA/cuDNN install.
//   - ONNX Runtime 1.19.2 has NO official `VulkanExecutionProvider`; the
//     attempt is kept for custom ORT builds and skipped otherwise.
//   - OpenCV pre/post-processing (resize/RGB/merge) always runs on CPU.
static float halfToFloat(uint16_t h) { /* IEEE754 binary16 -> float32 */ uint32_t sign=(uint32_t)(h&0x8000u)<<16; uint32_t exp=(h>>10)&0x1F; uint32_t mant=h&0x3FF; uint32_t f; if(exp==0){ if(mant==0){ f=sign; } else { exp=1; while((mant&0x400u)==0){ mant<<=1; exp--; } mant&=0x3FFu; f=sign|((exp+112)<<23)|(mant<<13); } } else if(exp==31){ f=sign|0x7F800000u|(mant<<13); } else { f=sign|((exp+112)<<23)|(mant<<13); } float out; memcpy(&out,&f,4); return out; }
Mat runMLSegmentation(const Mat& image, const string& modelPath, const double mean[3], const double stdv[3],
                      bool verbose, bool sigmoidMask = false, bool gpu = false, int64_t defaultInputSize = 320,
                      int ortLogLevel = ORT_LOGGING_LEVEL_ERROR, int gpuDevice = 0) {
    // Build the provider attempt list.
    // `dmlNoFusion` retries DirectML with graph fusion disabled: some models
    // (e.g. full `birefnet`) hit a bad DML fused node -> 887A0001.
    struct ProviderAttempt { std::string name; bool dmlNoFusion; };
    std::vector<ProviderAttempt> attempts;
    if (gpu) {
        attempts.push_back({"CUDA", false});
#ifdef REMBGCPP_HAVE_DML
        attempts.push_back({"DML", false});
        attempts.push_back({"DML", true});
#endif
        attempts.push_back({"Vulkan", false});
    }
    attempts.push_back({"CPU", false});

    // What this ORT build actually offers.
    std::vector<std::string> available;
    try { available = Ort::GetAvailableProviders(); } catch (...) { available.push_back("CPU"); }
    if (verbose) {
        cerr << "Execution providers requested: ";
        for (size_t k = 0; k < attempts.size(); k++) {
            cerr << attempts[k].name; if (attempts[k].dmlNoFusion) cerr << "(no-fusion)";
            if (k+1<attempts.size()) cerr << ",";
        }
        cerr << " | available in this ORT build: ";
        for (size_t k = 0; k < available.size(); k++) { cerr << available[k]; if (k+1<available.size()) cerr << ","; }
        cerr << endl;
    }

    std::string lastError;
    // Initialize ONNX Runtime once.
    // Silence ORT warnings (Shape mismatch / MergeShapeInfo lenient-fallback spam from `rmbg2_fp16` etc.).
    // Our own errors still print; real ORT errors (Ort::Exception) still propagate. Adjustable via --ort-log-level.
    Ort::Env env(static_cast<OrtLoggingLevel>(ortLogLevel), "Rembgcpp");
    Ort::AllocatorWithDefaultOptions allocator;
    std::basic_string<ORTCHAR_T> ortModelPath = toOrtPath(modelPath);

    // Preprocess ONCE (CPU): BGR->RGB, scale to [0,1]. Size applied per provider.
    Mat base_rgb_full = image.clone();
    cvtColor(base_rgb_full, base_rgb_full, COLOR_BGR2RGB);

    for (size_t pi = 0; pi < attempts.size(); pi++) {
        const std::string provider = attempts[pi].name;
        const bool dmlNoFusion = attempts[pi].dmlNoFusion;
        const std::string label = dmlNoFusion ? provider + " (graph fusion off)" : provider;
        try {
            // Skip providers not present in this ORT build (CPU always kept).
            // GetAvailableProviders returns e.g. "DmlExecutionProvider"
            // (case-insensitive match so "DML" works).
            auto iequals = [](const std::string& a, const std::string& b) {
                if (a.size() != b.size()) return false;
                for (size_t k = 0; k < a.size(); k++)
                    if (std::tolower((unsigned char)a[k]) != std::tolower((unsigned char)b[k])) return false;
                return true;
            };
            bool present = (provider == "CPU");
            for (size_t a = 0; a < available.size(); a++) {
                if (iequals(available[a], provider) || iequals(available[a], provider + "ExecutionProvider")) { present = true; break; }
            }
            if (!present) {
                if (verbose) cerr << "[gpu] provider '" << provider << "' not available in this ORT build; skipping" << endl;
                continue;
            }
            if (verbose) cerr << "[gpu] trying execution provider: " << label << " (device " << gpuDevice << ")" << endl;

            // ---- Session options + append provider --------------------------
            Ort::SessionOptions session_options;
            // CPU benefits from ORT's default thread pool; GPU providers are
            // single-threaded here (the compute happens on the device).
            session_options.SetIntraOpNumThreads(provider == "CPU" ? 0 : 1);
            session_options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_EXTENDED);
            session_options.SetLogSeverityLevel(ortLogLevel);   // silence ORT warnings by default

            if (provider == "CPU") {
                // CPU is the default ORT provider; nothing to append.
            } else if (provider == "CUDA") {
                OrtCUDAProviderOptions cuda_opts; memset(&cuda_opts, 0, sizeof(cuda_opts));
                cuda_opts.device_id = gpuDevice;
                cuda_opts.cudnn_conv_algo_search = OrtCudnnConvAlgoSearchExhaustive;
                cuda_opts.gpu_mem_limit = SIZE_MAX;
                cuda_opts.arena_extend_strategy = 0;
                cuda_opts.do_copy_in_default_stream = 1;
                session_options.AppendExecutionProvider_CUDA(cuda_opts);
            } else if (provider == "DML") {
#ifdef REMBGCPP_HAVE_DML
                // DirectML EP: Direct3D 12 GPU, no CUDA toolkit required.
                // Some models produce an invalid fused node -> retry with fusion off.
                if (dmlNoFusion) session_options.AddConfigEntry("ep.dml.disable_graph_fusion", "1");
                Ort::ThrowOnError(OrtSessionOptionsAppendExecutionProvider_DML(session_options, gpuDevice));
#else
                continue;
#endif
            } else if (provider == "Vulkan") {
                // No official ORT Vulkan EP; attempt by name. Falls through on Ort::Exception.
                session_options.AppendExecutionProvider("Vulkan", {});
            }

            if (verbose) cerr << "Loading ML model: " << modelPath << " (provider=" << label << ")" << endl;

            // ---- Load model -------------------------------------------------
            Ort::Session session(env, ortModelPath.c_str(), session_options);

            size_t num_input_nodes = session.GetInputCount();
            if (num_input_nodes == 0) { cerr << "Error: Model has no input nodes" << endl; exit(1); }

            Ort::AllocatedStringPtr input_name_ptr = session.GetInputNameAllocated(0, allocator);
            string input_name_str(input_name_ptr.get());

            Ort::TypeInfo input_type_info = session.GetInputTypeInfo(0);
            auto input_tensor_info = input_type_info.GetTensorTypeAndShapeInfo();
            vector<int64_t> input_shape_vec = input_tensor_info.GetShape();
            ONNXTensorElementDataType input_elem = input_tensor_info.GetElementType();

            if (verbose) {
                cerr << "Model input name: " << input_name_str << " elem=" << (int)input_elem << endl;
                cerr << "Model input shape: [";
                for (size_t i = 0; i < input_shape_vec.size(); i++) { cerr << input_shape_vec[i]; if (i+1<input_shape_vec.size()) cerr << ", "; }
                cerr << "]" << endl;
            }

            // Handle dynamic dimensions (-1) - model value, else defaultInputSize (rmbg2=1024; else 320).
            int64_t batch_size = (input_shape_vec.size() > 0 && input_shape_vec[0] > 0) ? input_shape_vec[0] : 1;
            int64_t channels   = (input_shape_vec.size() > 1 && input_shape_vec[1] > 0) ? input_shape_vec[1] : 3;
            int64_t input_height = (input_shape_vec.size() > 2 && input_shape_vec[2] > 0) ? input_shape_vec[2] : defaultInputSize;
            int64_t input_width  = (input_shape_vec.size() > 3 && input_shape_vec[3] > 0) ? input_shape_vec[3] : defaultInputSize;

            if (verbose) cerr << "Using input dimensions: " << batch_size << "x" << channels << "x" << input_height << "x" << input_width << endl;

            // Preprocess to tensor size.
            Mat resized, rgb;
            resize(image, resized, Size((int)input_width, (int)input_height));
            cvtColor(resized, rgb, COLOR_BGR2RGB);
            rgb.convertTo(rgb, CV_32FC3, 1.0 / 255.0);

            vector<float> input_tensor_values((size_t)(batch_size * channels * input_height * input_width));
            for (int c = 0; c < channels; c++) {
                float channel_mean = (float) mean[c];
                float channel_std = (float) (stdv[c] != 0.0 ? stdv[c] : 1.0);
                for (int64_t h = 0; h < input_height; h++) {
                    for (int64_t w = 0; w < input_width; w++) {
                        input_tensor_values[(size_t)c * input_height * input_width + h * input_width + w] =
                            (rgb.at<Vec3f>((int)h, (int)w)[c] - channel_mean) / channel_std;
                    }
                }
            }

            vector<int64_t> input_shape = {batch_size, channels, input_height, input_width};
            auto memory_info = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

            // Match model input element type (float32 for most; support float16 too).
            Ort::Value input_tensor(nullptr);
            std::vector<Ort::Float16_t> input16;
            if (input_elem == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16) {
                input16.resize(input_tensor_values.size());
                for (size_t k = 0; k < input_tensor_values.size(); k++) input16[k] = Ort::Float16_t(input_tensor_values[k]);
                input_tensor = Ort::Value::CreateTensor<Ort::Float16_t>(
                    memory_info, input16.data(), input16.size(), input_shape.data(), input_shape.size());
            } else {
                input_tensor = Ort::Value::CreateTensor<float>(
                    memory_info, input_tensor_values.data(), input_tensor_values.size(),
                    input_shape.data(), input_shape.size());
            }

            size_t num_output_nodes = session.GetOutputCount();
            if (num_output_nodes == 0) { cerr << "Error: Model has no output nodes" << endl; exit(1); }

            Ort::AllocatedStringPtr output_name_ptr = session.GetOutputNameAllocated(0, allocator);
            string output_name_str(output_name_ptr.get());
            if (verbose) { cerr << "Model output name: " << output_name_str << endl; cerr << "Running ML inference (" << provider << ")..." << endl; }

            const char* input_names[] = {input_name_str.c_str()};
            const char* output_names[] = {output_name_str.c_str()};

            auto output_tensors = session.Run(Ort::RunOptions{nullptr}, input_names, &input_tensor, 1, output_names, 1);

            auto out_info = output_tensors[0].GetTensorTypeAndShapeInfo();
            auto output_shape = out_info.GetShape();
            ONNXTensorElementDataType out_elem = out_info.GetElementType();

            // Copy output to a contiguous CV_32F buffer (support float + float16 outputs).
            std::vector<float> out_float;
            float* output_data = nullptr;
            int64_t out_total = 1; for (size_t d = 0; d < output_shape.size(); d++) out_total *= output_shape[d];
            if (out_elem == ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT16) {
                Ort::Float16_t* p = output_tensors[0].GetTensorMutableData<Ort::Float16_t>();
                out_float.resize((size_t)out_total);
                for (int64_t k = 0; k < out_total; k++) out_float[(size_t)k] = halfToFloat(p[k].val);
                output_data = out_float.data();
            } else {
                output_data = output_tensors[0].GetTensorMutableData<float>();
            }

            if (verbose) {
                cerr << "Output shape: ["; for (size_t i = 0; i < output_shape.size(); i++) { cerr << output_shape[i]; if (i+1<output_shape.size()) cerr << ", "; } cerr << "] elem=" << (int)out_elem << endl;
            }

            Mat mask;
            if (output_shape.size() == 4) {
                int64_t out_height = output_shape[2]; int64_t out_width = output_shape[3];
                mask = Mat((int)out_height, (int)out_width, CV_32F, output_data);
            } else if (output_shape.size() == 3) {
                int64_t out_height = output_shape[1]; int64_t out_width = output_shape[2];
                mask = Mat((int)out_height, (int)out_width, CV_32F, output_data);
            } else if (output_shape.size() == 2) {
                int64_t out_height = output_shape[0]; int64_t out_width = output_shape[1];
                mask = Mat((int)out_height, (int)out_width, CV_32F, output_data);
            } else {
                cerr << "Error: Unsupported output shape with " << output_shape.size() << " dimensions" << endl; exit(1);
            }

            // Optional sigmoid before min-max (BiRefNet / RMBG-2.0; rembg + onnx-community).
            Mat mask_in = mask;
            if (sigmoidMask) {
                mask_in = Mat(mask.rows, mask.cols, CV_32F);
                for (int r = 0; r < mask.rows; r++) {
                    const float* sp = mask.ptr<float>(r); float* dp = mask_in.ptr<float>(r);
                    for (int c = 0; c < mask.cols; c++) { float v = sp[c]; dp[c] = 1.0f / (1.0f + std::exp(-v)); }
                }
            }

            // Min-max normalize to [0,1], resize, 8-bit.
            double mask_min = 0.0, mask_max = 0.0;
            minMaxLoc(mask_in, &mask_min, &mask_max);
            Mat norm_mask;
            if (mask_max - mask_min > 1e-6) mask_in.convertTo(norm_mask, CV_32F, 1.0 / (mask_max - mask_min), -mask_min / (mask_max - mask_min));
            else mask_in.convertTo(norm_mask, CV_32F);

            Mat result_mask;
            resize(norm_mask, result_mask, image.size());
            result_mask.convertTo(result_mask, CV_8UC1, 255.0);

            if (verbose) cerr << "ML inference completed (provider=" << label << ")" << endl;
            else if (provider != "CPU") cerr << "[gpu] inference ran on " << label << " (device " << gpuDevice << ")" << endl;
            return result_mask;

        } catch (const Ort::Exception& e) {
            lastError = e.what();
            cerr << "[gpu] provider '" << label << "' failed: " << e.what() << endl;
            if (pi + 1 < attempts.size()) cerr << "[gpu] falling back to '" << attempts[pi + 1].name << "'" << endl;
        }
    }

    cerr << "ONNX Runtime error: all execution providers failed. Last error: " << lastError << endl;
    if (gpu) cerr << "Hint: CUDA needs a CUDA-enabled ONNX Runtime build (Microsoft.ML.OnnxRuntime.Gpu) + NVIDIA CUDA 12.x/cuDNN 9; "
                     "DirectML needs the DirectML ORT build (Microsoft.ML.OnnxRuntime.DirectML) + DirectML.dll (inbox on Windows 10 1903+); "
                     "Vulkan needs an ORT build with VulkanExecutionProvider. CPU always works." << endl;
    exit(1);
}

#endif

// Save image to file or stdout
void saveImage(const string& path, const Mat& img) {
    vector<int> compression_params;
    compression_params.push_back(IMWRITE_PNG_COMPRESSION);
    compression_params.push_back(9);

    if (path == "-") {
        // Write to stdout
        #ifdef _WIN32
        _setmode(_fileno(stdout), _O_BINARY);
        #endif

        // Encode image to PNG buffer
        vector<uchar> buffer;
        if (!imencode(".png", img, buffer, compression_params)) {
            cerr << "Error: Could not encode image to PNG" << endl;
            exit(1);
        }

        // Write buffer to stdout
        cout.write(reinterpret_cast<char*>(buffer.data()), (std::streamsize)buffer.size());
        cout.flush();
    } else {
        // Write to file
        if (!imwrite(path, img, compression_params)) {
            cerr << "Error: Could not save output image: " << path << endl;
            exit(1);
        }
    }
}

void removeBackground(const string& inputPath, const string& outputPath, const ProcessingOptions& opts) {
    // Read input image (from file or stdin)
    Mat image = loadImage(inputPath);

    // Suppress verbose output when writing to stdout to avoid corrupting image data
    bool showVerbose = opts.verbose && (outputPath != "-");

    if (showVerbose) {
        cout << "Image loaded: " << image.cols << "x" << image.rows << endl;
        cout << "Processing options:" << endl;
        cout << "  Mode: " << (opts.useML ? "ML" : "GrabCut") << endl;
        if (opts.useML) {
            if (!opts.modelName.empty()) cout << "  Model: " << opts.modelName << endl;
            if (!opts.modelPath.empty())  cout << "  Model path: " << opts.modelPath << endl;
        } else {
            cout << "  Quality: " << opts.quality << endl;
            cout << "  Iterations: " << opts.iterations << endl;
            cout << "  Edge mode: " << opts.edgeMode << endl;
            cout << "  Kernel scale: " << opts.kernelScale << endl;
        }
    }

    Mat mask2;

#ifdef WITH_ML
    if (opts.useML) {
        // Use ML-based segmentation
        if (opts.modelPath.empty()) {
            cerr << "Error: ML mode (default) requires --model <path|name> to specify a model" << endl;
            cerr << "       e.g. --model rmbg2, --model-file /path/to/u2net.onnx, or --model-dir <dir> + --model <name>" << endl;
            cerr << "       Use --grabcut to use the traditional GrabCut algorithm instead" << endl;
            exit(1);
        }
        mask2 = runMLSegmentation(image, opts.modelPath, opts.mean, opts.stdv, showVerbose, opts.sigmoid, opts.gpu, opts.inputSize, opts.ortLogLevel, opts.gpuDevice);
    } else
#else
    if (opts.useML) {
        cerr << "Error: ML mode not available. Binary was compiled without WITH_ML flag." << endl;
        cerr << "To use ML mode, rebuild with ML support enabled." << endl;
        exit(1);
    }
#endif
    {
        // Use traditional GrabCut algorithm for background removal
        Mat mask = Mat::zeros(image.size(), CV_8UC1);

        int inset_x, inset_y;
        if (opts.margin >= 0) {
            // Use user-specified margin
            inset_x = opts.margin;
            inset_y = opts.margin;
        } else {
            // Proportional inset: 2% of dimensions or minimum 5px
            inset_x = std::max(5, image.cols / 50);
            inset_y = std::max(5, image.rows / 50);
        }
        // Clamp so the rectangle stays inside the image on tiny inputs.
        inset_x = std::min(inset_x, (image.cols - 1) / 2);
        inset_y = std::min(inset_y, (image.rows - 1) / 2);
        Rect rectangle(inset_x, inset_y,
                       std::max(1, image.cols - 2 * inset_x),
                       std::max(1, image.rows - 2 * inset_y));
        Mat bgModel, fgModel;

        if (showVerbose) {
            cout << "Processing image with GrabCut algorithm..." << endl;
        }

        // Run GrabCut
        grabCut(image, mask, rectangle, bgModel, fgModel, opts.iterations, GC_INIT_WITH_RECT);

        // Create binary mask (0 = background, 255 = foreground)
        mask2 = (mask == GC_FGD) | (mask == GC_PR_FGD);
        mask2.convertTo(mask2, CV_8UC1, 255);

        // Apply morphological operations to clean up mask
        // Calculate kernel size based on image dimensions and scale factor
        int base_dim = std::min(image.cols, image.rows);
        int kernel_size = std::max(3, std::min(15, static_cast<int>((base_dim / 150) * opts.kernelScale)));
        if (kernel_size % 2 == 0) kernel_size++;  // Must be odd

        Mat kernel = getStructuringElement(MORPH_ELLIPSE, Size(kernel_size, kernel_size));
        morphologyEx(mask2, mask2, MORPH_CLOSE, kernel);
        morphologyEx(mask2, mask2, MORPH_OPEN, kernel);

        // Apply edge refinement based on selected mode
        if (opts.edgeMode == "guided") {
#ifdef HAVE_OPENCV_CONTRIB
            // Edge-preserving guided filter for best boundary quality
            Mat mask_float, image_gray, image_gray_float;
            mask2.convertTo(mask_float, CV_32F, 1.0/255.0);

            cvtColor(image, image_gray, COLOR_BGR2GRAY);
            image_gray.convertTo(image_gray_float, CV_32F, 1.0/255.0);

            int guide_radius = std::max(4, kernel_size);
            double eps = 0.01;

            Mat refined;
            ximgproc::guidedFilter(image_gray_float, mask_float, refined, guide_radius, eps);
            refined.convertTo(mask2, CV_8UC1, 255.0);
#else
            // Fallback to bilateral filter if opencv_contrib not available
            Mat mask_float;
            mask2.convertTo(mask_float, CV_32F);
            Mat filtered;
            bilateralFilter(mask_float, filtered, 9, 75, 75);
            filtered.convertTo(mask2, CV_8UC1);
#endif
        } else if (opts.edgeMode == "bilateral") {
            // Bilateral filter for edge-preserving smoothing
            Mat mask_float;
            mask2.convertTo(mask_float, CV_32F);
            Mat filtered;
            bilateralFilter(mask_float, filtered, 9, 75, 75);
            filtered.convertTo(mask2, CV_8UC1);
        } else {
            // Simple Gaussian blur (fast mode)
            int blur_size = std::max(5, kernel_size * 2 + 1);
            if (blur_size % 2 == 0) blur_size++;
            double sigma = blur_size / 4.0;
            GaussianBlur(mask2, mask2, Size(blur_size, blur_size), sigma);
        }
    }

    // Create output image with alpha channel
    Mat result;
    vector<Mat> channels;
    split(image, channels);
    channels.push_back(mask2); // Add alpha channel
    merge(channels, result);

    // Save output (to file or stdout)
    saveImage(outputPath, result);

    // Success message (skip for stdout to avoid mixing with image data)
    if (outputPath != "-") {
        cout << "OK Background removed successfully -> " << outputPath << endl;
    }
}

void printModels() {
    cout << "Registered models (--model accepts a name or a path to an .onnx file):" << endl;
    for (const auto& p : modelRegistry()) {
        cout << endl;
        cout << "  " << p.name << endl;
        cout << "      file:   " << p.onnxFile << endl;
        cout << "      name:   " << p.displayName << endl;
        cout << "      source: " << p.source << endl;
        cout << "      notes:  " << p.notes << endl;
    }
    cout << endl;
    cout << "Model search path: --model-dir, $REMBGCPP_MODEL_DIR, <exe-dir>, <exe-dir>/models, ./models, cwd" << endl;
}

int main(int argc, char** argv) {
    string inputPath, outputPath;
    ProcessingOptions opts;
    bool meanSet = false;  // --mean given explicitly
    bool stdSet  = false;  // --std given explicitly

#ifdef WITH_ML
    // ML mode is default when compiled with ML support
    opts.useML = true;
#endif

    // Parse command line arguments
    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if ((arg == "-i" || arg == "--input") && i + 1 < argc) {
            inputPath = argv[++i];
        } else if ((arg == "-o" || arg == "--output") && i + 1 < argc) {
            outputPath = argv[++i];
        } else if ((arg == "-q" || arg == "--quality") && i + 1 < argc) {
            opts.quality = argv[++i];
            if (opts.quality != "fast" && opts.quality != "balanced" && opts.quality != "quality") {
                cerr << "Error: Invalid quality preset. Use: fast, balanced, or quality" << endl;
                return 1;
            }
        } else if ((arg == "-n" || arg == "--iterations") && i + 1 < argc) {
            opts.iterations = stoi(argv[++i]);
            if (opts.iterations < 1 || opts.iterations > 20) {
                cerr << "Error: Iterations must be between 1 and 20" << endl;
                return 1;
            }
        } else if ((arg == "-m" || arg == "--margin") && i + 1 < argc) {
            opts.margin = stoi(argv[++i]);
            if (opts.margin < 0) {
                cerr << "Error: Margin must be >= 0" << endl;
                return 1;
            }
        } else if ((arg == "-e" || arg == "--edge-mode") && i + 1 < argc) {
            opts.edgeMode = argv[++i];
            if (opts.edgeMode != "blur" && opts.edgeMode != "bilateral" && opts.edgeMode != "guided") {
                cerr << "Error: Invalid edge mode. Use: blur, bilateral, or guided" << endl;
                return 1;
            }
        } else if (arg == "-v" || arg == "--verbose") {
            opts.verbose = true;
        } else if (arg == "--ml") {
            opts.useML = true;
        } else if (arg == "--grabcut") {
            opts.useML = false;
        } else if (arg == "--gpu") {
            opts.gpu = true;  // try CUDA first, then DirectML, then Vulkan, then CPU
        } else if (arg == "--gpu-device" && i + 1 < argc) {
            opts.gpuDevice = stoi(argv[++i]);
            if (opts.gpuDevice < 0) { cerr << "Error: --gpu-device must be >= 0" << endl; return 1; }
        } else if (arg == "--ort-log-level" && i + 1 < argc) {
            // ONNX Runtime severity: 0=VERBOSE 1=INFO 2=WARNING 3=ERROR(default,silence warnings) 4=FATAL
            opts.ortLogLevel = stoi(argv[++i]);
            if (opts.ortLogLevel < 0 || opts.ortLogLevel > 4) { cerr << "Error: --ort-log-level 0-4" << endl; return 1; }
        } else if (arg == "--model" && i + 1 < argc) {
            opts.modelName = argv[++i];
            opts.modelPath = opts.modelName; // resolved just before use
        } else if (arg == "--model-file" && i + 1 < argc) {
            // Explicit ONNX file path; takes precedence over --model/name resolution.
            opts.modelFile = argv[++i];
            opts.useML = true;
        } else if (arg == "--model-dir" && i + 1 < argc) {
            // Base models directory for registered-name / bare-name resolution.
            opts.modelDir = argv[++i];
        } else if (arg == "--mean" && i + 1 < argc) {
            if (sscanf(argv[++i], "%lf,%lf,%lf", &opts.mean[0], &opts.mean[1], &opts.mean[2]) != 3) {
                cerr << "Error: --mean expects three comma-separated values, e.g. 0.5,0.5,0.5" << endl;
                return 1;
            }
            meanSet = true;
        } else if (arg == "--std" && i + 1 < argc) {
            if (sscanf(argv[++i], "%lf,%lf,%lf", &opts.stdv[0], &opts.stdv[1], &opts.stdv[2]) != 3) {
                cerr << "Error: --std expects three comma-separated values, e.g. 1.0,1.0,1.0" << endl;
                return 1;
            }
            stdSet = true;
        } else if (arg == "--list-models") {
            printModels();
            return 0;
        } else if (arg == "-h" || arg == "--help") {
            cout << "Rembg.Cpp - Background Removal CLI (Rembgcpp)" << endl;
            cout << "Usage: Rembgcpp -i <input> -o <output> [options]" << endl;
            cout << endl;
            cout << "Required:" << endl;
            cout << "  -i, --input <path>       Input image file path (use '-' for stdin)" << endl;
            cout << "  -o, --output <path>      Output image file path (use '-' for stdout)" << endl;
            cout << endl;
            cout << "Options:" << endl;
            cout << "  -q, --quality <preset>   Quality preset: fast, balanced, quality" << endl;
            cout << "                           (default: balanced)" << endl;
            cout << "  -n, --iterations <n>     GrabCut iterations (1-20, default: 8)" << endl;
            cout << "  -m, --margin <pixels>    Edge margin/inset in pixels (default: auto)" << endl;
            cout << "  -e, --edge-mode <mode>   Edge refinement: blur, bilateral, guided" << endl;
            cout << "                           (default: guided)" << endl;
            cout << "  -v, --verbose            Show detailed processing information" << endl;
            cout << "  --list-models            List registered ML models" << endl;
            cout << "  -h, --help               Show this help message" << endl;
            cout << endl;
#ifdef WITH_ML
            cout << "ML Options (ML enabled by default):" << endl;
            cout << "  --model <path|name>      ONNX model path OR registered name" << endl;
            cout << "                           e.g. rmbg2, rmbg2_fp16, birefnet, birefnet-lite, ben2, isnet-general-use, u2net.onnx" << endl;
            cout << "  --model-file <path>      Explicit ONNX model file path (overrides --model)" << endl;
            cout << "  --model-dir <dir>        Base models directory for name resolution" << endl;
            cout << "                           (searched first; also $REMBGCPP_MODEL_DIR, <exe-dir>/models, ./models)" << endl;
            cout << "  --mean <r,g,b>           Input normalization mean, RGB (default: 0.5,0.5,0.5)" << endl;
            cout << "  --std <r,g,b>            Input normalization std, RGB (default: 1.0,1.0,1.0)" << endl;
            cout << "  --grabcut                Use GrabCut algorithm instead of ML" << endl;
            cout << "  --ml                     Force ML mode on (already default)" << endl;
            cout << "  --gpu                    Use a GPU if possible: CUDA -> DirectML -> Vulkan -> CPU" << endl;
            cout << "  --gpu-device <n>         GPU device index for CUDA/DirectML (default: 0)" << endl;
            cout << "  --ort-log-level <0-4>    ONNX Runtime log level: 0 verbose ... 3 error (default), 4 fatal" << endl;
            cout << endl;
#endif
            cout << "Quality Presets:" << endl;
            cout << "  fast      - Quick processing (5 iterations, blur)" << endl;
            cout << "  balanced  - Good quality and speed (8 iterations, guided)" << endl;
            cout << "  quality   - Best results (12 iterations, guided, 1.5x kernel)" << endl;
            cout << endl;
            cout << "Examples:" << endl;
            cout << "  Rembgcpp -i photo.jpg -o output.png" << endl;
            cout << "  Rembgcpp -i photo.jpg -o output.png -q quality" << endl;
            cout << "  Rembgcpp -i photo.jpg -o output.png -n 15 -e guided -v" << endl;
            cout << endl;
            cout << "Piping workflows:" << endl;
            cout << "  type photo.jpg | Rembgcpp -i - -o output.png" << endl;
            cout << "  Rembgcpp -i photo.jpg -o - > output.png" << endl;
            cout << "  type photo.jpg | Rembgcpp -i - -o - > output.png" << endl;
            cout << endl;
#ifdef WITH_ML
            cout << "ML mode examples (ML is default, just specify model):" << endl;
            cout << "  Rembgcpp -i photo.jpg -o output.png --model u2net.onnx" << endl;
            cout << "  Rembgcpp -i photo.jpg -o output.png --model rmbg2   # Bria RMBG-2.0 ONNX" << endl;
            cout << "  Rembgcpp -i photo.jpg -o output.png --grabcut  # Use GrabCut instead" << endl;
#endif
            return 0;
        }
    }

    if (inputPath.empty() || outputPath.empty()) {
        cerr << "Error: Both input and output paths are required." << endl;
        cerr << "Usage: Rembgcpp -i <input> -o <output> [options]" << endl;
        cerr << "Run 'Rembgcpp --help' for more information." << endl;
        return 1;
    }

#ifdef WITH_ML
    // Choose the model. `--model-file` (explicit ONNX path) wins over
    // `--model` (name/path) which wins over nothing. `--model-dir` sets the
    // base directory for name resolution.
    if (opts.useML) {
        if (!opts.modelFile.empty()) {
            // Explicit file path. Use as-is; if relative and a --model-dir is
            // given, also allow resolution relative to that directory.
            std::string mf = opts.modelFile;
            std::error_code ecMF;
            if (!fs::exists(fs::path(mf), ecMF) && !opts.modelDir.empty()) {
                fs::path joined = fs::path(opts.modelDir) / mf;
                std::error_code ecJ;
                if (fs::exists(joined, ecJ)) mf = joined.string();
            }
            opts.modelPath = mf;
        } else if (!opts.modelName.empty()) {
            // Resolve a registered model name (e.g. rmbg2, birefnet, ben2) or path.
            opts.modelPath = resolveModelPath(opts.modelName, opts.modelDir);
        } else if (!opts.modelDir.empty() && opts.modelName.empty()) {
            // --model-dir given but no name; keep modelPath empty -> clear error.
        }

        // Per-model normalization preset (e.g. ben2 -> 0/1; rmbg2/birefnet -> ImageNet; isnet -> 0.5/1.0),
        // applied only for registered names and NOT overriding explicit --mean/--std.
        const ModelPreset* preset = findModelPreset(opts.modelName);
        if (preset && preset->hasNorm) {
            if (!meanSet) { opts.mean[0]=preset->mean[0]; opts.mean[1]=preset->mean[1]; opts.mean[2]=preset->mean[2]; }
            if (!stdSet)  { opts.stdv[0]=preset->stdv[0]; opts.stdv[1]=preset->stdv[1]; opts.stdv[2]=preset->stdv[2]; } opts.sigmoid = preset->hasSigmoid; if (preset->inputSize > 0) opts.inputSize = preset->inputSize;
        }
    }
#endif

    // Apply quality preset
    applyPreset(opts);

    try {
        removeBackground(inputPath, outputPath, opts);
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }

    return 0;
}
