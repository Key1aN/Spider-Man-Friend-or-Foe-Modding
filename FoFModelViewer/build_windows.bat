@echo off
setlocal
cd /d "%~dp0"
if not exist ".builddeps\PyInstaller" py -3.14 -m pip install --disable-pip-version-check --target .builddeps pyinstaller==6.16.0
set "PYTHONPATH=%CD%\.builddeps"
py -3.14 -m PyInstaller --noconfirm --clean --onedir --name FoFModelViewer --add-data "web;web" launcher.py
if errorlevel 1 pause
