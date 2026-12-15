# Shared helpers for install.ps1 / uninstall.ps1 / firewall.ps1 (dot-sourced).
# Written for Windows PowerShell 5.1 (what every Windows 10/11 PC has): no newer syntax.

# Every file the mod itself writes next to the game exe, plus what the installer adds.
# uninstall.ps1 removes exactly these (and nothing else in the game folder).
$script:ModFiles = @('dinput8.dll', 'dinput8.pdb', 'InfiniteTogether.log', 'InfiniteTogether.ini',
                     'InfiniteTogether.cmd', 'NameDump.txt', 'ObjectDump.txt', 'ClassDump.txt')
# A second copy of the game on the same PC (SecondCopy.cmd) writes files of its own, e.g.
# InfiniteTogether.2.log: copies 2 to 4 (kMaxCopies in src/core/copy.h, keep the two in step).
foreach ($n in 2..4) { foreach ($e in 'log', 'ini', 'cmd') { $script:ModFiles += "InfiniteTogether.$n.$e" } }
$script:FirewallRuleName = 'InfiniteTogether (BioShock Infinite co-op)'

# Test-Path that is simply false for a drive that is not there (a Steam library on an unplugged
# disk is still listed in libraryfolders.vdf).
function Test-PathQuiet([string]$Path) {
  try { return [bool](Test-Path -LiteralPath $Path -ErrorAction Stop) } catch { return $false }
}

# Windows paths from Steam's registry keys and libraryfolders.vdf, each once: forward slashes
# turned into backslashes, no trailing backslash, duplicates dropped whatever their letter case
# (Select-Object -Unique compares case-sensitively).
function Unique-Path([string[]]$Paths) {
  $seen = @{}
  $out = @()
  foreach ($p in $Paths) {
    if (-not $p) { continue }
    $n = ($p.Trim() -replace '/', '\').TrimEnd('\')
    if ($n -match '^[A-Za-z]:$') { $n += '\' }
    $k = $n.ToLowerInvariant()
    if (-not $seen.ContainsKey($k)) { $seen[$k] = $true; $out += $n }
  }
  return $out
}

# Finds "<library>\steamapps\common\BioShock Infinite" in any Steam library on this PC.
# Order: an explicit -GameDir, then every library listed in Steam's libraryfolders.vdf.
function Find-GameDir([string]$GameDir) {
  if ($GameDir) {
    $GameDir = ($GameDir.Trim().Trim('"') -replace '/', '\').TrimEnd('\')
    # Forgiving: the folder itself, or its Binaries\Win32, or the exe.
    foreach ($up in '', '..\..', '..\..\..') {
      $try = if ($up) { Join-Path $GameDir $up } else { $GameDir }
      if (Test-Path (Join-Path $try 'Binaries\Win32\BioShockInfinite.exe')) { return (Resolve-Path $try).Path }
    }
    throw "BioShockInfinite.exe not found under $GameDir\Binaries\Win32. Give the game's main folder, the one that has Binaries and XGame in it."
  }
  $steamRoots = @()
  # HKLM first: its InstallPath keeps the folder's real letter case. HKCU's SteamPath is written by
  # Steam in lower case with forward slashes ("c:/program files (x86)/steam"), which made Check.cmd
  # show a game folder mixing / and \ (Unique-Path below turns every / into \).
  foreach ($key in 'HKLM:\SOFTWARE\WOW6432Node\Valve\Steam', 'HKCU:\Software\Valve\Steam') {
    $p = Get-ItemProperty $key -ErrorAction SilentlyContinue
    if ($p.InstallPath) { $steamRoots += $p.InstallPath }
    if ($p.SteamPath) { $steamRoots += $p.SteamPath }
  }
  $steamRoots += 'C:\Program Files (x86)\Steam'
  $libraries = @()
  foreach ($root in (Unique-Path $steamRoots)) {
    $libraries += $root
    # [IO.Path]::Combine, not Join-Path: Join-Path fails outright on a drive that is not there.
    $vdf = [IO.Path]::Combine($root, 'steamapps', 'libraryfolders.vdf')
    if (Test-PathQuiet $vdf) {
      foreach ($m in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw -Encoding UTF8), '"path"\s+"([^"]+)"')) {
        $libraries += $m.Groups[1].Value -replace '\\\\', '\'
      }
    }
  }
  foreach ($lib in (Unique-Path $libraries)) {
    $dir = [IO.Path]::Combine($lib, 'steamapps', 'common', 'BioShock Infinite')
    if (Test-PathQuiet ([IO.Path]::Combine($dir, 'Binaries', 'Win32', 'BioShockInfinite.exe'))) { return $dir }
  }
  throw ('BioShock Infinite was not found in any Steam library on this PC. In Steam: right-click the game > ' +
         'Manage > Browse local files, copy the folder path from the address bar, then open this folder, type cmd ' +
         'in its address bar, press Enter, and run (with your path): ' +
         'Install.cmd -GameDir "D:\SteamLibrary\steamapps\common\BioShock Infinite"')
}

function Assert-GameClosed {
  if (Get-Process BioShockInfinite -ErrorAction SilentlyContinue) {
    throw 'BioShock Infinite is running. Close the game first, then run this again.'
  }
}

function Get-Sha256([string]$Path) { (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToUpperInvariant() }

# Any InfiniteTogether build carries its name as a string.
function Test-IsOurDll([string]$Path) {
  [Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Path).Path)).Contains('InfiniteTogether')
}

# What package.ps1 wrote next to the DLL: the mod version, the DLL's hash and the game build
# the mod was checked on. $null in a developer checkout (nothing to compare with).
function Get-PackageInfo([string]$Dir) {
  $p = Join-Path $Dir 'InfiniteTogether.build.json'
  if (-not (Test-Path $p)) { return $null }
  try { return (Get-Content -LiteralPath $p -Raw | ConvertFrom-Json) } catch { return $null }
}

# One value of an ini file ('' when the file, the section or the key is not there).
function Get-IniValue([string]$Path, [string]$Section, [string]$Key) {
  if (-not (Test-Path $Path)) { return '' }
  $in = $false
  foreach ($line in (Get-Content -LiteralPath $Path)) {
    $t = $line.Trim()
    if ($t -match '^\[(.+)\]$') { $in = ($Matches[1] -ieq $Section); continue }
    if ($in -and $t -match '^([^=;#]+?)\s*=\s*(.*)$' -and $Matches[1].Trim() -ieq $Key) { return $Matches[2].Trim() }
  }
  return ''
}

# Read-only report of what is on this PC (Check.cmd, and the end of Install.cmd). It changes
# nothing. Everything a helper needs to see when something does not work.
function Show-Status([string]$GameDir, $Info) {
  $bin = Join-Path $GameDir 'Binaries\Win32'
  $exe = Join-Path $bin 'BioShockInfinite.exe'
  $dll = Join-Path $bin 'dinput8.dll'
  $ini = Join-Path $bin 'InfiniteTogether.ini'
  $log = Join-Path $bin 'InfiniteTogether.log'
  $manifestPath = Join-Path $bin 'InfiniteTogether.install.json'
  Write-Host ''
  Write-Host '--- InfiniteTogether on this PC ---'
  Write-Host "Game folder : $GameDir"
  $exeHash = Get-Sha256 $exe
  if ($Info -and $Info.exeSha256) {
    if ($exeHash -eq $Info.exeSha256.ToUpperInvariant()) {
      Write-Host 'Game build  : OK (the build this mod version was checked on)' -ForegroundColor Green
    } else {
      Write-Host 'Game build  : DIFFERENT from the one this mod version was checked on.' -ForegroundColor Yellow
      Write-Host '              The mod shows a red warning in the game and may not work. In Steam: right-click the'
      Write-Host '              game > Properties > Installed Files > Verify integrity, and let it update. Both'
      Write-Host '              players need the same game build.'
    }
  } else {
    Write-Host "Game build  : SHA-256 $exeHash"
  }
  $manifest = $null
  if (Test-Path $manifestPath) { try { $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json } catch { } }
  if (-not (Test-Path $dll)) {
    Write-Host 'Mod         : not installed' -ForegroundColor Yellow
  } elseif (-not (Test-IsOurDll $dll)) {
    Write-Host 'Mod         : not installed (the dinput8.dll there belongs to something else)' -ForegroundColor Yellow
  } else {
    $ver = if ($manifest -and $manifest.version) { $manifest.version } else { 'unknown version' }
    $same = ''
    if ($Info -and $Info.dllSha256) {
      $same = if ((Get-Sha256 $dll) -eq $Info.dllSha256.ToUpperInvariant()) { ' (the same file as in this folder)' }
              else { ' (NOT the file in this folder: run Install.cmd to update)' }
    }
    Write-Host "Mod         : installed, $ver$same" -ForegroundColor Green
    Write-Host "              dinput8.dll SHA-256 $(Get-Sha256 $dll)"
    Write-Host '              Both players need the same one: compare this line.'
  }
  if ($manifest -and $manifest.chained) {
    Write-Host 'Other mods  : another dinput8.dll was there before; it is kept as dinput8_chain.dll and still loads'
  }
  if (Test-Path $ini) {
    $jh = Get-IniValue $ini 'Net' 'JoinHost'
    $port = Get-IniValue $ini 'Net' 'Port'
    $name = Get-IniValue $ini 'Lobby' 'Name'
    $line = 'Settings    : '
    $line += if ($name) { "name '$name'" } else { 'no name typed yet' }
    if ($jh) { $line += ", last host address $jh" }
    if ($port -and $port -ne '7777') { $line += ", port $port" }
    Write-Host $line
    # Leftovers of test sessions change how the mod behaves: say so.
    if ((Get-IniValue $ini 'Dev' 'Commands') -eq '1') {
      Write-Host '              [Dev] Commands=1: developer commands are ON (testing only; set it to 0 to play)' -ForegroundColor Yellow
    }
    $cm = Get-IniValue $ini 'Combat' 'CopyMode'
    if ($cm -and $cm -ne '0') {
      Write-Host "              [Combat] CopyMode=${cm}: an experimental setting (0 is the normal one)" -ForegroundColor Yellow
    }
  } else {
    Write-Host 'Settings    : none yet (the mod writes InfiniteTogether.ini when you change something)'
  }
  try {
    if (Get-NetFirewallRule -DisplayName $script:FirewallRuleName -ErrorAction SilentlyContinue) {
      Write-Host 'Firewall    : the rule added by Firewall.cmd is there (UDP for the game)'
    } else {
      Write-Host 'Firewall    : no rule added by Firewall.cmd (only the HOST may need it, see README.txt)'
    }
  } catch { Write-Host 'Firewall    : could not be read on this PC' }
  try {
    $ts = @(Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
            Where-Object { $_.IPAddress -match '^100\.(6[4-9]|[7-9][0-9]|1[01][0-9]|12[0-7])\.' })
    if ($ts.Count) { Write-Host "Tailscale   : address $($ts[0].IPAddress) (for playing over the internet)" }
    else { Write-Host 'Tailscale   : no 100.x address (fine on the same home network; needed over the internet)' }
  } catch { Write-Host 'Tailscale   : could not be read on this PC' }
  if (Test-Path $log) {
    $lines = @(Get-Content -LiteralPath $log -ErrorAction SilentlyContinue)
    $errs = @($lines | Where-Object { $_ -match '\bERR\b' })
    Write-Host "Last log    : $log"
    Write-Host "              written $((Get-Item -LiteralPath $log).LastWriteTime), $($lines.Count) lines, $($errs.Count) error line(s)"
    foreach ($e in ($errs | Select-Object -First 3)) { Write-Host "              $e" -ForegroundColor Yellow }
  } else {
    Write-Host 'Last log    : none yet (the game has not been started with the mod)'
  }
  Write-Host ''
}
