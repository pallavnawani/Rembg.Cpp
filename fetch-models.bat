@echo off
rem Convenience wrapper: run scripts\fetch-models.ps1 WITHOUT changing system
rem PowerShell execution policy. We use per-process `-ExecutionPolicy Bypass`
rem (applies only to this powershell invocation; nothing system-wide).
rem
rem Rule honored: nothing is downloaded / added / deleted outside this folder.
rem
rem Usage:  fetch-models.bat -Models birefnet,birefnet-lite,ben2
rem         fetch-models.bat                 (default: birefnet-lite + ben2)
setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\fetch-models.ps1" %*
