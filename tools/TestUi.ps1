$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$build = Join-Path $project '.tools/ui-test-build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
$lvgl = Join-Path $project '.tools/user/libraries/lvgl'
$vswhere = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Microsoft Visual Studio/Installer/vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {throw 'MSVC C++ Build Tools required'}
$argsFile = Join-Path $build 'sources.rsp'
$lines = @('/nologo','/EHsc','/std:c++17','/utf-8','/D_CRT_SECURE_NO_WARNINGS','/DNOMINMAX','/DLV_CONF_INCLUDE_SIMPLE')
$lines += '/I"' + (Join-Path $project 'tests/ui-stubs') + '"'
$lines += '/I"' + (Join-Path $project 'QcmScale') + '"'
$lines += '/I"' + $lvgl + '"'
$lines += '"' + (Join-Path $project 'tests/ui_preview.cpp') + '"'
$lines += '"' + (Join-Path $project 'QcmScale/src/ui/ScaleUi.cpp') + '"'


$cSources=@(Get-ChildItem (Join-Path $lvgl 'src') -Recurse -Filter '*.c' -File)
$cSources+=Get-ChildItem (Join-Path $project 'QcmScale/src/ui/fonts') -Filter '*.c' -File
$cSources+=Get-ChildItem (Join-Path $project 'QcmScale/src/ui/assets') -Filter '*.c' -File
$configTime=(Get-Item (Join-Path $project 'QcmScale/lv_conf.h')).LastWriteTimeUtc
foreach ($file in $cSources) {
    $obj=Join-Path $build ($file.BaseName+'.obj')
    if ((Test-Path -LiteralPath $obj) -and (Get-Item -LiteralPath $obj).LastWriteTimeUtc -ge $file.LastWriteTimeUtc -and (Get-Item -LiteralPath $obj).LastWriteTimeUtc -ge $configTime) {
        $lines+='"'+$obj+'"'
    } else {$lines+='"'+$file.FullName+'"'}
}
$lines += '/Feui-preview.exe'
$lines | Set-Content -LiteralPath $argsFile -Encoding ascii
$vcvars = Join-Path $vs 'VC/Auxiliary/Build/vcvars64.bat'
$cmd = Join-Path $build 'compile.cmd'
@"
@echo off
call "$vcvars" >nul
if errorlevel 1 exit /b 1
cd /d "$build"
cl @"$argsFile"
exit /b %errorlevel%
"@ | Set-Content -LiteralPath $cmd -Encoding ascii
& $env:ComSpec /d /c $cmd
if ($LASTEXITCODE -ne 0) {throw 'UI compilation failed'}
$output = Join-Path $project 'artifacts/ui'
& (Join-Path $build 'ui-preview.exe') $output
if ($LASTEXITCODE -ne 0) {throw 'UI preview failed'}
Add-Type -AssemblyName System.Drawing
Get-ChildItem -LiteralPath $output -Filter '*.bmp' -File | ForEach-Object {
    $image = [Drawing.Image]::FromFile($_.FullName)
    try {$image.Save([IO.Path]::ChangeExtension($_.FullName,'.png'),[Drawing.Imaging.ImageFormat]::Png)}
    finally {$image.Dispose()}
}
$directOutput=Join-Path $project ".tools/ui-direct-mode"
& (Join-Path $build "ui-preview.exe") $directOutput --direct
if($LASTEXITCODE -ne 0){throw "UI double-buffer direct-mode tests failed"}
