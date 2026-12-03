@echo off
rem ===========================================================================
rem Rembgcpp - Windows (MSVC) build script
rem
rem Builds dist\Rembgcpp-windows-x64\Rembgcpp.exe with runtime DLLs.
rem
rem Requirements:
rem   * Visual Studio 2022 (or Build Tools) with "Desktop development with C++"
rem     (MSVC v143 + Windows 10/11 SDK).
rem   * Windows x64 dependencies staged in third_party\ (see scripts\fetch-windows-deps.ps1):
rem       third_party\opencv\build\x64\vc16\...            (OpenCV 4.10.0; vc17 ok)
rem       third_party\onnxruntime\build\native\include\... (ONNX Runtime 1.19.2)
rem       third_party\onnxruntime\runtimes\win-x64\native\onnxruntime.lib
rem
rem NOTHING is downloaded or written outside this repository. All temp output
rem (TMP/TEMP) and object/binary output stay inside the repository.
rem
rem Usage: build-windows.bat [VSINSTALL] [BUILD_DIR]
rem   VSINSTALL  path to Visual Studio install (default: auto-detect)
rem   BUILD_DIR  intermediate build dir (default: build\windows-x64)
rem ===========================================================================
setlocal enableextensions

set "REPO=%~dp0"
if "%REPO:~-1%"=="\" set "REPO=%REPO:~0,-1%"

rem --- Keep ALL temp output inside the repository --------------------------
set "TMP=%REPO%\.tmp"
set "TEMP=%REPO%\.tmp"
set "TMPDIR=%REPO%\.tmp"
if not exist "%TMP%" mkdir "%TMP%"
set "VSCMD_SKIP_SENDTELEMETRY=1"

rem --- Locate VsDevCmd.bat -------------------------------------------------
set "VSINSTALL=%~1"
if "%VSINSTALL%"=="" (
    for /d %%v in ("%ProgramFiles%\Microsoft Visual Studio\2022\*") do (
        if exist "%%v\Common7\Tools\VsDevCmd.bat" set "VSINSTALL=%%v"
    )
)
if "%VSINSTALL%"=="" (
    for /d %%v in ("%ProgramFiles(x86)%\Microsoft Visual Studio\2022\*") do (
        if exist "%%v\Common7\Tools\VsDevCmd.bat" set "VSINSTALL=%%v"
    )
)
if "%VSINSTALL%"=="" (
    echo ERROR: Could not find VsDevCmd.bat. Pass your Visual Studio path as arg 1.
    echo        e.g. build-windows.bat "C:\Program Files\Microsoft Visual Studio\2022\Community"
    exit /b 1
)

set "VSDEVCMD=%VSINSTALL%\Common7\Tools\VsDevCmd.bat"
if not exist "%VSDEVCMD%" (
    echo ERROR: VsDevCmd.bat not found at "%VSDEVCMD%"
    exit /b 1
)

rem --- Build directories (all inside the repository) -----------------------
set "BUILD_DIR=%~2"
if "%BUILD_DIR%"=="" set "BUILD_DIR=%REPO%\build\windows-x64"
set "DIST=%REPO%\dist\Rembgcpp-windows-x64"
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
if not exist "%DIST%" mkdir "%DIST%"

rem --- Dependencies --------------------------------------------------------
set "OPENCV=%REPO%\third_party\opencv"
set "ORT=%REPO%\third_party\onnxruntime"

rem OpenCV prebuilt root may be vc16 or vc17 (x64)
set "OPENCV_VC="
if exist "%OPENCV%\build\x64\vc17\lib" set "OPENCV_VC=vc17"
if exist "%OPENCV%\build\x64\vc16\lib" set "OPENCV_VC=vc16"
if exist "%OPENCV%\build\vc16\lib"     set "OPENCV_VC=vc16"
if "%OPENCV_VC%"=="" (
    echo ERROR: OpenCV prebuilt not found under "%OPENCV%\build". Run scripts\fetch-windows-deps.ps1 first.
    exit /b 1
)

set "OPENCV_LIBDIR=%OPENCV%\build\x64\%OPENCV_VC%\lib"
if not exist "%OPENCV_LIBDIR%\opencv_world4100.lib" (
    rem fall back to build\<vc>\lib layout
    set "OPENCV_LIBDIR=%OPENCV%\build\%OPENCV_VC%\lib"
)

set "OPENCV_BINDIR=%OPENCV%\build\x64\%OPENCV_VC%\bin"
if not exist "%OPENCV_BINDIR%\opencv_world4100.dll" set "OPENCV_BINDIR=%OPENCV%\build\%OPENCV_VC%\bin"

rem OpenCV world lib name (release, NOT the *d debug variant). OpenCV 4.10.0 => opencv_world4100
set "OPENCV_WORLD=opencv_world4100"
if not exist "%OPENCV_LIBDIR%\opencv_world4100.lib" (
    for %%l in ("%OPENCV_LIBDIR%\opencv_world*.lib") do (
        echo %%~nl | findstr /i /e "d" >nul || set "OPENCV_WORLD=%%~nl"
    )
)

set "ORT_INCLUDE=%ORT%\build\native\include"
if not exist "%ORT_INCLUDE%\onnxruntime_cxx_api.h" set "ORT_INCLUDE=%ORT%\include"
set "ORT_LIBDIR=%ORT%\runtimes\win-x64\native"
if not exist "%ORT_LIBDIR%\onnxruntime.lib" set "ORT_LIBDIR=%ORT%\lib"

rem --- Compile -------------------------------------------------------------
call "%VSDEVCMD%" -arch=x64 -host_arch=x64 -no_logo
if errorlevel 1 ( echo ERROR: VsDevCmd failed & exit /b 1 )

cl /nologo /std:c++17 /O2 /EHsc /W3 /DWITH_ML /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /D_WIN32_WINNT=0x0A00 /utf-8 ^
   /I"%OPENCV%\build\include" ^
   /I"%ORT_INCLUDE%" ^
   "%REPO%\src\rembg.cpp" ^
   /Fe:"%BUILD_DIR%\Rembgcpp.exe" ^
   /Fo:"%BUILD_DIR%\Rembgcpp.obj" ^
   /link /LIBPATH:"%OPENCV_LIBDIR%" /LIBPATH:"%ORT_LIBDIR%" %OPENCV_WORLD%.lib onnxruntime.lib
if errorlevel 1 ( echo ERROR: compile/link failed & exit /b 1 )

rem --- Stage dist ----------------------------------------------------------
copy /Y "%BUILD_DIR%\Rembgcpp.exe" "%DIST%\Rembgcpp.exe" >nul

rem OpenCV (release world dll; skip *d debug variants)
if exist "%OPENCV_BINDIR%\opencv_world4100.dll" copy /Y "%OPENCV_BINDIR%\opencv_world4100.dll" "%DIST%\" >nul
for %%d in ("%OPENCV_BINDIR%\opencv_world*.dll") do (
    echo %%~nd|findstr /i /e "d" >nul|| copy /Y "%%d" "%DIST%\" >nul
)
if exist "%OPENCV_BINDIR%\opencv_videoio_ffmpeg4100_64.dll" copy /Y "%OPENCV_BINDIR%\opencv_videoio_ffmpeg4100_64.dll" "%DIST%\" >nul

rem ONNX Runtime
if exist "%ORT_LIBDIR%\onnxruntime.dll" copy /Y "%ORT_LIBDIR%\onnxruntime.dll" "%DIST%\" >nul
if exist "%ORT_LIBDIR%\onnxruntime_providers_shared.dll" copy /Y "%ORT_LIBDIR%\onnxruntime_providers_shared.dll" "%DIST%\" >nul
if exist "%ORT_LIBDIR%\onnxruntime_providers_cpu.dll" copy /Y "%ORT_LIBDIR%\onnxruntime_providers_cpu.dll" "%DIST%\" >nul
if exist "%ORT_LIBDIR%\onnxruntime_providers_cuda.dll" copy /Y "%ORT_LIBDIR%\onnxruntime_providers_cuda.dll" "%DIST%\" >nul
if exist "%ORT_LIBDIR%\DirectML.dll" copy /Y "%ORT_LIBDIR%\DirectML.dll" "%DIST%\" >nul

rem MSVC runtime (app-local; target machine otherwise needs VC++ 2015-2022 Redist)
for /d %%m in ("%VSINSTALL%\VC\Tools\MSVC\*") do (
    for %%d in (vcruntime140.dll vcruntime140_1.dll msvcp140.dll msvcp140_1.dll msvcp140_2.dll) do (
        if exist "%%m\bin\Hostx64\x64\%%d" copy /Y "%%m\bin\Hostx64\x64\%%d" "%DIST%\" >nul
    )
)

rem Models folder for ONNX models (e.g. rmbg2.onnx)
if not exist "%DIST%\models" mkdir "%DIST%\models"

rem License + docs
if exist "%REPO%\LICENSE" copy /Y "%REPO%\LICENSE" "%DIST%\LICENSE" >nul
if exist "%REPO%\README.md" copy /Y "%REPO%\README.md" "%DIST%\README.md" >nul
if exist "%REPO%\README-WINDOWS.md" copy /Y "%REPO%\README-WINDOWS.md" "%DIST%\README-WINDOWS.md" >nul

echo.
echo Built: %DIST%\Rembgcpp.exe
echo Runtime DLLs staged alongside it. Put ONNX models in %DIST%\models\
echo (e.g. rmbg2.onnx) or pass --model ^<path^>.
exit /b 0
