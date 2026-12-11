<#
  OPTIONAL, host only. Use it if the other player cannot connect although the host shows
  "Hosting" and the address and port are right (README.txt, TROUBLESHOOTING).
  - Adds ONE inbound rule: UDP <Port> (7777) for BioShockInfinite.exe, on all network profiles.
  - Windows' own "Block" rules for the game (created when someone answered the firewall prompt
    with Cancel, or ticked only Private while Tailscale counts as Public) override any Allow
    rule. They are DISABLED (not deleted); their names are kept in our rule's description.
  - -Remove deletes our rule and re-enables exactly those Block rules.
  Asks for administrator rights itself (one UAC prompt). Firewall.cmd runs it by double-click.
#>
param(
  [string]$GameDir = '',
  [int]$Port = 7777,
  [switch]$Remove,
  [switch]$PauseAtEnd  # internal: keep the elevated window open so its output can be read
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$RuleName = 'InfiniteTogether (BioShock Infinite co-op)'
$Tag = 'Disabled block rules: '

$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()
         ).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $admin) {
  # Re-launch elevated, with the same arguments and the execution policy bypassed for that run.
  $a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', "`"$PSCommandPath`"", '-PauseAtEnd')
  if ($GameDir) { $a += @('-GameDir', "`"$($GameDir.TrimEnd('\'))`"") }
  if ($PSBoundParameters.ContainsKey('Port')) { $a += @('-Port', $Port) }
  if ($Remove) { $a += '-Remove' }
  try { Start-Process powershell -Verb RunAs -ArgumentList $a -Wait }
  catch { throw 'Administrator rights are needed (the UAC prompt was declined).' }
  return
}

# Inbound Block rules that apply to the game exe (any Steam library: match the file name).
function Get-GameBlockRules {
  Get-NetFirewallApplicationFilter -PolicyStore PersistentStore |
    Where-Object { $_.Program -and
      ((Split-Path ([Environment]::ExpandEnvironmentVariables($_.Program)) -Leaf) -ieq 'BioShockInfinite.exe') } |
    Get-NetFirewallRule |
    Where-Object { $_.Direction -eq 'Inbound' -and $_.Action -eq 'Block' -and $_.Enabled -eq 'True' }
}

try {
  $ours = Get-NetFirewallRule -DisplayName $RuleName -ErrorAction SilentlyContinue
  $wasDisabled = @()
  foreach ($r in $ours) {
    if ($r.Description -and $r.Description.StartsWith($Tag)) {
      $wasDisabled += $r.Description.Substring($Tag.Length).Split('|') | Where-Object { $_ }
    }
  }

  if ($Remove) {
    foreach ($n in $wasDisabled) {
      $r = Get-NetFirewallRule -Name $n -ErrorAction SilentlyContinue
      if ($r) { Enable-NetFirewallRule -Name $n; Write-Host "Re-enabled Windows rule '$($r.DisplayName)'" }
    }
    $ours | Remove-NetFirewallRule
    Write-Host "Removed firewall rule '$RuleName' (if it existed)."
    return
  }

  $exe = Join-Path (Find-GameDir $GameDir) 'Binaries\Win32\BioShockInfinite.exe'
  $blocks = @(Get-GameBlockRules)
  foreach ($b in $blocks) {
    Disable-NetFirewallRule -Name $b.Name
    Write-Host "Disabled Windows block rule '$($b.DisplayName)' (profiles: $($b.Profile))" -ForegroundColor Yellow
  }
  $all = @($wasDisabled) + @($blocks | ForEach-Object Name) | Select-Object -Unique
  $ours | Remove-NetFirewallRule
  New-NetFirewallRule -DisplayName $RuleName -Direction Inbound -Action Allow -Protocol UDP `
    -LocalPort $Port -Program $exe -Profile Any -Description ($Tag + ($all -join '|')) | Out-Null
  Write-Host "Added firewall rule '$RuleName': inbound UDP $Port for $exe (all profiles)." -ForegroundColor Green
  Write-Host 'Undo with: Firewall.cmd -Remove'
} finally {
  if ($PauseAtEnd) { Read-Host 'Press Enter to close' | Out-Null }
}
