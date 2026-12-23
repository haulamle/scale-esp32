param([string]$Compiler = 'gcc')
$ErrorActionPreference = 'Stop'
$fontProjectRoot = Split-Path -Parent $PSScriptRoot
$lvglPath = Join-Path $fontProjectRoot '.tools/user/libraries/lvgl'
$fontPath = Join-Path $fontProjectRoot 'QcmScale/src/ui/fonts'
$testBuild = Join-Path $fontProjectRoot 'build/native'
New-Item -ItemType Directory -Force -Path $testBuild | Out-Null
$fontTestBinary = Join-Path $testBuild 'vi-fonts-test.exe'
$fontTestArgs = @('-std=c11', '-Wall', '-Wextra', '-DLV_CONF_INCLUDE_SIMPLE',
    '-I', (Join-Path $fontProjectRoot 'QcmScale'), '-I', $lvglPath, '-I', $fontPath,
    (Join-Path $fontProjectRoot 'tests/vi_fonts_test.c'),
    (Join-Path $fontPath 'qcm_font_vi_20.c'),
    (Join-Path $fontPath 'qcm_font_vi_24.c'),
    (Join-Path $lvglPath 'src/font/lv_font.c'),
    (Join-Path $lvglPath 'src/font/lv_font_fmt_txt.c'),
    (Join-Path $lvglPath 'src/font/lv_font_montserrat_20.c'),
    (Join-Path $lvglPath 'src/font/lv_font_montserrat_24.c'),
    (Join-Path $lvglPath 'src/misc/lv_utils.c'), '-o', $fontTestBinary)
& $Compiler @fontTestArgs
if ($LASTEXITCODE -ne 0) { throw 'Font test compilation failed.' }
& $fontTestBinary
if ($LASTEXITCODE -ne 0) { throw 'Font checks failed.' }