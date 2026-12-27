@echo off
setlocal
cd /d "%~dp0"
py -3.14 -m fof_viewer.app %*
if errorlevel 1 pause
