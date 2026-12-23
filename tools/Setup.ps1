. "$PSScriptRoot/Common.ps1"
$ToolsDir = Join-Path $ProjectRoot '.tools'
New-Item -ItemType Directory -Force -Path $ToolsDir | Out-Null
if (!(Test-Path -LiteralPath $Cli)) {
    $archive = Join-Path $ToolsDir 'arduino-cli.zip'
    & curl.exe --fail --location --silent --show-error 'https://downloads.arduino.cc/arduino-cli/arduino-cli_1.6.1_Windows_64bit.zip' --output $archive
    if ($LASTEXITCODE -ne 0) { throw 'Arduino CLI download failed' }
    Expand-Archive -LiteralPath $archive -DestinationPath (Split-Path -Parent $Cli) -Force
}
$base = $ProjectRoot.Replace('\', '/')
@"
board_manager:
  additional_urls:
    - https://espressif.github.io/arduino-esp32/package_esp32_index.json
directories:
  data: $base/.tools/data
  downloads: $base/.tools/downloads
  user: $base/.tools/user
"@ | Set-Content -LiteralPath $CliConfig -Encoding utf8
Invoke-Arduino core update-index
Invoke-Arduino core install 'esp32:esp32@3.3.5'
Invoke-Arduino lib install 'lvgl@8.4.0'
Invoke-Arduino lib install 'WebSockets@2.7.2'
Write-Output 'Ready. Copy QcmScale/config.example.h to config.h to configure Wi-Fi and API.'
