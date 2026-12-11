# Builds Assimp 5.4.3 (Debug + Release, shared) and installs it into code/external/assimp.
# Usage: powershell -ExecutionPolicy Bypass -File tools\build_assimp.ps1
$ErrorActionPreference = 'Stop'
$root    = Split-Path -Parent $PSScriptRoot                     # FinalProject
$src     = 'D:\ComputerGraphics\third_party\assimp-5.4.3'
$build   = 'D:\ComputerGraphics\tmp\assimp-build'
$prefix  = Join-Path $root 'code\external\assimp'
$vsInst  = 'D:/vs2022setup/VS_2022_Software,version=17.14.36705.20'

cmake -S $src -B $build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_GENERATOR_INSTANCE=$vsInst" `
    "-DCMAKE_INSTALL_PREFIX=$prefix" `
    -DCMAKE_POLICY_DEFAULT_CMP0141=NEW -DCMAKE_MSVC_DEBUG_INFORMATION_FORMAT=Embedded `
    -DBUILD_SHARED_LIBS=ON -DASSIMP_BUILD_TESTS=OFF -DASSIMP_BUILD_ASSIMP_TOOLS=OFF `
    -DASSIMP_BUILD_SAMPLES=OFF -DASSIMP_NO_EXPORT=ON -DASSIMP_WARNINGS_AS_ERRORS=OFF `
    -DASSIMP_BUILD_ZLIB=ON -DASSIMP_INSTALL_PDB=OFF -DASSIMP_INJECT_DEBUG_POSTFIX=ON
if ($LASTEXITCODE) { throw 'assimp configure failed' }

foreach ($cfg in 'Release', 'Debug') {
    cmake --build $build --config $cfg --target assimp -- /m:1 /nr:false /p:MultiProcessorCompilation=true /v:minimal
    if ($LASTEXITCODE) { throw "assimp $cfg build failed" }
    cmake --install $build --config $cfg
    if ($LASTEXITCODE) { throw "assimp $cfg install failed" }
}
Write-Host "Assimp installed to $prefix"
