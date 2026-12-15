# Configure + build the project, optionally package /release.
# Usage:
#   powershell -ExecutionPolicy Bypass -File build.ps1               # Release build
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Config Debug
#   powershell -ExecutionPolicy Bypass -File build.ps1 -Package      # Release build + copy into release/
param([string]$Config = 'Release', [switch]$Package)
$ErrorActionPreference = 'Stop'
$root   = $PSScriptRoot
$build  = Join-Path $root 'build'
# Let CMake discover VS 2022 on each checkout. Configure before MSBuild so
# newly added source files participate in the very first incremental build.
cmake -S (Join-Path $root 'code') -B $build -G "Visual Studio 17 2022" -A x64
if ($LASTEXITCODE) { throw 'configure failed' }
cmake --build $build --config $Config --target CGFinalProject -- /m:1 /nr:false /v:minimal
if ($LASTEXITCODE) { throw 'build failed' }

if ($Package) {
    $out = Join-Path $build 'Release'
    $rel = Join-Path $root 'release'
    # Preserve the previous build, including any local settings, outside the package.
    if ($Config -ne 'Release') { throw 'Packaging requires -Config Release' }
    if (Test-Path -LiteralPath $rel) {
        $old = Get-Item -LiteralPath $rel -Force
        $backup = Join-Path $build ("release-before-" + [guid]::NewGuid().ToString('N'))
        if (!$old.PSIsContainer -or $old.FullName -ne $rel -or
            ($old.Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            ((Get-Item -LiteralPath $build).Attributes -band [IO.FileAttributes]::ReparsePoint) -or
            [IO.Path]::GetDirectoryName($backup) -ne $build) { throw 'Unsafe package directory' }
        Move-Item -LiteralPath $old.FullName -Destination $backup
        Write-Host "Previous package saved in $backup"
    }
    New-Item -ItemType Directory $rel | Out-Null
    Copy-Item "$out\CGFinalProject.exe", "$out\assimp-vc143-mt.dll" $rel
    # Copy authoritative clean shaders & resources directly from code/ so stale build leftovers never ship.
    Copy-Item -Recurse (Join-Path $root 'code\shaders') $rel
    Copy-Item -Recurse (Join-Path $root 'code\resources') $rel
    Copy-Item (Join-Path $root 'ASSETS.md') $rel
    Copy-Item (Join-Path $root 'code\external\assimp\LICENSE') (Join-Path $rel 'LICENSE_assimp.txt')
    Write-Host "Packaged into $rel"
}
