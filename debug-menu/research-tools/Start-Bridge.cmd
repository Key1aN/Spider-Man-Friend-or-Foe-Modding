@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0FofLiveDebug.ps1" -Mode launch
endlocal
