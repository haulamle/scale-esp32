param([string]$Compiler = 'gcc')
$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$TestBuild = Join-Path $ProjectRoot 'build/native'
New-Item -ItemType Directory -Force -Path $TestBuild | Out-Null
$binary = Join-Path $TestBuild 'scale-core-test.exe'
& $Compiler -std=c11 -Wall -Wextra -Werror (Join-Path $ProjectRoot 'QcmScale/src/scale/scale_core.c') (Join-Path $ProjectRoot 'tests/scale_core_test.c') -lm -o $binary
if ($LASTEXITCODE -ne 0) { throw 'Core compilation failed' }
& $binary
if ($LASTEXITCODE -ne 0) { throw 'Core tests failed' }
