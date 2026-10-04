$ErrorActionPreference = 'Stop'
$repo = Split-Path $PSScriptRoot -Parent
Push-Location $repo
try {
    python -m unittest discover -s tests -p 'test_*.py'
    if ($LASTEXITCODE) { throw 'Configuration tests failed' }
    cmake -S tests -B build/host -G 'Visual Studio 17 2022' -A x64
    if ($LASTEXITCODE) { throw 'Host configure failed' }
    cmake --build build/host --config Debug
    if ($LASTEXITCODE) { throw 'Host build failed' }
    ctest --test-dir build/host -C Debug --output-on-failure
    if ($LASTEXITCODE) { throw 'Host tests failed' }
} finally { Pop-Location }
