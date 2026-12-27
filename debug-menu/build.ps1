[CmdletBinding()]
param(
    [string]$Compiler
)

$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$LocalCompiler = Join-Path $Root 'tools\toolchains\w64devkit\bin\i686-w64-mingw32-g++.exe'
if (-not $Compiler -and $env:FOF_CXX) { $Compiler = $env:FOF_CXX }
if (-not $Compiler -and (Test-Path -LiteralPath $LocalCompiler)) { $Compiler = $LocalCompiler }
if (-not $Compiler) {
    $OnPath = Get-Command 'i686-w64-mingw32-g++.exe' -ErrorAction SilentlyContinue
    if ($OnPath) { $Compiler = $OnPath.Source }
}
$Output = Join-Path $PSScriptRoot 'build\d3d9.dll'
$MinHook = Join-Path $PSScriptRoot 'vendor\minhook-1.3.4'
$ImGui = Join-Path $PSScriptRoot 'vendor\imgui-1.92.9b'
if (-not $Compiler -or -not (Test-Path -LiteralPath $Compiler)) {
    throw '32-bit MinGW-w64 compiler not found. Set FOF_CXX, pass -Compiler, or place w64devkit under tools\toolchains\w64devkit.'
}
if (-not (Test-Path -LiteralPath (Join-Path $ImGui 'imgui.cpp'))) { throw "Dear ImGui not found: $ImGui" }
[IO.Directory]::CreateDirectory((Split-Path $Output)) | Out-Null

$CompilerArgs = @(
    '-std=c++17', '-O2', '-s', '-shared', '-static-libgcc', '-static-libstdc++',
    '-Wl,--kill-at', '-o', $Output,
    ('-I' + (Join-Path $MinHook 'include')),
    ('-I' + (Join-Path $MinHook 'src')),
    ('-I' + $ImGui),
    (Join-Path $PSScriptRoot 'runtime_menu.cpp'),
    (Join-Path $PSScriptRoot 'imgui_runtime.cpp'),
    (Join-Path $PSScriptRoot 'event_probe.cpp'),
    (Join-Path $ImGui 'imgui.cpp'),
    (Join-Path $ImGui 'imgui_draw.cpp'),
    (Join-Path $ImGui 'imgui_tables.cpp'),
    (Join-Path $ImGui 'imgui_widgets.cpp'),
    (Join-Path $ImGui 'backends\imgui_impl_win32.cpp'),
    (Join-Path $ImGui 'backends\imgui_impl_dx9.cpp'),
    (Join-Path $PSScriptRoot 'd3d9.def'),
    (Join-Path $MinHook 'src\buffer.c'),
    (Join-Path $MinHook 'src\hook.c'),
    (Join-Path $MinHook 'src\trampoline.c'),
    (Join-Path $MinHook 'src\hde\hde32.c'),
    '-ld3d9', '-ldwmapi', '-lgdi32', '-luser32', '-ladvapi32', '-lwinmm', '-lhid', '-lsetupapi'
)
& $Compiler @CompilerArgs
if ($LASTEXITCODE -ne 0) { throw "Compiler failed with exit code $LASTEXITCODE" }

$hash = (Get-FileHash -LiteralPath $Output -Algorithm SHA256).Hash
Write-Host "Built: $Output"
Write-Host "SHA-256: $hash"

$SelfTest = Join-Path $PSScriptRoot 'build\event_probe_selftest.exe'
& $Compiler '-std=c++17' '-O2' '-static-libgcc' '-static-libstdc++' '-o' $SelfTest `
    (Join-Path $PSScriptRoot 'event_probe_selftest.cpp') `
    (Join-Path $PSScriptRoot 'event_probe.cpp') '-luser32' '-ladvapi32'
if ($LASTEXITCODE -ne 0) { throw "Event Probe self-test compiler failed with exit code $LASTEXITCODE" }
Write-Host "Built: $SelfTest"
& $SelfTest
if ($LASTEXITCODE -ne 0) { throw "Event Probe self-test failed with exit code $LASTEXITCODE" }
