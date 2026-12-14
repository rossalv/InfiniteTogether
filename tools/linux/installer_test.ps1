# tools/linux/installer_test.ps1: runs one of scripts/*.ps1 under PowerShell on Linux with the
# Windows-only commands replaced by stand-ins, so tools/linux/installer_test.sh can check what
# the installer does to a (fake) game folder. Not part of the package.
#   pwsh installer_test.ps1 <script.ps1> [script arguments...]
# Environment: IT_TEST_GAME_RUNNING=1 (the game "runs"), IT_TEST_STEAM=<dir> (the registry
# says Steam is there), IT_TEST_FIREWALL=1 (our firewall rule "exists").
$script = $args[0]
$rest = @()
if ($args.Count -gt 1) { $rest = $args[1..($args.Count - 1)] }

function Get-Process {
  param([Parameter(Position = 0)][string]$Name)
  if ($env:IT_TEST_GAME_RUNNING -eq '1' -and $Name -eq 'BioShockInfinite') { return [pscustomobject]@{ Name = $Name } }
}
function Get-ItemProperty {
  param([Parameter(Position = 0)][string]$Path)
  if ($env:IT_TEST_STEAM -and $Path -like 'HKCU:*') { return [pscustomobject]@{ SteamPath = $env:IT_TEST_STEAM } }
}
function Get-NetFirewallRule {
  if ($env:IT_TEST_FIREWALL -eq '1') { return [pscustomobject]@{ DisplayName = 'InfiniteTogether (BioShock Infinite co-op)' } }
}
function Get-NetIPAddress { return [pscustomobject]@{ IPAddress = '192.168.1.20' }, [pscustomobject]@{ IPAddress = '100.101.102.103' } }
function Unblock-File { process { } }
# second_copy.ps1: starting the game prints what would be started, and waiting takes no time.
function Start-Process {
  param([string]$FilePath, [string]$WorkingDirectory, [string[]]$ArgumentList, [switch]$PassThru)
  Write-Host "STARTED $FilePath | in $WorkingDirectory | $($ArgumentList -join ' ')"
  return [pscustomobject]@{ Id = 4242 }
}
function Start-Sleep { param([int]$Seconds) }

# Named arguments have to be splatted from a hashtable; the positional rest from an array.
$named = @{}
$i = 0
while ($i -lt $rest.Count) {
  $a = [string]$rest[$i]
  if ($a.StartsWith('-')) {
    if ($i + 1 -lt $rest.Count -and -not ([string]$rest[$i + 1]).StartsWith('-')) { $named[$a.Substring(1)] = $rest[$i + 1]; $i += 2 }
    else { $named[$a.Substring(1)] = $true; $i += 1 }
  } else { $i += 1 }
}
$global:LASTEXITCODE = 0
& $script @named
exit $LASTEXITCODE
