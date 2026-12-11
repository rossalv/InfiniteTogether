# Shared helpers for install.ps1 / uninstall.ps1 / firewall.ps1 (dot-sourced).

# Finds "<library>\steamapps\common\BioShock Infinite" in any Steam library on this PC.
# Order: an explicit -GameDir, then every library listed in Steam's libraryfolders.vdf.
function Find-GameDir([string]$GameDir) {
  if ($GameDir) {
    if (Test-Path (Join-Path $GameDir 'Binaries\Win32\BioShockInfinite.exe')) { return $GameDir }
    throw "BioShockInfinite.exe not found under $GameDir\Binaries\Win32"
  }
  $steamRoots = @()
  foreach ($key in 'HKCU:\Software\Valve\Steam', 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam') {
    $p = Get-ItemProperty $key -ErrorAction SilentlyContinue
    if ($p.SteamPath) { $steamRoots += $p.SteamPath }
    if ($p.InstallPath) { $steamRoots += $p.InstallPath }
  }
  $steamRoots += 'C:\Program Files (x86)\Steam'
  $libraries = @()
  foreach ($root in ($steamRoots | Select-Object -Unique)) {
    $libraries += $root
    $vdf = Join-Path $root 'steamapps\libraryfolders.vdf'
    if (Test-Path $vdf) {
      foreach ($m in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw -Encoding UTF8), '"path"\s+"([^"]+)"')) {
        $libraries += $m.Groups[1].Value -replace '\\\\', '\'
      }
    }
  }
  foreach ($lib in ($libraries | Select-Object -Unique)) {
    $dir = Join-Path $lib 'steamapps\common\BioShock Infinite'
    if (Test-Path (Join-Path $dir 'Binaries\Win32\BioShockInfinite.exe')) { return $dir }
  }
  throw ('BioShock Infinite not found in any Steam library. Run from this folder: ' +
         'Install.cmd -GameDir "D:\SteamLibrary\steamapps\common\BioShock Infinite" (your path, no trailing \)')
}

function Assert-GameClosed {
  if (Get-Process BioShockInfinite -ErrorAction SilentlyContinue) { throw 'Close the game first.' }
}
