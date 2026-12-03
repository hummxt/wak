param(
    [string]$Version = "0.1.0"
)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$buildScript = Join-Path $PSScriptRoot "build.ps1"
$releaseDir = Join-Path $root "build\Release"
$stageName = "Wakbg-v$Version-win64"
$distRoot = Join-Path $root "dist"
$stage = Join-Path $distRoot $stageName
$zipPath = Join-Path $distRoot "$stageName.zip"

Write-Host "Building Release..."
& $buildScript
if ($LASTEXITCODE -ne 0) {
    throw "Build failed"
}

$exe = Join-Path $releaseDir "Wakbg.exe"
if (-not (Test-Path $exe)) {
    throw "Missing $exe"
}

Write-Host "Staging $stageName ..."
if (Test-Path $distRoot) {
    Remove-Item $distRoot -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $stage | Out-Null

Copy-Item $exe (Join-Path $stage "Wakbg.exe")
Copy-Item (Join-Path $releaseDir "shaders") (Join-Path $stage "shaders") -Recurse
Copy-Item (Join-Path $releaseDir "library") (Join-Path $stage "library") -Recurse
Copy-Item (Join-Path $releaseDir "config") (Join-Path $stage "config") -Recurse

$assetsSrc = Join-Path $releaseDir "assets"
$assetsDst = Join-Path $stage "assets"
New-Item -ItemType Directory -Force -Path $assetsDst | Out-Null
if (Test-Path $assetsSrc) {
    Get-ChildItem $assetsSrc | Where-Object {
        $_.Name -notmatch '^wakbg-.*demo.*\.gif$' -and $_.Name -notmatch '\.log$'
    } | ForEach-Object {
        Copy-Item $_.FullName (Join-Path $assetsDst $_.Name) -Recurse -Force
    }
}

Copy-Item (Join-Path $root "README.md") (Join-Path $stage "README.md") -ErrorAction SilentlyContinue

$runCmd = @"
@echo off
cd /d "%~dp0"
start "" "Wakbg.exe"
"@
Set-Content -Path (Join-Path $stage "Run Wakbg.cmd") -Value $runCmd -Encoding ASCII

$notes = @"
Wakbg v$Version (Windows x64)

Requirements
- Windows 10 or 11 (64-bit)
- DirectX 11 GPU
- Microsoft Visual C++ Redistributable (x64)
  https://aka.ms/vs/17/release/vc_redist.x64.exe

How to run
1. Unzip this folder anywhere
2. Double-click Wakbg.exe (or "Run Wakbg.cmd")
3. Pick a wallpaper -> Apply to Desktop
4. Close the window — wallpaper keeps running

Keep these folders next to Wakbg.exe:
  shaders\  library\  config\  assets\

Optional
- Start with Windows: enable in Settings (restores after reboot)
"@
Set-Content -Path (Join-Path $stage "README-RELEASE.txt") -Value $notes -Encoding UTF8

if (Test-Path $zipPath) {
    Remove-Item $zipPath -Force
}

Write-Host "Zipping..."
Compress-Archive -Path $stage -DestinationPath $zipPath -Force

$exeSize = (Get-Item (Join-Path $stage "Wakbg.exe")).Length
$zipSize = (Get-Item $zipPath).Length
Write-Host ""
Write-Host "Release package ready:"
Write-Host "  Folder: $stage"
Write-Host "  Zip:    $zipPath"
Write-Host "  EXE:    $([math]::Round($exeSize/1KB, 1)) KB"
Write-Host "  ZIP:    $([math]::Round($zipSize/1MB, 2)) MB"
