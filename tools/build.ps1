param([ValidateSet('Debug','Release')][string]$Configuration = 'Debug')
$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
$bundles = Join-Path $env:LOCALAPPDATA 'stm32cube/bundles'
if (-not (Get-Command arm-none-eabi-gcc -ErrorAction SilentlyContinue)) {
    $compiler = Get-ChildItem "$bundles/gnu-tools-for-stm32/*/bin/arm-none-eabi-gcc.exe" | Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $compiler) { throw 'Install Arm GNU Toolchain and add its bin directory to PATH.' }
    $env:PATH = "$($compiler.DirectoryName);$env:PATH"
}
if (-not (Get-Command ninja -ErrorAction SilentlyContinue)) {
    $ninja = Get-ChildItem "$bundles/ninja/*/bin/ninja.exe" | Sort-Object FullName -Descending | Select-Object -First 1
    if (-not $ninja) { throw 'Install Ninja and add it to PATH.' }
    $env:PATH = "$($ninja.DirectoryName);$env:PATH"
}
Push-Location $repo
try {
    cmake --preset $Configuration
    if ($LASTEXITCODE) { throw 'CMake configure failed' }
    cmake --build --preset $Configuration --parallel
    if ($LASTEXITCODE) { throw 'Firmware build failed' }
    python tools/check_firmware.py "build/$Configuration"
    if ($LASTEXITCODE) { throw 'Firmware image validation failed' }
} finally { Pop-Location }
