param([switch]$SkipPackage)

$ErrorActionPreference = 'Stop'

# Builds the per-user Windows installer (Inno Setup .exe) from the portable
# package. Run from anywhere:
#   powershell -ExecutionPolicy Bypass -File build-installer.ps1
# Use -SkipPackage if the portable folder is already up to date.

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$version = (Get-Content (Join-Path $root 'VERSION') -Raw).Trim()
$dist = Join-Path $root 'dist'
$pkg = Join-Path $dist "AnytoneCPS-Plus-$version-portable"
$iss = Join-Path $root 'installer\AnytoneCPSPlus.iss'
$installer = Join-Path $dist "AnytoneCPSPlus-$version-setup.exe"

if(-not $SkipPackage){
    Write-Host "==> Building portable package $version"
    & (Join-Path $root 'package.ps1')
    if($LASTEXITCODE -ne 0){ exit $LASTEXITCODE }
}
if(-not (Test-Path (Join-Path $pkg 'anytone-cps.exe'))){
    throw "Portable package is missing: $pkg"
}
if(-not (Test-Path $iss)){ throw "Inno Setup script is missing: $iss" }

# Inno Setup is installed per-user by winget on this machine; fall back to the
# standard machine-wide locations so the wrapper works elsewhere too.
$candidates = @(
    (Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 6\ISCC.exe'),
    'C:\Program Files (x86)\Inno Setup 6\ISCC.exe',
    'C:\Program Files\Inno Setup 6\ISCC.exe'
)
$iscc = $candidates | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
if(-not $iscc){ throw 'Inno Setup 6 compiler (ISCC.exe) was not found. Install it with: winget install --id JRSoftware.InnoSetup' }
Write-Host "==> Using $iscc"

Write-Host "==> Compiling installer $installer"
Push-Location (Split-Path -Parent $iss)
try {
    & $iscc "/dMyAppVersion=$version" "/dMySourcePath=`"$pkg`"" "/dMyOutputDir=`"$dist`"" $iss
    if($LASTEXITCODE -ne 0){ throw "ISCC failed with exit code $LASTEXITCODE" }
} finally { Pop-Location }

if(-not (Test-Path $installer)){ throw "Installer was not produced: $installer" }
$size = [math]::Round((Get-Item $installer).Length / 1MB, 1)
Write-Host "DONE: $installer ($size MB)"
