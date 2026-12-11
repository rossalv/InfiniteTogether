<#
  Installs InfiniteTogether into BioShock Infinite. Adds files only; never modifies game files.
  - Copies build\Release\dinput8.dll (+ .pdb) into <GameDir>\Binaries\Win32.
  - If a dinput8.dll already exists there that is not ours (e.g. ReShade/ASI loader), it is
    moved to dinput8_chain.dll (our proxy forwards to it) and backed up as
    dinput8.dll.infinitetogether.bak.
  - Writes InfiniteTogether.install.json so uninstall.ps1 can undo exactly what was done.
#>
param(
  [string]$GameDir = 'C:\Program Files (x86)\Steam\steamapps\common\BioShock Infinite',
  [string]$BuildDir = (Join-Path $PSScriptRoot '..\build\Release')
)
$ErrorActionPreference = 'Stop'

$bin = Join-Path $GameDir 'Binaries\Win32'
$exe = Join-Path $bin 'BioShockInfinite.exe'
if (-not (Test-Path $exe)) { throw "BioShockInfinite.exe not found in $bin" }
$src = Join-Path $BuildDir 'dinput8.dll'
if (-not (Test-Path $src)) { throw "Build output not found: $src (build Release first)" }
if (Get-Process BioShockInfinite -ErrorAction SilentlyContinue) { throw 'Close the game first.' }

$manifestPath = Join-Path $bin 'InfiniteTogether.install.json'
$target = Join-Path $bin 'dinput8.dll'
$manifest = if (Test-Path $manifestPath) { Get-Content $manifestPath -Raw | ConvertFrom-Json } else { $null }

$chained = $false
if ((Test-Path $target) -and -not $manifest) {
  # A foreign dinput8.dll: keep it working by chain-loading, and keep a pristine backup.
  Copy-Item $target "$target.infinitetogether.bak"
  Move-Item $target (Join-Path $bin 'dinput8_chain.dll')
  $chained = $true
  Write-Host 'Existing dinput8.dll moved to dinput8_chain.dll (backup: dinput8.dll.infinitetogether.bak)'
} elseif ($manifest) {
  $chained = [bool]$manifest.chained
}

Copy-Item $src $target -Force
$pdb = Join-Path $BuildDir 'dinput8.pdb'
if (Test-Path $pdb) { Copy-Item $pdb (Join-Path $bin 'dinput8.pdb') -Force }

@{
  installedUtc = (Get-Date).ToUniversalTime().ToString('o')
  chained      = $chained
  files        = @('dinput8.dll', 'dinput8.pdb', 'InfiniteTogether.log',
                   'NameDump.txt', 'ObjectDump.txt', 'ClassDump.txt')
} | ConvertTo-Json | Set-Content $manifestPath -Encoding utf8

Write-Host "Installed to $bin"
Write-Host "Log will be written to $(Join-Path $bin 'InfiniteTogether.log')"
