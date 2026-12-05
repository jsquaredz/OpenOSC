<#
.SYNOPSIS
  READ-ONLY SWD access to the ZOYI ZT-702S main MCU via OpenOCD.

.EXAMPLE
  .\swd_read.ps1 -Mode identify -Probe stlink
  .\swd_read.ps1 -Mode dump -Probe cmsis-dap            # size from chip
  .\swd_read.ps1 -Mode dump -Probe stlink -SizeKB 512   # explicit size

  Wiring: probe SWCLK->S, SWDIO->D, GND->G. Probe VREF/target-voltage (if any) -> V.
  Never connect the probe's 3.3V/5V power output. Run the meter on its battery.

  This script never resets, halts, erases, writes flash or touches protection.
  If the chip reports protection, STOP: unlocking erases the firmware.
#>
param(
  [Parameter(Mandatory)][ValidateSet('identify','dump')][string]$Mode,
  [ValidateSet('stlink','cmsis-dap')][string]$Probe = 'stlink',
  [int]$SizeKB = 0,
  [int]$SpimKB = 0,   # >0: also read AT32 SPIM window at 0x08400000 (external SPI flash, only if firmware enabled SPIM)
  [string]$OpenOcd = ''
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$cfg  = Join-Path $here 'zt702s_swd.cfg'
$out  = Join-Path (Split-Path -Parent $here) 'captures'
New-Item -ItemType Directory -Force -Path $out | Out-Null
$ts = Get-Date -Format 'yyyyMMdd_HHmmss'

# --- safety guard: refuse to run if the cfg contains write/erase/unlock commands
$forbidden = 'flash\s+(write|erase|protect|fillw|fillh|fillb|program)|program\s|mass_erase|unlock|options_write|options_load|\block\b|\breset\b(?!_config)|\bhalt\b|mww|mwh|mwb|write_memory|load_image'
$code = (Get-Content $cfg) | Where-Object { $_ -notmatch '^\s*#' }
$bad = $code | Select-String -Pattern $forbidden
if ($bad) { throw "Refusing to run: write-capable command in zt702s_swd.cfg:`n$($bad -join "`n")" }

# --- locate OpenOCD (xPack build recommended: https://xpack-dev-tools.github.io/openocd-xpack/)
if (-not $OpenOcd) {
  $cmd = Get-Command openocd -ErrorAction SilentlyContinue
  if ($cmd) { $OpenOcd = $cmd.Source }
}
if (-not $OpenOcd -or -not (Test-Path $OpenOcd)) {
  throw "OpenOCD not found. Install xPack OpenOCD 0.12+ and pass -OpenOcd <path\to\openocd.exe> or add it to PATH."
}
$ver = (& $OpenOcd --version 2>&1 | Select-Object -First 1)
Write-Host "Using $OpenOcd ($ver)"
$cfgFwd = $cfg -replace '\\','/'

function Invoke-Ocd([string]$cmds, [string]$log) {
  # OpenOCD logs to stderr; don't let PowerShell 5.1 treat that as a terminating error.
  $ErrorActionPreference = 'Continue'
  Write-Host "Running OpenOCD (a 1 MB dump takes a minute or two)..."
  & $OpenOcd -c "set PROBE $Probe" -f $cfgFwd -c $cmds 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $log
  if ($LASTEXITCODE -ne 0) { Write-Warning "OpenOCD exited with $LASTEXITCODE (see $log)" }
}

if ($Mode -eq 'identify') {
  $log = Join-Path $out "swd_identify_$ts.txt"
  Invoke-Ocd 'init; zt_identify; shutdown' $log | Out-Null
  Get-Content $log | Where-Object { $_ -match '^ZT:|Error|error' }
  Write-Host "`nFull log: $log"
  exit
}

# --- dump: read twice, compare
$a = Join-Path $out "flash_${ts}_a.bin"; $b = Join-Path $out "flash_${ts}_b.bin"
$fa = $a -replace '\\','/'; $fb = $b -replace '\\','/'
$log = Join-Path $out "swd_dump_$ts.txt"
$usd  = (Join-Path $out "usd_$ts.bin") -replace '\\','/'
$extra = "zt_dump_region $usd 0x1FFFF800 0x400; "
if ($SpimKB -gt 0) {
  $spim = (Join-Path $out "spim_$ts.bin") -replace '\\','/'
  $extra += "zt_dump_region $spim 0x08400000 $($SpimKB*1024); "
}
Invoke-Ocd "init; zt_identify; zt_dump $fa $SizeKB; zt_dump $fb $SizeKB; $extra shutdown" $log | Out-Null
Get-Content $log | Where-Object { $_ -match '^ZT:|Error|error' }
if (-not ((Test-Path $a) -and (Test-Path $b))) { Write-Warning "No dump produced. See $log"; exit 1 }
$ha = (Get-FileHash $a -Algorithm SHA256).Hash; $hb = (Get-FileHash $b -Algorithm SHA256).Hash
$bytes = [IO.File]::ReadAllBytes($a)
function Get-Distinct([byte[]]$b) { $h = New-Object 'System.Collections.Generic.HashSet[byte]'; foreach ($x in $b) { [void]$h.Add($x) }; $h.Count }
$distinct = Get-Distinct $bytes
Write-Host "`nSize: $($bytes.Length) bytes"
Write-Host "SHA256 a: $ha"
Write-Host "SHA256 b: $hb"
if ($ha -ne $hb) { Write-Warning "The two reads differ: unstable connection. Lower speed or shorten wires and retry." }
elseif ($distinct -le 1) { Write-Warning "Dump is a single repeated byte: flash is protected or blank. Do NOT try to unlock." }
else {
  Write-Host "Reads match and contain data. Firmware dump: $a"
  # Regions of interest from the port notes (AT32F403A, 1 MiB)
  foreach ($r in @(@{n='loader 0x08000000-0x08000FFF';o=0;l=0x1000}, @{n='settings 0x080FF000-0x080FFFFF';o=0xFF000;l=0x1000})) {
    if ($bytes.Length -ge ($r.o + $r.l)) {
      $seg = $bytes[$r.o..($r.o + $r.l - 1)]
      $u = Get-Distinct ([byte[]]$seg)
      Write-Host ("{0}: {1}" -f $r.n, $(if ($u -le 1) {'blank/zero (sLib-protected or unused?)'} else {'has data'}))
    }
  }
}
Write-Host "Log: $log"
