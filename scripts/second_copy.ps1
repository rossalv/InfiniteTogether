<#
  Starts one more copy of BioShock Infinite on this PC, so that one person can try the co-op
  mod alone: one copy hosts, the other joins 127.0.0.1.

  The game allows this by itself: with its own command line switch -AllowMultipleInstances it
  skips its "There is already another instance of BioShock Infinite running" box. Nothing in
  the game folder is changed, and Steam is not involved (the game exe is started directly).

  -Window 960x540        this copy runs in a window of that size (default: your normal display)
  -Window 960x540@0,40   ... placed there on the screen (left, top)
      The game SAVES a size given this way into your display settings. So the script keeps a
      copy of those settings first and puts them back once the last copy of the game has
      closed. Leave its window open until then, or run it again later with -Restore.
  -Restore               only puts the kept display settings back (the game must be closed)
  -NoWait                with -Window: do not wait for the game to close (-Restore is up to you)
  -GameDir               the game's folder, when it is not found by itself
  -ConfigDir, -BackupDir where the game's settings are and where our copy of them goes (tests)
#>
param(
  [string]$GameDir = '',
  [string]$Window = '',
  [switch]$Restore,
  [switch]$NoWait,
  [string]$ConfigDir = '',
  [string]$BackupDir = ''
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

# The files the game writes its display mode and resolution into (seen 2026-12-14: a start with
# -windowed -ResX -ResY changed exactly these three).
$displayFiles = @('XUserOptions.ini', 'XEngine.ini', 'XGame.ini')

function Get-GameCount { return @(Get-Process BioShockInfinite -ErrorAction SilentlyContinue).Count }

function Save-DisplaySettings([string]$From, [string]$To) {
  $record = Join-Path $To 'saved.json'
  if (Test-Path $record) {
    # From an earlier start whose settings are not back yet: that copy is the real one.
    Write-Host 'Your display settings are already kept from an earlier start.'
    return
  }
  if (-not (Test-Path $From)) {
    Write-Host "The game has no settings folder yet ($From): nothing to keep."
    return
  }
  New-Item -ItemType Directory -Force -Path $To | Out-Null
  $kept = @()
  foreach ($f in $displayFiles) {
    $p = Join-Path $From $f
    if (Test-Path $p) {
      Copy-Item -LiteralPath $p -Destination (Join-Path $To $f) -Force
      $kept += $f
    }
  }
  # Written last: a record means the copies next to it are complete.
  [pscustomobject]@{ savedUtc = [DateTime]::UtcNow.ToString('o'); files = $kept } |
    ConvertTo-Json | Set-Content -LiteralPath $record -Encoding utf8
  Write-Host "Kept a copy of your display settings ($($kept -join ', '))."
}

# True when there is nothing left to put back.
function Restore-DisplaySettings([string]$To, [string]$From) {
  $record = Join-Path $From 'saved.json'
  if (-not (Test-Path $record)) {
    Write-Host 'No kept display settings to put back.'
    return $true
  }
  if ((Get-GameCount) -gt 0) {
    Write-Host 'The game is still running. It writes its settings when it closes, so close every copy first,'
    Write-Host 'then run this again with -Restore.'
    return $false
  }
  $rec = Get-Content -LiteralPath $record -Raw | ConvertFrom-Json
  foreach ($f in @($rec.files)) {
    $src = Join-Path $From $f
    if (Test-Path $src) { Copy-Item -LiteralPath $src -Destination (Join-Path $To $f) -Force }
  }
  Remove-Item -LiteralPath $record
  foreach ($f in $displayFiles) {
    $p = Join-Path $From $f
    if (Test-Path $p) { Remove-Item -LiteralPath $p }
  }
  Write-Host 'Your display settings are back as they were.' -ForegroundColor Green
  return $true
}

try {
  if (-not $ConfigDir) {
    $ConfigDir = Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games\BioShock Infinite\XGame\Config'
  }
  if (-not $BackupDir) { $BackupDir = Join-Path $env:LOCALAPPDATA 'InfiniteTogether\display-settings' }

  if ($Restore) {
    if (-not (Restore-DisplaySettings $ConfigDir $BackupDir)) { exit 1 }
    return
  }

  $GameDir = Find-GameDir $GameDir
  $bin = Join-Path $GameDir 'Binaries\Win32'
  $exe = Join-Path $bin 'BioShockInfinite.exe'
  $dll = Join-Path $bin 'dinput8.dll'
  if (-not ((Test-Path $dll) -and (Test-IsOurDll $dll))) {
    throw 'InfiniteTogether is not installed in this game. Run Install.cmd first.'
  }

  $gameArgs = @('-AllowMultipleInstances')
  if ($Window) {
    if ($Window -notmatch '^(\d{3,5})x(\d{3,5})(@(-?\d{1,5}),(-?\d{1,5}))?$') {
      throw "-Window '$Window' is not a size. Write it like 960x540, or 960x540@0,40 to also place the window."
    }
    $gameArgs += '-windowed', "-ResX=$($Matches[1])", "-ResY=$($Matches[2])"
    if ($Matches[3]) { $gameArgs += "-PosX=$($Matches[4])", "-PosY=$($Matches[5])" }
    Save-DisplaySettings $ConfigDir $BackupDir
  }

  $before = Get-GameCount
  # The working folder must be the exe's own: steam_appid.txt lies there, and that file is what
  # lets the game start without Steam's Play button.
  $proc = Start-Process -FilePath $exe -WorkingDirectory $bin -ArgumentList $gameArgs -PassThru
  Write-Host "Started copy $($before + 1) of the game (process $($proc.Id))." -ForegroundColor Green
  if ($before -eq 0) {
    Write-Host 'No copy was running, so this is the first one. Run this again for the second.'
  } else {
    Write-Host 'To play with yourself: in one copy open the main menu and click Host in the co-op lobby panel.'
    Write-Host 'In the other copy click Join with the address 127.0.0.1.'
  }
  Write-Host 'Only the window you clicked gets your keyboard and mouse. All copies share your saves and settings.'

  if ($Window -and -not $NoWait) {
    Write-Host ''
    Write-Host 'Leave this window open. When the last copy of the game has closed, your display settings are put back.'
    Start-Sleep -Seconds 5
    while ((Get-GameCount) -gt 0) { Start-Sleep -Seconds 2 }
    Restore-DisplaySettings $ConfigDir $BackupDir | Out-Null
  } elseif ($Window) {
    Write-Host 'When every copy of the game is closed, run this again with -Restore to put your display settings back.'
  }
} catch {
  Write-Host ''
  Write-Host "NOT DONE: $($_.Exception.Message)" -ForegroundColor Red
  exit 1
}
