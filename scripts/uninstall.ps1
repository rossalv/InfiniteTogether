<#
  Removes InfiniteTogether and restores <GameDir>\Binaries\Win32 to its pre-install state.
  -KeepSettings keeps InfiniteTogether.ini (your name, the last host address, your options) for
  a later install; -KeepLog keeps the last log.
#>
param(
  [string]$GameDir = '',
  [switch]$KeepLog,
  [switch]$KeepSettings
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

try {
  $GameDir = Find-GameDir $GameDir
  $bin = Join-Path $GameDir 'Binaries\Win32'
  $manifestPath = Join-Path $bin 'InfiniteTogether.install.json'
  $target = Join-Path $bin 'dinput8.dll'
  $chain = Join-Path $bin 'dinput8_chain.dll'
  $bak = Join-Path $bin 'dinput8.dll.infinitetogether.bak'

  $manifest = $null
  if (Test-Path $manifestPath) { try { $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json } catch { } }
  $ours = (Test-Path $target) -and (Test-IsOurDll $target)
  if (-not $manifest -and -not $ours) {
    Write-Host "InfiniteTogether is not installed in $bin. Nothing to do."
    return
  }
  Assert-GameClosed

  # What the install recorded, plus everything this version of the mod can write (an older
  # record does not list the newer files). A dinput8.dll that is not ours is never removed.
  $files = @($script:ModFiles)
  if ($manifest -and $manifest.files) { $files = @($files) + @($manifest.files) | Select-Object -Unique }
  foreach ($f in $files) {
    # The same for the files of a second copy of the game (InfiniteTogether.2.log and so on).
    if ($KeepLog -and $f -match '^InfiniteTogether(\.\d)?\.log$') { continue }
    if ($KeepSettings -and $f -match '^InfiniteTogether(\.\d)?\.ini$') { continue }
    $p = Join-Path $bin $f
    if (-not (Test-Path $p)) { continue }
    if ($f -eq 'dinput8.dll' -and -not $ours) { Write-Host 'Left dinput8.dll alone (it is not InfiniteTogether)'; continue }
    Remove-Item -LiteralPath $p
    Write-Host "Removed $f"
  }

  # Another mod's dinput8.dll that was there before: put it back.
  $chained = if ($manifest) { [bool]$manifest.chained } else { (Test-Path $chain) -or (Test-Path $bak) }
  if ($chained -and -not (Test-Path $target)) {
    if (Test-Path $bak) {
      Move-Item $bak $target
      if (Test-Path $chain) { Remove-Item $chain }
      Write-Host 'Restored the dinput8.dll that was there before'
    } elseif (Test-Path $chain) {
      Move-Item $chain $target
      Write-Host 'Restored the dinput8.dll that was there before (from the chain copy)'
    }
  }

  # The optional firewall rule (firewall.ps1) needs admin to remove; just point at it.
  try {
    if (Get-NetFirewallRule -DisplayName $script:FirewallRuleName -ErrorAction SilentlyContinue) {
      Write-Host 'Note: the firewall rule added by Firewall.cmd is still there. Remove it with:'
      Write-Host "  $(Join-Path $PSScriptRoot 'Firewall.cmd') -Remove"
    }
  } catch { }

  # Display settings that SecondCopy.cmd -Window kept and has not put back yet.
  if ($env:LOCALAPPDATA -and (Test-Path (Join-Path $env:LOCALAPPDATA 'InfiniteTogether\display-settings\saved.json'))) {
    Write-Host 'Note: SecondCopy.cmd still keeps a copy of your display settings. Put them back with:'
    Write-Host "  $(Join-Path $PSScriptRoot 'SecondCopy.cmd') -Restore"
  }

  if (Test-Path $manifestPath) { Remove-Item -LiteralPath $manifestPath }
  Write-Host 'InfiniteTogether is removed. The game folder is as it was before the install.' -ForegroundColor Green
  if ($KeepSettings) { Write-Host '(InfiniteTogether.ini was kept, as asked.)' }
} catch {
  Write-Host ''
  Write-Host "NOT DONE: $($_.Exception.Message)" -ForegroundColor Red
  exit 1
}
