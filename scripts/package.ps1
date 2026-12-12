<#
  Builds Release and makes dist\InfiniteTogether-<version>.zip for the other player's PC:
  the DLL + PDB, the install / uninstall / firewall scripts, double-click .cmd wrappers and
  README.txt. Prints the SHA-256 of the DLL and the zip so both PCs can be compared.
#>
param([string]$CMake = 'C:\Program Files\CMake\bin\cmake.exe')
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')

& $CMake --build (Join-Path $root 'build') --config Release
if ($LASTEXITCODE -ne 0) { throw 'Build failed' }

$ver = [regex]::Match((Get-Content (Join-Path $root 'src\core\version.h') -Raw),
                      'kModVersion = "([0-9.]+)').Groups[1].Value
if (-not $ver) { throw 'kModVersion not found in version.h' }

$dist = Join-Path $root 'dist'
$stage = Join-Path $dist "InfiniteTogether-$ver"
$zip = "$stage.zip"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $zip) { Remove-Item $zip -Force }
New-Item -ItemType Directory -Force $stage | Out-Null

$rel = Join-Path $root 'build\Release'
Copy-Item (Join-Path $rel 'dinput8.dll'), (Join-Path $rel 'dinput8.pdb') $stage
foreach ($f in 'common.ps1', 'install.ps1', 'uninstall.ps1', 'firewall.ps1', 'Install.cmd', 'Uninstall.cmd', 'Firewall.cmd') {
  Copy-Item (Join-Path $PSScriptRoot $f) $stage
}
Copy-Item (Join-Path $root 'docs\two_pc_test.md') (Join-Path $stage 'TWO-PC-TEST.md')
(Get-Content (Join-Path $PSScriptRoot 'README-package.txt') -Raw).Replace('{VERSION}', $ver) |
  Set-Content (Join-Path $stage 'README.txt') -Encoding utf8

Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
$dllHash = (Get-FileHash (Join-Path $stage 'dinput8.dll') -Algorithm SHA256).Hash
$zipHash = (Get-FileHash $zip -Algorithm SHA256).Hash
Write-Host "Package: $zip"
Write-Host "  dinput8.dll SHA-256: $dllHash"
Write-Host "  zip         SHA-256: $zipHash"
