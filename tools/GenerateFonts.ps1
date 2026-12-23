# Generated C fonts are committed; normal firmware builds do not run this script.
$ErrorActionPreference = 'Stop'
$fontProjectRoot = Split-Path -Parent $PSScriptRoot
$fontTools = Join-Path $fontProjectRoot '.tools/font-tools'
$fontConverter = Join-Path $fontTools 'node_modules/lv_font_conv/lv_font_conv.js'
if (!(Test-Path -LiteralPath $fontConverter)) {
    & npm.cmd install --prefix $fontTools --cache (Join-Path $fontProjectRoot '.tools/npm-cache') --ignore-scripts --no-audit --no-fund lv_font_conv@1.5.3
    if ($LASTEXITCODE -ne 0) { throw 'Font converter setup failed.' }
}
$outputPath = Join-Path $fontProjectRoot 'QcmScale/src/ui/fonts'
New-Item -ItemType Directory -Force -Path $outputPath | Out-Null
# ASCII, Latin letters, combining marks, and every precomposed Vietnamese vowel.
$ranges = '0x20-0x7E,0xA0-0x17F,0x1A0-0x1A1,0x1AF-0x1B0,0x300-0x36F,0x1EA0-0x1EF9'
Push-Location $fontProjectRoot
try {
    foreach ($fontSize in @(20,24)) {
        $fontName = "qcm_font_vi_$fontSize"
        $fontOutput = "QcmScale/src/ui/fonts/$fontName.c"
        $fontArguments = @($fontConverter, '--font', 'assets/fonts/Arimo-Regular.ttf',
            '--range', $ranges, '--size', "$fontSize", '--bpp', '4', '--format', 'lvgl',
            '--no-compress', '--lv-include', 'lvgl.h', '--lv-font-name', $fontName,
            '--lv-fallback', "lv_font_montserrat_$fontSize", '--output', $fontOutput)
        & node @fontArguments
        if ($LASTEXITCODE -ne 0) { throw "Font generation failed: $fontName" }
        $fontC = [System.IO.File]::ReadAllText((Join-Path $fontProjectRoot $fontOutput))
        $fontC = "// Derived from Arimo; SIL OFL 1.1. See ARIMO-OFL.txt in this directory." + [Environment]::NewLine + $fontC
        [System.IO.File]::WriteAllText((Join-Path $fontProjectRoot $fontOutput), $fontC, (New-Object System.Text.UTF8Encoding($false)))
    }
} finally {
    Pop-Location
}
Copy-Item -LiteralPath (Join-Path $fontProjectRoot 'assets/fonts/ARIMO-OFL.txt') -Destination (Join-Path $outputPath 'ARIMO-OFL.txt') -Force
Write-Output 'Vietnamese fonts generated (LVGL 8, 4 bpp, uncompressed, 20/24 px).'