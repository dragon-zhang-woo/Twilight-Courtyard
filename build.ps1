# Configure + build the project, optionally package /release.
# Usage:
#   powershell -ExecutionPolicy Bypass -File build.ps1               # Release build
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Config Debug
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Package      # Release build + copy into release/
param([string]$Config = 'Release', [switch]$Package)
$ErrorActionPreference = 'Stop'
$root   = $PSScriptRoot
$build  = Join-Path $root 'build'
$vsInst = 'D:/vs2022setup/VS_2022_Software,version=17.14.36705.20'

if (-not (Test-Path (Join-Path $build 'CMakeCache.txt'))) {
    cmake -S (Join-Path $root 'code') -B $build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_GENERATOR_INSTANCE=$vsInst"
    if ($LASTEXITCODE) { throw 'configure failed' }
}
cmake --build $build --config $Config --target CGFinalProject -- /m:1 /nr:false /v:minimal
if ($LASTEXITCODE) { throw 'build failed' }

if ($Package) {
    $out = Join-Path $build 'Release'
    $rel = Join-Path $root 'release'
    Remove-Item -Recurse -Force $rel -ErrorAction SilentlyContinue
    New-Item -ItemType Directory $rel | Out-Null
    Copy-Item "$out\CGFinalProject.exe", "$out\*.dll" $rel
    Copy-Item -Recurse "$out\shaders", "$out\resources" $rel
    Write-Host "Packaged into $rel"
}
