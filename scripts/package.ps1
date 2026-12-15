<#
  Builds Release and makes dist\InfiniteTogether-<version>.zip for the other player's PC:
  the DLL + PDB, the install / uninstall / firewall scripts, double-click .cmd wrappers,
  README.txt and InfiniteTogether.build.json (the version, the DLL's hash and the game build the
  mod was checked on: Install.cmd and Check.cmd compare with it), LICENSE.txt and
  THIRD-PARTY-NOTICES.txt (the licenses of MinHook, Dear ImGui and ENet, which are built into
  the DLL: their licenses ask for their notices in every copy). Prints the SHA-256 of the DLL
  and the zip so both PCs can be compared. The same zip is what a GitHub release would carry.
  -NoBuild packages the build\Release that is there (after a build made by hand).
#>
param(
  [string]$CMake = 'C:\Program Files\CMake\bin\cmake.exe',
  [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
$root = Resolve-Path (Join-Path $PSScriptRoot '..')

if (-not $NoBuild) {
  & $CMake --build (Join-Path $root 'build') --config Release
  if ($LASTEXITCODE -ne 0) { throw 'Build failed' }
}

$versionH = Get-Content (Join-Path $root 'src\core\version.h') -Raw
$ver = [regex]::Match($versionH, 'kModVersion\s*=\s*"([0-9.]+)').Groups[1].Value
if (-not $ver) { throw 'kModVersion not found in version.h' }
$exeHash = [regex]::Match($versionH, 'kExpectedExeSha256\s*=\s*"([0-9A-Fa-f]{64})"').Groups[1].Value
if (-not $exeHash) { throw 'kExpectedExeSha256 not found in version.h' }

$dist = Join-Path $root 'dist'
$stage = Join-Path $dist "InfiniteTogether-$ver"
$zip = "$stage.zip"
if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
if (Test-Path $zip) { Remove-Item $zip -Force }
New-Item -ItemType Directory -Force $stage | Out-Null

$rel = Join-Path $root 'build\Release'
Copy-Item (Join-Path $rel 'dinput8.dll'), (Join-Path $rel 'dinput8.pdb') $stage
foreach ($f in 'common.ps1', 'install.ps1', 'uninstall.ps1', 'firewall.ps1', 'second_copy.ps1', 'Install.cmd',
               'Uninstall.cmd', 'Firewall.cmd', 'Check.cmd', 'SecondCopy.cmd') {
  Copy-Item (Join-Path $PSScriptRoot $f) $stage
}
Copy-Item (Join-Path $root 'docs\two_pc_test.md') (Join-Path $stage 'TWO-PC-TEST.md')
Copy-Item (Join-Path $root 'LICENSE') (Join-Path $stage 'LICENSE.txt')
# The libraries built into the DLL (CMake FetchContent puts them in build\_deps\<name>-src).
$notices = @(
  'InfiniteTogether includes code from these libraries, under their own licenses:',
  '')
foreach ($dep in @(@('minhook', 'MinHook (https://github.com/TsudaKageyu/minhook)'),
                   @('imgui', 'Dear ImGui (https://github.com/ocornut/imgui)'),
                   @('enet', 'ENet (https://github.com/lsalzman/enet)'))) {
  $src = Join-Path $root ('build\_deps\' + $dep[0] + '-src')
  $lic = Get-ChildItem -Path $src -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -match '^(LICENSE|COPYING)' } | Select-Object -First 1
  if (-not $lic) { throw "The license of $($dep[1]) was not found in $src (configure and build with CMake first)" }
  $notices += ('=' * 78)
  $notices += $dep[1]
  $notices += ('=' * 78)
  $notices += (Get-Content $lic.FullName)
  $notices += ''
}
$notices | Set-Content (Join-Path $stage 'THIRD-PARTY-NOTICES.txt') -Encoding utf8
(Get-Content (Join-Path $PSScriptRoot 'README-package.txt') -Raw).Replace('{VERSION}', $ver) |
  Set-Content (Join-Path $stage 'README.txt') -Encoding utf8

$dllHash = (Get-FileHash (Join-Path $stage 'dinput8.dll') -Algorithm SHA256).Hash
@{ version = $ver; dllSha256 = $dllHash; exeSha256 = $exeHash.ToUpper() } | ConvertTo-Json |
  Set-Content (Join-Path $stage 'InfiniteTogether.build.json') -Encoding utf8

Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
$zipHash = (Get-FileHash $zip -Algorithm SHA256).Hash
Write-Host "Package: $zip"
Write-Host "  dinput8.dll SHA-256: $dllHash"
Write-Host "  zip         SHA-256: $zipHash"
