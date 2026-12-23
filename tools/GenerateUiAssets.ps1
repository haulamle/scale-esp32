# Generated LVGL sources are included in the project. Run only to regenerate UI assets.
$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$font=Join-Path $project 'assets/fonts/Arimo-Bold.ttf'
if(!(Test-Path -LiteralPath $font)){throw 'Arimo-Bold.ttf is required in assets/fonts'}
$converter=Join-Path $project '.tools/font-tools/node_modules/lv_font_conv/lv_font_conv.js'
if(!(Test-Path -LiteralPath $converter)){throw 'Run tools/GenerateFonts.ps1 to set up lv_font_conv first'}
$specs=@(
    @{Name='qcm_font_vi_bold_16';Size=16;Selector='--range';Characters='0x20-0x7E,0xA0-0x17F,0x1A0-0x1A1,0x1AF-0x1B0,0x300-0x36F,0x1EA0-0x1EF9'},
    @{Name='qcm_font_vi_bold_18';Size=18;Selector='--range';Characters='0x20-0x7E,0xA0-0x17F,0x1A0-0x1A1,0x1AF-0x1B0,0x300-0x36F,0x1EA0-0x1EF9'},
    @{Name='qcm_font_vi_bold_20';Size=20;Selector='--range';Characters='0x20-0x7E,0xA0-0x17F,0x1A0-0x1A1,0x1AF-0x1B0,0x300-0x36F,0x1EA0-0x1EF9'},
    @{Name='qcm_font_vi_bold_24';Size=24;Selector='--range';Characters='0x20-0x7E,0xA0-0x17F,0x1A0-0x1A1,0x1AF-0x1B0,0x300-0x36F,0x1EA0-0x1EF9'},
    @{Name='qcm_font_vi_bold_32';Size=32;Selector='--range';Characters='0x20-0x7E,0xA0-0x17F,0x1A0-0x1A1,0x1AF-0x1B0,0x300-0x36F,0x1EA0-0x1EF9'},
    @{Name='qcm_font_vi_bold_52';Size=52;Selector='--range';Characters='0x20-0x7E,0xA0-0x17F,0x1A0-0x1A1,0x1AF-0x1B0,0x300-0x36F,0x1EA0-0x1EF9'},
    @{Name='qcm_font_weight_224';Size=224;Selector='--symbols';Characters='0123456789.-'},
    @{Name='qcm_font_weight_128';Size=128;Selector='--symbols';Characters='0123456789.-'},
    @{Name='qcm_font_unit_88';Size=88;Selector='--symbols';Characters='Kg'}
)
foreach($spec in $specs){
    $target=Join-Path $project ('QcmScale/src/ui/fonts/'+$spec.Name+'.c')
    $sourceArgs=@('--font',$font,$spec.Selector,$spec.Characters)
    if($spec.Name -like 'qcm_font_weight_*'){
        # The reference has a stem-only 1 and a square decimal point.
        # Combine the OFL Noto Sans 1 with Arimo's other numeric glyphs.
        $sourceArgs=@('--font',$font,'--symbols','023456789.-','--font',(Join-Path $project 'assets/fonts/NotoSans-Bold.ttf'),'--symbols','1')
    }
    & node $converter @sourceArgs --size $spec.Size --bpp 4 --format lvgl --no-compress --lv-include lvgl.h --lv-font-name $spec.Name --lv-fallback lv_font_montserrat_20 --output $target
    if($LASTEXITCODE -ne 0){throw ('Font generation failed: '+$spec.Name)}
}
foreach($size in @(16,18,32)){
    $name="qcm_font_vi_$size"
    & node $converter --font (Join-Path $project 'assets/fonts/Arimo-Regular.ttf') --range '0x20-0x7E,0xA0-0x17F,0x1A0-0x1A1,0x1AF-0x1B0,0x300-0x36F,0x1EA0-0x1EF9' --size $size --bpp 4 --format lvgl --no-compress --lv-include lvgl.h --lv-font-name $name --lv-fallback lv_font_montserrat_20 --output (Join-Path $project "QcmScale/src/ui/fonts/$name.c")
    if($LASTEXITCODE -ne 0){throw "Font generation failed: $name"}
}
Add-Type -AssemblyName System.Drawing
$assets=Join-Path $project 'QcmScale/src/ui/assets'
New-Item -ItemType Directory -Force -Path $assets | Out-Null
$source=[Drawing.Image]::FromFile((Join-Path $project 'assets/qcm-logo.png'))
$bitmap=[Drawing.Bitmap]::new($source.Width,$source.Height)
$graphics=[Drawing.Graphics]::FromImage($bitmap)
try{
    $graphics.Clear([Drawing.Color]::White);$graphics.DrawImageUnscaled($source,0,0)
    $builder=[Text.StringBuilder]::new()
    [void]$builder.AppendLine('#include "lvgl.h"')
    [void]$builder.AppendLine('static const uint8_t qcm_logo_pixels[]={')
    for($y=0;$y -lt $bitmap.Height;$y++){
        for($x=0;$x -lt $bitmap.Width;$x++){
            $pixel=$bitmap.GetPixel($x,$y)
            # Cast bytes BEFORE shifting; shifting a byte truncates high bits in PowerShell.
            $value=((([int]$pixel.R -shr 3) -shl 11) -bor (([int]$pixel.G -shr 2) -shl 5) -bor ([int]$pixel.B -shr 3))
            [void]$builder.Append(('0x{0:x2},0x{1:x2},' -f ($value -band 255),($value -shr 8)))
        }
        [void]$builder.AppendLine()
    }
    [void]$builder.AppendLine('};')
    $descriptor='const lv_img_dsc_t qcm_logo={{LV_IMG_CF_TRUE_COLOR,0,0,'+$bitmap.Width+','+$bitmap.Height+'},sizeof(qcm_logo_pixels),qcm_logo_pixels};'
    [void]$builder.AppendLine($descriptor)
    [IO.File]::WriteAllText((Join-Path $assets 'QcmLogo.c'),$builder.ToString(),[Text.UTF8Encoding]::new($false))
}finally{$graphics.Dispose();$bitmap.Dispose();$source.Dispose()}
Write-Output 'Generated Arimo UI fonts and QCM logo in RGB565.'
