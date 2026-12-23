param([string]$Backend=(Join-Path (Split-Path -Parent $PSScriptRoot) '../scale-web/backend'))
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$binary=Join-Path $project '.tools/native-test-build/business-test.exe'
if (!(Test-Path -LiteralPath $binary)) {throw 'Run tools/TestBusiness.ps1 first'}
& node (Join-Path $project 'tests/socketio-integration.mjs') ([IO.Path]::GetFullPath($Backend)) $binary
if ($LASTEXITCODE -ne 0) {throw 'Local Socket.IO integration failed'}