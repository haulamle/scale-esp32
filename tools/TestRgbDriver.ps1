param([string]$DriverSource, [switch]$Upstream)
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
if(!$DriverSource){$DriverSource=Join-Path $project $(if($Upstream){'tests/fixtures/idf_rgb_9bb7aa84.c'}else{'QcmScale/src/board/idf_rgb/esp_lcd_panel_rgb.c'})}
$build=Join-Path $project ('.tools/rgb-driver-test-'+$(if($Upstream){'upstream'}else{'patched'}))
$pythonLauncher=Get-Command py -ErrorAction SilentlyContinue
if(!$pythonLauncher){throw 'Python 3 with the Windows py launcher is required'}
& $pythonLauncher.Source -3 (Join-Path $PSScriptRoot 'prepare_rgb_driver_test.py') $DriverSource $build
if($LASTEXITCODE -ne 0){throw 'Driver extraction failed'}
$vswhere=Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$vs){throw 'MSVC C++ Build Tools required'}
$vcvars=Join-Path $vs 'VC/Auxiliary/Build/vcvars64.bat'
$define=if($Upstream){'/DQCM_UPSTREAM'}else{''}
$command=Join-Path $build 'compile.cmd'
@"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "$build"
cl /nologo /TC /std:c11 /utf-8 /W3 $define /I"$build" /I"$project/QcmScale/src/board/idf_rgb" "$project/tests/rgb_driver_test.c" /Fergb-driver-test.exe
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $command -Encoding ascii
& $env:ComSpec /d /c $command
if($LASTEXITCODE -ne 0){throw 'Driver test compilation failed'}
& (Join-Path $build 'rgb-driver-test.exe')
if($Upstream){if($LASTEXITCODE -ne 7){throw 'Expected upstream failure was not reproduced'};Write-Output 'PASS: unmodified pinned driver reproduces wrong-framebuffer restart.'}
elseif($LASTEXITCODE -ne 0){throw 'Patched driver tests failed'}