<#
.SYNOPSIS
    Download Rembgcpp ONNX segmentation models INSIDE this repository.

.DESCRIPTION
    Hard rule honored: NOTHING is downloaded / added / deleted outside this
    folder. Weights go to <repo>\models\ (which is .gitignore'd, NOT committed).
    All temp output (TMP/TEMP/TMPDIR) is inside the repo. No system installs.

    Supported `--model` names after fetching (see `Rembgcpp --list-models`):
      birefnet, birefnet-lite, ben2   (and aliases below)

.PARAMETER Models
    Which models to fetch. Default: birefnet-lite + ben2 (practical sizes).
    Choices: birefnet, birefnet-lite, birefnet-lite-fp16, birefnet-general,
             birefnet-general-lite, ben2, ben2-base, all, none.
    (birefnet = onnx-community/BiRefNet-ONNX ~972MB full; birefnet-lite ~224MB;
     birefnet-lite-fp16 ~114MB; ben2 ~223MB. birefnet-lite + ben2 ~450MB.)

.PARAMETER ModelDir
    Directory to place weights. Default <repo>\models. Must stay INSIDE repo.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\fetch-models.ps1 -Models birefnet-lite,ben2

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File scripts\fetch-models.ps1 -Models birefnet
#>
[CmdletBinding()]
param(
    [string[]]$Models = @("birefnet-lite", "ben2"),
    [string]$ModelDir
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
if (-not $ModelDir) { $ModelDir = Join-Path $RepoRoot "models" }
$Tmp = Join-Path $RepoRoot ".tmp"

# ---- Rule: stay inside this repo -------------------------------------------
$ModelDirFull = [System.IO.Path]::GetFullPath($ModelDir)
$RepoFull     = [System.IO.Path]::GetFullPath($RepoRoot)
if (-not ($ModelDirFull + [IO.Path]::DirectorySeparatorChar).StartsWith($RepoFull + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase) -and $ModelDirFull -ne $RepoFull) {
    throw "ModelDir must be INSIDE this repository. Refusing: $ModelDirFull"
}

New-Item -ItemType Directory -Force -Path $ModelDirFull | Out-Null
New-Item -ItemType Directory -Force -Path $Tmp | Out-Null
$env:TMP = $Tmp; $env:TEMP = $Tmp; $env:TMPDIR = $Tmp

# ---- Model catalog: name -> source + target filename (+ extra saved aliases) -
# All URLs are Hugging Face `resolve/main` (LFS) or rembg GitHub releases.
$Catalog = @{
    # BiRefNet full (ZhengPeng7/BiRefNet; onnx-community/BiRefNet-ONNX; MIT; ~972MB)
    "birefnet" = @{
        Url = "https://huggingface.co/onnx-community/BiRefNet-ONNX/resolve/main/onnx/model.onnx";
        Out = "birefnet.onnx"; Aliases = @(); Notes = "full BiRefNet ONNX ~972MB; ImageNet; sigmoid; registered birefnet"
    }
    # BiRefNet-Lite (ZhengPeng7/BiRefNet_lite; onnx-community/BiRefNet_lite-ONNX; swin; MIT; ~224MB)
    "birefnet-lite" = @{
        Url = "https://huggingface.co/onnx-community/BiRefNet_lite-ONNX/resolve/main/onnx/model.onnx";
        Out = "birefnet-lite.onnx"; Aliases = @(); Notes = "BiRefNet-Lite ONNX ~224MB; ImageNet; sigmoid; registered birefnet-lite"
    }
    # BiRefNet-Lite fp16 (~114MB; CPU fp16 note)
    "birefnet-lite-fp16" = @{
        Url = "https://huggingface.co/onnx-community/BiRefNet_lite-ONNX/resolve/main/onnx/model_fp16.onnx";
        Out = "birefnet-lite-fp16.onnx"; Aliases = @(); Notes = "BiRefNet-Lite fp16 ~114MB; CPU fp16 may need conversion; verify"
    }
    # rembg-published BiRefNet ONNX (danielgatis/rembg v0.0.0; MIT + BiRefNet; verify)
    "birefnet-general" = @{
        Url = "https://github.com/danielgatis/rembg/releases/download/v0.0.0/BiRefNet-general-epoch_244.onnx";
        Out = "birefnet-general.onnx"; Aliases = @(); Notes = "rembg BiRefNet-general-epoch_244.onnx; ImageNet; sigmoid; rembg birefnet-general"
    }
    "birefnet-general-lite" = @{
        Url = "https://github.com/danielgatis/rembg/releases/download/v0.0.0/BiRefNet-general-bb_swin_v1_tiny-epoch_232.onnx";
        Out = "birefnet-general-lite.onnx"; Aliases = @(); Notes = "rembg BiRefNet-general-bb_swin_v1_tiny-epoch_232.onnx; rembg birefnet-general-lite"
    }
    # BEN2 (PramaLLC/BEN2; Background Erase Network 2; MIT; ~223MB; 0/1 no-norm; NOT sigmoid)
    "ben2" = @{
        Url = "https://huggingface.co/PramaLLC/BEN2/resolve/main/BEN2_Base.onnx";
        Out = "BEN2_Base.onnx"; Aliases = @("ben2.onnx"); Notes = "BEN2_Base.onnx ~223MB; /255 0/1 no-norm; min-max; NOT sigmoid; registered ben2"
    }
    # RMBG-2.0 (Bria; BiRefNet; ONNX; rembg-published ungated bria-rmbg-2.0.onnx; NOT rmbg3/bria_rembg3)
    "rmbg2" = @{
        Url = "https://github.com/danielgatis/rembg/releases/download/v0.0.0/bria-rmbg-2.0.onnx";
        Out = "rmbg2.onnx"; Aliases = @(); Notes = "RMBG-2.0 Bria rembg bria-rmbg-2.0.onnx; ImageNet; min-max; NOT rmbg3; registered rmbg2"
    }
    "rmbg2_fp16" = @{
        Url = "https://huggingface.co/briaai/RMBG-2.0/resolve/main/onnx/model_fp16.onnx";
        Out = "rmbg2_fp16.onnx"; Aliases = @(); Notes = "RMBG-2.0 fp16 (elem float32 IO + fp16 weights verify); gated HF may need token; registered rmbg2_fp16"
    }
    "ben2-base" = @{
        Url = "https://huggingface.co/PramaLLC/BEN2/resolve/main/BEN2_Base.onnx";
        Out = "BEN2_Base.onnx"; Aliases = @("ben2.onnx"); Notes = "alias of ben2"
    }
}

# Expand requested list
$requested = @()
foreach ($m in $Models) {
    foreach ($part in ($m -split ',')) {
        $name = $part.Trim()
        if ($name -eq "" ) { continue }
        if ($name -eq "all") { $requested += $Catalog.Keys; continue }
        if ($name -eq "none") { continue }
        if (-not $Catalog.ContainsKey($name)) { throw "Unknown model '$name'. Choices: $($Catalog.Keys -join ', '), all, none" }
        $requested += $name
    }
}
$requested = $requested | Select-Object -Unique

if ($requested.Count -eq 0) { Write-Host "Nothing to fetch."; return }

function Get-Download([string]$Url, [string]$OutFile) {
    Write-Host "Downloading $Url"
    Write-Host "       -> $OutFile"
    & curl.exe -L --fail --retry 5 --retry-all-errors --retry-delay 3 --connect-timeout 30 -C - -o $OutFile $Url
    if ($LASTEXITCODE -ne 0) { throw "curl failed for $Url" }
}

foreach ($name in $requested) {
    $e = $Catalog[$name]
    $out = Join-Path $ModelDirFull $e.Out
    if (Test-Path $out) {
        Write-Host "SKIP (already present): $out"
    } else {
        # download to temp inside repo, then move into models (no partial file in place)
        $tmpFile = Join-Path $Tmp ($e.Out + ".part")
        Get-Download $e.Url $tmpFile
        Move-Item -Force $tmpFile $out
    }
    foreach ($alias in $e.Aliases) {
        $a = Join-Path $ModelDirFull $alias
        if (-not (Test-Path $a)) { Copy-Item -Force $out $a }
    }
    Write-Host ("OK {0}: {1}  ({2})" -f $name, $e.Out, $e.Notes)
}

Write-Host ""
Write-Host "Models in $ModelDirFull"
Write-Host "Set `$env:REMBGCPP_MODEL_DIR = '$ModelDirFull'  OR  use --model-dir '$ModelDirFull'  OR place under <exe-dir>\models"
Write-Host "Use: Rembgcpp -i in.jpg -o out.png --model birefnet | birefnet-lite | ben2   (+ --model-dir)"
