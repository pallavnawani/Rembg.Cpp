<#
.SYNOPSIS
    Download Windows x64 build dependencies INSIDE this repository.

.DESCRIPTION
    Rembgcpp rule: do NOT download/add/delete anything outside this folder.
    Everything is fetched into <repo>\third_party\_downloads and extracted into
    <repo>\third_party. Nothing is installed system-wide; no network writes
    outside the repository.

    Fetches:
      * OpenCV 4.10.0 Windows prebuilt  -> third_party\opencv
      * ONNX Runtime 1.19.2 (NuGet, win-x64) -> third_party\onnxruntime
        - directml (default): Microsoft.ML.OnnxRuntime.DirectML + Microsoft.AI.DirectML's
          DirectML.dll  => real GPU acceleration on Windows via Direct3D 12 (no CUDA needed)
        - gpu:  Microsoft.ML.OnnxRuntime.Gpu (CUDA EP; needs CUDA 12.x + cuDNN 9 installed)
        - cpu:  Microsoft.ML.OnnxRuntime (CPU only)

    ONNX Runtime is taken from NuGet because the microsoft/onnxruntime GitHub
    release assets are not reliably reachable from this environment.

    Requires: curl.exe (Windows 10+), tar.exe, and 7-Zip (for the OpenCV SFX).

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\fetch-windows-deps.ps1
    powershell -ExecutionPolicy Bypass -File scripts\fetch-windows-deps.ps1 -OrtFlavor gpu
    powershell -ExecutionPolicy Bypass -File scripts\fetch-windows-deps.ps1 -OrtFlavor cpu
#>
[CmdletBinding()]
param(
    [string]$OpenCvVersion = "4.10.0",
    [string]$OnnxRuntimeVersion = "1.19.2",
    # directml (default, GPU on Windows w/o CUDA) | gpu (CUDA EP) | cpu
    [ValidateSet("directml", "gpu", "cpu")]
    [string]$OrtFlavor = "directml",
    [string]$DirectMlVersion = "1.15.2"
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
$Tp       = Join-Path $RepoRoot "third_party"
$Dl       = Join-Path $Tp "_downloads"
$Tmp      = Join-Path $RepoRoot ".tmp"

New-Item -ItemType Directory -Force -Path $Dl | Out-Null
New-Item -ItemType Directory -Force -Path $Tmp | Out-Null

# Keep temp output inside the repo.
$env:TMP = $Tmp; $env:TEMP = $Tmp; $env:TMPDIR = $Tmp

# Download helper (always into $Dl inside the repo).
function Get-File([string]$Url, [string]$OutFile) {
    Write-Host "Downloading $Url"
    & curl.exe -L --fail --retry 5 --retry-delay 3 -o $OutFile $Url
    if ($LASTEXITCODE -ne 0) { throw "curl failed for $Url" }
}

# 7-Zip detection (used for the OpenCV self-extracting archive).
$7z = $null
foreach ($cand in @(
    "C:\Program Files\7-Zip\7z.exe",
    "C:\Program Files (x86)\7-Zip\7z.exe",
    (Join-Path $env:ProgramData "chocolatey\bin\7z.exe")
)) { if (Test-Path $cand) { $7z = $cand; break } }
if (-not $7z) { $7zCmd = Get-Command 7z.exe -ErrorAction SilentlyContinue; if ($7zCmd) { $7z = $7zCmd.Source } }

# ---- OpenCV ---------------------------------------------------------------
$opencvDir = Join-Path $Tp "opencv"
if (Test-Path (Join-Path $opencvDir "build\x64\vc16\lib\opencv_world4100.lib")) {
    Write-Host "OpenCV already staged at $opencvDir"
} else {
    $sfx = Join-Path $Dl "opencv-$OpenCvVersion-windows.exe"
    Get-File "https://github.com/opencv/opencv/releases/download/$OpenCvVersion/opencv-$OpenCvVersion-windows.exe" $sfx
    $extract = Join-Path $Tp "_opencv_extract"
    New-Item -ItemType Directory -Force -Path $extract | Out-Null
    if ($7z) {
        & $7z x -y $sfx "-o$extract" | Out-Null
    } else {
        # bsdtar fallback (best effort)
        & tar.exe -x -f $sfx -C $extract
    }
    $src = Get-ChildItem $extract -Directory | Select-Object -First 1
    if (Test-Path $opencvDir) { Remove-Item -Recurse -Force $opencvDir }
    Move-Item $src.FullName $opencvDir
    Write-Host "OpenCV staged at $opencvDir"
}

# ---- ONNX Runtime ---------------------------------------------------------
# Flavor:
#   directml (default) -> Microsoft.ML.OnnxRuntime.DirectML + DirectML.dll
#                         (Windows GPU via Direct3D 12; no CUDA/cuDNN needed)
#   gpu                -> Microsoft.ML.OnnxRuntime.Gpu (CUDA EP; needs CUDA 12.x + cuDNN 9)
#   cpu                -> Microsoft.ML.OnnxRuntime (CPU only)
$ortDir = Join-Path $Tp "onnxruntime"
$ortPkgId = switch ($OrtFlavor) {
    "cpu"      { "microsoft.ml.onnxruntime" }
    "gpu"      { "microsoft.ml.onnxruntime.gpu" }
    default    { "microsoft.ml.onnxruntime.directml" }
}
$ortMarker = switch ($OrtFlavor) {
    "directml" { "runtimes\win-x64\native\DirectML.dll" }
    default    { "build\native\include\onnxruntime_cxx_api.h" }
}

if (Test-Path (Join-Path $ortDir $ortMarker)) {
    Write-Host "ONNX Runtime ($OrtFlavor) already staged at $ortDir"
} else {
    $nupkg = Join-Path $Dl "$ortPkgId.$OnnxRuntimeVersion.nupkg"
    Get-File "https://api.nuget.org/v3-flatcontainer/$ortPkgId/$OnnxRuntimeVersion/$ortPkgId.$OnnxRuntimeVersion.nupkg" $nupkg
    if (Test-Path $ortDir) { Remove-Item -Recurse -Force $ortDir }
    New-Item -ItemType Directory -Force -Path $ortDir | Out-Null
    if ($7z) {
        & $7z x -y $nupkg "-o$ortDir" | Out-Null
    } else {
        & tar.exe -x -f $nupkg -C $ortDir   # nupkg is a zip
    }

    # DirectML EP needs a matching DirectML.dll; the one in System32 can be
    # ancient (2020) and fails with 887A0004 DXGI_ERROR_UNSUPPORTED.
    if ($OrtFlavor -eq "directml") {
        $dmlNupkg = Join-Path $Dl "Microsoft.AI.DirectML.$DirectMlVersion.nupkg"
        Get-File "https://api.nuget.org/v3-flatcontainer/microsoft.ai.directml/$DirectMlVersion/microsoft.ai.directml.$DirectMlVersion.nupkg" $dmlNupkg
        $dmlExtract = Join-Path $Dl "dml_extract"
        if (Test-Path $dmlExtract) { Remove-Item -Recurse -Force $dmlExtract }
        New-Item -ItemType Directory -Force -Path $dmlExtract | Out-Null
        if ($7z) { & $7z x -y $dmlNupkg "-o$dmlExtract" | Out-Null }
        else     { & tar.exe -x -f $dmlNupkg -C $dmlExtract }
        Copy-Item (Join-Path $dmlExtract "bin\x64-win\DirectML.dll") `
                  (Join-Path $ortDir "runtimes\win-x64\native\DirectML.dll") -Force
    }
    Write-Host "ONNX Runtime ($OrtFlavor) staged at $ortDir"
}

Write-Host ""
Write-Host "Dependencies ready. Now run: build-windows.bat"
