$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$seed = Join-Path $root 'CICMMI27\SEED.BIN'
$id = Join-Path $root 'CICMMI27\ALPHA.ID'
if ((Get-Content -LiteralPath $id -Raw).Trim() -ne 'CICMMI-0.2.7-ALPHA') { throw 'Wrong installer directory' }
$path = [IO.Path]::GetFullPath($seed)
$bytes = New-Object byte[] 32
$rng = [Security.Cryptography.RandomNumberGenerator]::Create()
try {
    $rng.GetBytes($bytes)
    $stream = [IO.File]::Open($path,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try { $stream.Write($bytes,0,32); $stream.Flush($true) } finally { $stream.Dispose() }
} finally { $rng.Dispose(); [Array]::Clear($bytes,0,$bytes.Length) }
Write-Host 'Unique seed created. Do not copy it to another unit or share it.'
