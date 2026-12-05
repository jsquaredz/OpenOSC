# Read-only UART listener for the ZT-702S debug header.
# Never transmits. DTR/RTS held low, no handshake.
#   Sweep:   pwsh uart_listen.ps1 -Port COM5 -Sweep
#   Capture: pwsh uart_listen.ps1 -Port COM5 -Baud 115200 -Seconds 60
param(
    [Parameter(Mandatory)][string]$Port,
    [switch]$Sweep,
    [int]$Baud = 115200,
    [int]$Seconds = 60,
    [int]$SweepSeconds = 3,
    [int[]]$Rates = @(9600,19200,38400,57600,115200,230400,460800,921600,1500000,2000000),
    [int]$Rounds = 1
)
$ErrorActionPreference = 'Stop'
$capDir = Join-Path $PSScriptRoot 'captures'
New-Item -ItemType Directory -Force $capDir | Out-Null

function Open-Uart([int]$b) {
    $sp = [System.IO.Ports.SerialPort]::new($Port, $b, [System.IO.Ports.Parity]::None, 8, [System.IO.Ports.StopBits]::One)
    $sp.Handshake = [System.IO.Ports.Handshake]::None
    $sp.DtrEnable = $false
    $sp.RtsEnable = $false
    $sp.ReadTimeout = 50
    $sp.ReadBufferSize = 1MB
    $sp.Open()
    return $sp
}

function Read-For([System.IO.Ports.SerialPort]$sp, [double]$secs, [System.Collections.Generic.List[object]]$chunks) {
    $ms = [System.IO.MemoryStream]::new()
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $buf = [byte[]]::new(4096)
    while ($sw.Elapsed.TotalSeconds -lt $secs) {
        $n = $sp.BytesToRead
        if ($n -gt 0) {
            $r = $sp.Read($buf, 0, [Math]::Min($n, $buf.Length))
            $ms.Write($buf, 0, $r)
            if ($null -ne $chunks) { $chunks.Add([pscustomobject]@{ t = $sw.Elapsed.TotalSeconds; data = $buf[0..($r-1)] }) }
        } else { Start-Sleep -Milliseconds 10 }
    }
    return ,$ms.ToArray()
}

function Get-Score([byte[]]$d) {
    if ($d.Length -eq 0) { return 0 }
    $ok = ($d | Where-Object { ($_ -ge 0x20 -and $_ -le 0x7E) -or $_ -in 9,10,13 }).Count
    return [Math]::Round($ok / $d.Length, 3)
}

if ($Sweep) {
    $results = foreach ($round in 1..$Rounds) { foreach ($b in $Rates) {
        $t0 = Get-Date -Format 'HH:mm:ss'
        $sp = Open-Uart $b
        try { $d = Read-For $sp $SweepSeconds $null } finally { $sp.Close() }
        $score = Get-Score $d
        $preview = [Text.Encoding]::ASCII.GetString($d[0..([Math]::Min($d.Length,80)-1)]) -replace '[^\x20-\x7E]', '.'
        if ($d.Length -eq 0) { $preview = '' }
        [pscustomobject]@{ Start = $t0; Baud = $b; Bytes = $d.Length; Printable = $score; Preview = $preview }
        if ($d.Length -gt 0) { [IO.File]::WriteAllBytes((Join-Path $capDir "sweep_${b}_$($t0 -replace ':','').bin"), $d) }
    } }
    $results | Format-Table -AutoSize | Out-String -Width 200
    return
}

$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$bin = Join-Path $capDir "boot_${Baud}_$stamp.bin"
$txt = Join-Path $capDir "boot_${Baud}_$stamp.txt"
$chunks = [System.Collections.Generic.List[object]]::new()
$sp = Open-Uart $Baud
Write-Host "Listening on $Port @ $Baud 8N1 for $Seconds s - power-cycle the meter now."
try { $d = Read-For $sp $Seconds $chunks } finally { $sp.Close() }
[IO.File]::WriteAllBytes($bin, $d)
$sb = [Text.StringBuilder]::new()
foreach ($c in $chunks) {
    $s = [Text.Encoding]::UTF8.GetString([byte[]]$c.data)
    [void]$sb.Append(('[{0,8:F3}] ' -f $c.t)).Append($s)
    if (-not $s.EndsWith("`n")) { [void]$sb.Append("`n") }
}
[IO.File]::WriteAllText($txt, $sb.ToString())
"Bytes: $($d.Length)  Printable: $(Get-Score $d)"
"Saved: $bin"
"Saved: $txt"
