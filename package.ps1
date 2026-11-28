$ErrorActionPreference = 'Stop'

# Builds an optimized Windows release and assembles a self-contained portable
# folder + ZIP. Run from anywhere: powershell -ExecutionPolicy Bypass -File package.ps1
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$version = (Get-Content (Join-Path $root 'VERSION') -Raw).Trim()
$releaseBuild = Join-Path $root 'build-release'
$src = Join-Path $releaseBuild 'desktop'
$dist = Join-Path $root 'dist'
$pkg = Join-Path $dist "AnytoneCPS-Plus-$version-portable"
$zip = Join-Path $dist "AnytoneCPS-Plus-$version-portable.zip"

# The toolchain is installed but not on the default PATH on the build machine.
$env:PATH = 'C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
$cmake = 'C:\Program Files\CMake\bin\cmake.exe'

Write-Host "==> Configuring release build ($version)"
& $cmake -S $root -B $releaseBuild -G Ninja -DCMAKE_BUILD_TYPE=Release -DANYTONE_BUILD_TESTS=OFF
if($LASTEXITCODE -ne 0){ exit $LASTEXITCODE }

Write-Host '==> Building release GUI'
& $cmake --build $releaseBuild
if($LASTEXITCODE -ne 0){ exit $LASTEXITCODE }

if(-not (Test-Path (Join-Path $src 'anytone-cps.exe'))){ throw 'Release executable was not produced.' }

Write-Host "==> Assembling $pkg"
if(Test-Path $pkg){ Remove-Item $pkg -Recurse -Force }
New-Item -ItemType Directory -Path $pkg -Force | Out-Null

# Executable, Qt / MinGW / FFmpeg DLLs and the generated manifest.
Get-ChildItem $src -File | Where-Object { $_.Extension -in '.exe','.dll','.manifest' } |
    Copy-Item -Destination $pkg

# Qt plugins discovered by windeployqt.
$pluginDirs = @('generic','iconengines','imageformats','multimedia','networkinformation',
                'platforms','styles','tls','translations')
foreach($dir in $pluginDirs){
    $full = Join-Path $src $dir
    if(Test-Path $full){ Copy-Item $full (Join-Path $pkg $dir) -Recurse }
}

# Curated documentation (GUI guide keeps its screenshots folder alongside it).
$docDir = Join-Path $pkg 'Documentation'
New-Item -ItemType Directory -Path $docDir -Force | Out-Null
Copy-Item (Join-Path $root 'LICENSE') (Join-Path $pkg 'LICENSE')
Copy-Item (Join-Path $root 'THIRD_PARTY_NOTICES.md') (Join-Path $pkg 'THIRD_PARTY_NOTICES.md')
Copy-Item (Join-Path $root 'PROVENANCE.md') (Join-Path $pkg 'PROVENANCE.md')
Copy-Item (Join-Path $root 'licenses') (Join-Path $pkg 'licenses') -Recurse
foreach($file in @('GUI_GUIDE.md','SETTINGS.md','CATALOG_IMPORT.md','JSON_SCHEMA.md')){
    Copy-Item (Join-Path $root "docs\$file") (Join-Path $docDir $file)
}
Copy-Item (Join-Path $root 'docs\screenshots') (Join-Path $docDir 'screenshots') -Recurse
Copy-Item (Join-Path $root 'CHANGELOG.md') (Join-Path $docDir 'CHANGELOG.md')

New-Item -ItemType Directory -Path $dist -Force | Out-Null
Write-Host '==> Writing launcher'
$launcher = @'
@echo off
cd /d "%~dp0"
start "" "anytone-cps.exe" %*
'@
Set-Content -Path (Join-Path $pkg 'Launch AnyTone CPS Plus.cmd') -Value $launcher -Encoding ASCII

$startHere = @"
# Anytone CPS Plus $version (portable)

Anytone CPS Plus is an extended CPS for the **AT-D878UV II with firmware 4.00**.
Everything needed to run it is in this folder; Qt does not need to be installed.

## Start

Double-click **Launch AnyTone CPS Plus.cmd** (or `anytone-cps.exe`).
Windows 10 or 11, 64-bit is required.

## Before you write to your radio

1. Connect the programming cable and note its COM port in Windows Device Manager.
2. In the app, select that COM port and **Read From Radio**. A timestamped backup (.atd plus
   .sha256) is saved automatically in `%USERPROFILE%\anytone-cps\backups`, before any edits.
   No second radio session is needed.
3. Review **Tool -> Validate codeplug**. Errors block a write.
4. A write requires that successful Read From Radio. The app reuses its backup instead of
   re-reading the radio. Read-back verification is optional (off by default) because the extra
   read can hang some cables; turn it on in the read/write options dialog if you want it.
   If validation fails, stop and investigate; do not ignore the message.

The write path was verified against local fixtures and a read-only radio backup. No developer
radio write was performed while preparing this build, so make your own backup first.

## Where settings go

Preferences are stored in `%USERPROFILE%\anytone-cps\settings.ini` (created on first run).
This folder is per Windows user; the program itself needs no write access to its install folder.

## More information

- `Documentation\GUI_GUIDE.md` - step-by-step guide with screenshots.
- `Documentation\CATALOG_IMPORT.md` - talkgroup / repeater / contact import.
- `Documentation\SETTINGS.md` - remembered options and how to reset them.
- `Documentation\JSON_SCHEMA.md` - lossless interchange format.
- `LICENSE`, `THIRD_PARTY_NOTICES.md`, `PROVENANCE.md`, and `licenses\` - licensing and provenance.
"@
Set-Content -Path (Join-Path $pkg 'START_HERE.md') -Value $startHere -Encoding UTF8

Write-Host "==> Compressing $zip"
if(Test-Path $zip){ Remove-Item $zip -Force }
Compress-Archive -Path (Join-Path $pkg '*') -DestinationPath $zip -CompressionLevel Optimal

$size = [math]::Round((Get-Item $zip).Length / 1MB, 1)
Write-Host "DONE: $zip ($size MB)"
