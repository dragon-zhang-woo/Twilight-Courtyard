param(
    [string]$OutDir = (Join-Path $PSScriptRoot '..\art_src\downloads')
)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$manifest = @()

function Download-FileIfMissing([string]$Url, [string]$Dest) {
    $parent = Split-Path -Parent $Dest
    if ($parent) { New-Item -ItemType Directory -Force -Path $parent | Out-Null }
    if ((Test-Path $Dest) -and ((Get-Item $Dest).Length -gt 0)) {
        Write-Host "  [skip] $Dest"
        return (Get-Item $Dest).Length
    }
    Write-Host "  [get]  $Url"
    $tmp = "$Dest.part"
    $wc = New-Object System.Net.WebClient
    try {
        $wc.DownloadFile($Url, $tmp)
    } catch {
        Remove-Item -Force -ErrorAction SilentlyContinue $tmp
        throw
    } finally {
        $wc.Dispose()
    }
    Move-Item -Force $tmp $Dest
    return (Get-Item $Dest).Length
}

function Fetch-PolyHavenModel([string]$Id, [string]$Res = '1k') {
    Write-Host "=== Model: $Id ($Res) ==="
    $info = Invoke-RestMethod -Uri "https://api.polyhaven.com/info/$Id" -TimeoutSec 20
    $files = Invoke-RestMethod -Uri "https://api.polyhaven.com/files/$Id" -TimeoutSec 20
    $gltf = $files.gltf.$Res.gltf
    $baseDir = Join-Path $OutDir "models\$Id"
    $totalBytes = 0
    $mainName = Split-Path -Leaf $gltf.url
    $totalBytes += Download-FileIfMissing $gltf.url (Join-Path $baseDir $mainName)
    foreach ($prop in $gltf.include.PSObject.Properties) {
        $rel = $prop.Name -replace '/', '\'
        $totalBytes += Download-FileIfMissing $prop.Value.url (Join-Path $baseDir $rel)
    }
    return [PSCustomObject]@{
        id = $Id; kind = 'model'; name = $info.name
        authors = (($info.authors.PSObject.Properties.Name) -join ', ')
        url = "https://polyhaven.com/a/$Id"
        license = 'CC0 1.0 Universal'
        license_url = 'https://polyhaven.com/license'
        resolution = $Res
        bytes = $totalBytes
        local_dir = "art_src/downloads/models/$Id"
    }
}

function Fetch-PolyHavenTexture([string]$Id, [string]$Res = '2k') {
    Write-Host "=== Texture: $Id ($Res) ==="
    $info = Invoke-RestMethod -Uri "https://api.polyhaven.com/info/$Id" -TimeoutSec 20
    $files = Invoke-RestMethod -Uri "https://api.polyhaven.com/files/$Id" -TimeoutSec 20
    $baseDir = Join-Path $OutDir "textures\$Id"
    $totalBytes = 0
    $wanted = @(
        @{ key = 'Diffuse'; fmts = @('jpg', 'png') },
        @{ key = 'nor_gl';  fmts = @('jpg', 'png') },
        @{ key = 'arm';     fmts = @('jpg', 'png') }
    )
    foreach ($w in $wanted) {
        $mapObj = $files.($w.key)
        if (-not $mapObj) { continue }
        $resObj = $mapObj.$Res
        if (-not $resObj) { continue }
        foreach ($fmt in $w.fmts) {
            if ($resObj.$fmt) {
                $url = $resObj.$fmt.url
                $leaf = Split-Path -Leaf $url
                $totalBytes += Download-FileIfMissing $url (Join-Path $baseDir $leaf)
                break
            }
        }
    }
    return [PSCustomObject]@{
        id = $Id; kind = 'texture'; name = $info.name
        authors = (($info.authors.PSObject.Properties.Name) -join ', ')
        url = "https://polyhaven.com/a/$Id"
        license = 'CC0 1.0 Universal'
        license_url = 'https://polyhaven.com/license'
        resolution = $Res
        bytes = $totalBytes
        local_dir = "art_src/downloads/textures/$Id"
    }
}

function Fetch-PolyHavenHdri([string]$Id, [string]$Res = '2k') {
    Write-Host "=== HDRI: $Id ($Res) ==="
    $info = Invoke-RestMethod -Uri "https://api.polyhaven.com/info/$Id" -TimeoutSec 20
    $files = Invoke-RestMethod -Uri "https://api.polyhaven.com/files/$Id" -TimeoutSec 20
    $hdrObj = $files.hdri.$Res.hdr
    $baseDir = Join-Path $OutDir "hdri"
    $leaf = Split-Path -Leaf $hdrObj.url
    $bytes = Download-FileIfMissing $hdrObj.url (Join-Path $baseDir $leaf)
    return [PSCustomObject]@{
        id = $Id; kind = 'hdri'; name = $info.name
        authors = (($info.authors.PSObject.Properties.Name) -join ', ')
        url = "https://polyhaven.com/a/$Id"
        license = 'CC0 1.0 Universal'
        license_url = 'https://polyhaven.com/license'
        resolution = $Res
        bytes = $bytes
        local_dir = "art_src/downloads/hdri/$leaf"
    }
}

$manifest += Fetch-PolyHavenModel 'Lantern_01' '1k'
$manifest += Fetch-PolyHavenModel 'planter_pot_clay' '1k'
$manifest += Fetch-PolyHavenModel 'fern_02' '1k'

$manifest += Fetch-PolyHavenTexture 'cobblestone_floor_001' '2k'
$manifest += Fetch-PolyHavenTexture 'medieval_blocks_03' '2k'
$manifest += Fetch-PolyHavenTexture 'stone_wall' '2k'
$manifest += Fetch-PolyHavenTexture 'castle_wall_slates' '2k'

$manifest += Fetch-PolyHavenHdri 'satara_night_no_lamps' '2k'
$manifest += Fetch-PolyHavenHdri 'kloppenheim_02' '2k'

$manifestPath = Join-Path $OutDir 'manifest.json'
$manifest | ConvertTo-Json -Depth 4 | Set-Content -Path $manifestPath -Encoding UTF8
Write-Host "`nDone. Manifest written to $manifestPath"
$manifest | Format-Table id, kind, resolution, @{n='MB';e={[math]::Round($_.bytes/1MB,2)}}, authors -AutoSize
