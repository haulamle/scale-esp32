param([string]$PiProject = (Join-Path (Split-Path -Parent $PSScriptRoot) '../scale-client'))
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$native = Join-Path $project '.tools/native'
New-Item -ItemType Directory -Force -Path $native | Out-Null
foreach ($name in @('cJSON.c','cJSON.h','LICENSE')) {
    $target=Join-Path $native $(if($name -eq 'LICENSE') {'cJSON-LICENSE'}else{$name})
    if (!(Test-Path -LiteralPath $target)) {
        & curl.exe --fail --location --silent --show-error ("https://raw.githubusercontent.com/DaveGamble/cJSON/v1.7.19/"+$name) --output $target
        if ($LASTEXITCODE -ne 0) {throw 'Native cJSON dependency download failed'}
    }
}
$build = Join-Path $project '.tools/native-test-build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$fixtures = Join-Path $build 'pi-fixtures.json'
& node (Join-Path $project 'tests/pi-validation-fixtures.mjs') $PiProject $fixtures
if ($LASTEXITCODE -ne 0) {throw 'Pi oracle generation failed'}
$vswhere = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {throw 'MSVC C++ Build Tools required for host business tests.'}
$vcvars = Join-Path $vs 'VC/Auxiliary/Build/vcvars64.bat'
$command = Join-Path $build 'compile.cmd'
$source = Join-Path $project 'QcmScale/src/business'
@"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "$build"
cl /nologo /std:c++17 /EHsc /W4 /utf-8 /D_CRT_SECURE_NO_WARNINGS /DNOMINMAX /I"$native" "$source/ConnectionSettings.cpp" "$source/Domain.cpp" "$source/Protocol.cpp" "$source/CsvStore.cpp" "$project/tests/business_test.cpp" "$native/cJSON.c" /Febusiness-test.exe
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $command -Encoding ascii
& $env:ComSpec /d /c $command
if ($LASTEXITCODE -ne 0) {throw 'Business core compilation failed'}
$run = Join-Path $build ('run-' + [Guid]::NewGuid().ToString('N'))
& (Join-Path $build 'business-test.exe') $fixtures $run
if ($LASTEXITCODE -ne 0) {throw 'Business tests failed'}