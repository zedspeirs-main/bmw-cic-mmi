$ErrorActionPreference = 'Stop'
foreach ($line in Get-Content -LiteralPath (Join-Path $PSScriptRoot 'SHA256.TXT')) {
    $parts = $line -split '  ', 2
    if ($parts.Count -ne 2) { throw 'Malformed SHA256.TXT' }
    $file = Join-Path $PSScriptRoot $parts[1]
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $parts[0]) { throw "CHECKSUM_FAIL=$($parts[1])" }
}
Write-Output 'PACKAGE_SHA256=PASS'
$p = Join-Path $PSScriptRoot 'BMWSCLEAN\ENTROPY.BIN'
$b = New-Object byte[] 32
$rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
try { $rng.GetBytes($b) } finally { $rng.Dispose() }
$f = [System.IO.File]::Open($p, [System.IO.FileMode]::CreateNew)
try { $f.Write($b, 0, $b.Length); $f.Flush() } finally { $f.Dispose() }
Write-Output 'ENTROPY_READY=YES'
