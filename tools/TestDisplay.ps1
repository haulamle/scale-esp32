$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$build=Join-Path $project '.tools/display-test-build'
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
cl /nologo /std:c++17 /EHsc /utf-8 /W4 /I"$project/tests/display-stubs" "$project/QcmScale/src/board/RgbFrameSync.cpp" "$project/tests/display_sync_test.cpp" /Fedisplay-test.exe
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $command -Encoding ascii
& $env:ComSpec /d /c $command
if($LASTEXITCODE -ne 0){throw 'Display sync compilation failed'}
& (Join-Path $build 'display-test.exe')
if($LASTEXITCODE -ne 0){throw 'Display sync tests failed'}
