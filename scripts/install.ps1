<#
  Installs InfiniteTogether into BioShock Infinite. Adds files only; never modifies game files.
  - Copies dinput8.dll (+ .pdb) into <GameDir>\Binaries\Win32: from the script's own folder
    (release zip), else from build\Release (dev checkout).
  - Finds the game in any Steam library unless -GameDir is given.
  - If a dinput8.dll already exists there that is not ours (e.g. ReShade/ASI loader), it is
    moved to dinput8_chain.dll (our proxy forwards to it) and backed up as
    dinput8.dll.infinitetogether.bak.
  - Writes InfiniteTogether.install.json so uninstall.ps1 can undo exactly what was done.
  - Installing over an older version updates the DLL and keeps your settings.
  -Check changes nothing: it only prints what is on this PC (Check.cmd).
#>
param(
  [string]$GameDir = '',
  [string]$BuildDir = '',
  [switch]$Check
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

try {
  if (-not $BuildDir) {
    if (Test-Path (Join-Path $PSScriptRoot 'dinput8.dll')) { $BuildDir = $PSScriptRoot }
    elseif (Test-Path (Join-Path $PSScriptRoot '..\build\Release\dinput8.dll')) { $BuildDir = Join-Path $PSScriptRoot '..\build\Release' }
    elseif (-not $Check) {
      throw ('dinput8.dll is not in this folder. If you started this from inside the zip: unzip the whole ' +
             'folder first (right-click the zip > Extract All), then run Install.cmd from the unzipped folder.')
    }
  }
  $info = if ($BuildDir) { Get-PackageInfo $BuildDir } else { $null }
  $GameDir = Find-GameDir $GameDir

  if ($Check) {
    Show-Status $GameDir $info
    return
  }

  $bin = Join-Path $GameDir 'Binaries\Win32'
  $exe = Join-Path $bin 'BioShockInfinite.exe'
  $src = Join-Path $BuildDir 'dinput8.dll'
  if (-not (Test-Path $src)) { throw "dinput8.dll not found in $BuildDir (developers: build Release first)" }
  # A zip that was cut off or changed on the way: stop before anything is touched.
  if ($info -and $info.dllSha256 -and (Get-Sha256 $src) -ne $info.dllSha256.ToUpperInvariant()) {
    throw 'dinput8.dll in this folder is not the file this package was made with (a damaged download?). Download the zip again and unzip it to a new folder.'
  }
  Assert-GameClosed
  # Files from a downloaded zip carry the internet "Mark of the Web"; clear it on what we copy.
  Get-ChildItem $BuildDir -Filter 'dinput8.*' | Unblock-File -ErrorAction SilentlyContinue

  $manifestPath = Join-Path $bin 'InfiniteTogether.install.json'
  $target = Join-Path $bin 'dinput8.dll'
  $manifest = $null
  if (Test-Path $manifestPath) { try { $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json } catch { } }
  $before = if ($manifest -and $manifest.version) { $manifest.version } else { '' }
  $version = if ($info -and $info.version) { $info.version } else { 'developer build' }
  if (-not ($info -and $info.version)) {
    # A dev checkout: name the version from src\core\version.h, so Check.cmd says which build it is.
    $versionH = Join-Path $PSScriptRoot '..\src\core\version.h'
    if (Test-Path $versionH) {
      $m = [regex]::Match((Get-Content -LiteralPath $versionH -Raw), 'kModVersion\s*=\s*"([0-9.]+)')
      if ($m.Success) { $version = "$($m.Groups[1].Value) (developer build)" }
    }
  }

  $chainPath = Join-Path $bin 'dinput8_chain.dll'
  $bakPath = "$target.infinitetogether.bak"
  function Write-Manifest([bool]$chained) {
    @{
      installedUtc = (Get-Date).ToUniversalTime().ToString('o')
      chained      = $chained
      files        = $script:ModFiles
      version      = $version
      dllSha256    = (Get-Sha256 $src)
    } | ConvertTo-Json | Set-Content -LiteralPath $manifestPath -Encoding utf8
  }
  function Test-SameFile($a, $b) { (Get-Sha256 $a) -eq (Get-Sha256 $b) }

  $chained = $false
  if ($manifest) {
    $chained = [bool]$manifest.chained
  } elseif ((Test-Path $chainPath) -or (Test-Path $bakPath)) {
    # No manifest, but leftovers of an earlier chained install that was interrupted before
    # the manifest was written: the original DLL is already in dinput8_chain.dll / .bak.
    if ((Test-Path $target) -and -not (Test-IsOurDll $target) -and
        -not ((Test-Path $bakPath) -and (Test-SameFile $target $bakPath))) {
      throw "dinput8.dll, dinput8_chain.dll and/or $bakPath all exist and dinput8.dll is not " +
            'InfiniteTogether. Sort this out by hand (keep the original dinput8.dll) and retry.'
    }
    if ((Test-Path $bakPath) -and -not (Test-Path $chainPath)) { Copy-Item $bakPath $chainPath }
    $chained = $true
    Write-Host 'Resuming an earlier interrupted install (original dinput8.dll kept as dinput8_chain.dll)'
  } elseif ((Test-Path $target) -and -not (Test-IsOurDll $target)) {
    # A foreign dinput8.dll (e.g. ReShade / ASI loader): keep it working by chain-loading it,
    # and keep a pristine backup. The manifest is written FIRST, so an interruption after this
    # point still lets uninstall.ps1 restore the original.
    Write-Manifest $true
    Copy-Item $target $bakPath
    Move-Item $target $chainPath
    $chained = $true
    Write-Host 'Another mod''s dinput8.dll was found. It is kept and still loads (as dinput8_chain.dll; backup: dinput8.dll.infinitetogether.bak)'
  }

  Copy-Item $src $target -Force
  $pdb = Join-Path $BuildDir 'dinput8.pdb'
  if (Test-Path $pdb) { Copy-Item $pdb (Join-Path $bin 'dinput8.pdb') -Force }

  Write-Manifest $chained

  if ($before -and $before -ne $version) { Write-Host "Updated InfiniteTogether from $before to $version (your settings are kept)." -ForegroundColor Green }
  elseif ($before) { Write-Host "InfiniteTogether $version installed again (your settings are kept)." -ForegroundColor Green }
  else { Write-Host "InfiniteTogether $version installed." -ForegroundColor Green }
  Show-Status $GameDir $info
  Write-Host 'NEXT: start BioShock Infinite from Steam. At the main menu the co-op lobby opens by itself:'
  Write-Host '      one player presses Host, the other types the host''s address and presses Join.'
  Write-Host '      README.txt in this folder has the rest. To remove the mod: Uninstall.cmd.'
} catch {
  Write-Host ''
  Write-Host "NOT DONE: $($_.Exception.Message)" -ForegroundColor Red
  exit 1
}
