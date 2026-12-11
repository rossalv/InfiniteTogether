<#
  Removes InfiniteTogether and restores <GameDir>\Binaries\Win32 to its pre-install state.
#>
param(
  [string]$GameDir = '',
  [switch]$KeepLog
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$GameDir = Find-GameDir $GameDir

$bin = Join-Path $GameDir 'Binaries\Win32'
$manifestPath = Join-Path $bin 'InfiniteTogether.install.json'
if (-not (Test-Path $manifestPath)) { throw "Not installed (no $manifestPath)" }
Assert-GameClosed
$manifest = Get-Content $manifestPath -Raw | ConvertFrom-Json

foreach ($f in $manifest.files) {
  if ($KeepLog -and $f -eq 'InfiniteTogether.log') { continue }
  $p = Join-Path $bin $f
  if (Test-Path $p) { Remove-Item $p; Write-Host "Removed $f" }
}

if ($manifest.chained) {
  $chain = Join-Path $bin 'dinput8_chain.dll'
  $bak = Join-Path $bin 'dinput8.dll.infinitetogether.bak'
  if (Test-Path $bak) {
    Move-Item $bak (Join-Path $bin 'dinput8.dll')
    if (Test-Path $chain) { Remove-Item $chain }
    Write-Host 'Restored original dinput8.dll'
  } elseif (Test-Path $chain) {
    Move-Item $chain (Join-Path $bin 'dinput8.dll')
    Write-Host 'Restored original dinput8.dll (from chain copy)'
  }
}

# The optional firewall rule (firewall.ps1) needs admin to remove; just point at it.
if (Get-NetFirewallRule -DisplayName 'InfiniteTogether (BioShock Infinite co-op)' -ErrorAction SilentlyContinue) {
  Write-Host "Note: the firewall rule added by Firewall.cmd is still there. Remove it with:"
  Write-Host "  $(Join-Path $PSScriptRoot 'Firewall.cmd') -Remove"
}

Remove-Item $manifestPath
Write-Host 'InfiniteTogether uninstalled.'
