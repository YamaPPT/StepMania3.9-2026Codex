[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [switch]$SkipDeploy
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$solution = Join-Path $repoRoot 'src\StepMania3.9-2026Codex.sln'
$msbuild = 'C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe'

if (-not (Test-Path -LiteralPath $msbuild)) {
    throw "Visual Studio 2022 MSBuild was not found: $msbuild"
}

function Invoke-SolutionBuild([string]$platform) {
    & $msbuild $solution /m /t:Build "/p:Configuration=Release" "/p:Platform=$platform" /v:minimal
    if ($LASTEXITCODE -ne 0) {
        throw "Release|$platform build failed with exit code $LASTEXITCODE"
    }
}

function Get-PeMachine([string]$path) {
    $stream = [System.IO.File]::OpenRead($path)
    $reader = [System.IO.BinaryReader]::new($stream)
    try {
        if ($reader.ReadUInt16() -ne 0x5A4D) { throw "$path is not a PE file" }
        $stream.Position = 0x3C
        $peOffset = $reader.ReadUInt32()
        $stream.Position = $peOffset
        if ($reader.ReadUInt32() -ne 0x00004550) { throw "$path has no PE signature" }
        return $reader.ReadUInt16()
    }
    finally {
        $reader.Dispose()
        $stream.Dispose()
    }
}

function Assert-PeMachine([string]$path, [int]$expected, [string]$label) {
    if (-not (Test-Path -LiteralPath $path)) { throw "Missing $label file: $path" }
    $actual = Get-PeMachine $path
    if ($actual -ne $expected) {
        throw ('Architecture mismatch for {0}: expected 0x{1:X}, found 0x{2:X}' -f $path, $expected, $actual)
    }
}

if (-not $SkipBuild) {
    Invoke-SolutionBuild 'x86'
    Invoke-SolutionBuild 'x64'
}

$win32Output = Join-Path $repoRoot 'Program'
$x64Output = Join-Path $repoRoot 'Program-x64'
$win32Exe = Join-Path $win32Output 'StepMania.exe'
$x64Exe = Join-Path $x64Output 'StepMania64.exe'

Assert-PeMachine $win32Exe 0x014C 'Win32 executable'
Assert-PeMachine $x64Exe 0x8664 'x64 executable'

$requiredFfmpeg = @('avcodec-61.dll', 'avformat-61.dll', 'avutil-59.dll', 'swresample-5.dll', 'swscale-8.dll')
foreach ($name in $requiredFfmpeg) {
    Assert-PeMachine (Join-Path $win32Output $name) 0x014C "Win32 FFmpeg $name"
    Assert-PeMachine (Join-Path $x64Output $name) 0x8664 "x64 FFmpeg $name"
}

if (-not $SkipDeploy) {
    $runtimeRoot = Join-Path $repoRoot 'StepMania'
    $win32Runtime = Join-Path $runtimeRoot 'Program'
    $x64Runtime = Join-Path $runtimeRoot 'Program-x64'
    New-Item -ItemType Directory -Path $win32Runtime, $x64Runtime -Force | Out-Null

    Copy-Item -LiteralPath $win32Exe -Destination $win32Runtime -Force
    Copy-Item -LiteralPath (Get-ChildItem -LiteralPath $win32Output -Filter '*.dll').FullName -Destination $win32Runtime -Force
    Copy-Item -LiteralPath $x64Exe -Destination $x64Runtime -Force
    Copy-Item -LiteralPath (Get-ChildItem -LiteralPath $x64Output -Filter '*.dll').FullName -Destination $x64Runtime -Force
}

Write-Host 'Dual-architecture release validation passed.'
Write-Host "Win32: $win32Exe"
Write-Host "x64:   $x64Exe"
