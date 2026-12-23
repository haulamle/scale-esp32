$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$build=Join-Path $project '.tools/hx711-test-build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$vswhere=Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$vs){throw 'MSVC C++ Build Tools required'}
$vcvars=Join-Path $vs 'VC/Auxiliary/Build/vcvars64.bat'
$command=Join-Path $build 'compile.cmd'
@"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "$build"
cl /nologo /std:c++17 /EHsc /utf-8 /W4 /I"$project/tests/hx711-stubs" "$project/tests/hx711_driver_test.cpp" "$project/QcmScale/src/scale/scale_core.c" /Fehx711-test.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c11 /W4 "$project/QcmScale/src/scale/scale_core.c" "$project/tests/scale_core_test.c" /Fescale-core-test.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /utf-8 /W4 /I"$project/tests/hx711-app-stubs" /I"$project/tests/hx711-stubs" "$project/tests/hx711_app_test.cpp" "$project/QcmScale/src/app/App.cpp" "$project/QcmScale/src/scale/scale_core.c" /Fehx711-app-test.exe
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $command -Encoding ascii
& $env:ComSpec /d /c $command
if($LASTEXITCODE -ne 0){throw 'HX711/core compilation failed'}
& (Join-Path $build 'hx711-test.exe')
if($LASTEXITCODE -ne 0){throw 'HX711 driver tests failed'}
& (Join-Path $build 'scale-core-test.exe')
if($LASTEXITCODE -ne 0){throw 'Scale core tests failed'}
& (Join-Path $build 'hx711-app-test.exe')
if($LASTEXITCODE -ne 0){throw 'App sensor task tests failed'}
