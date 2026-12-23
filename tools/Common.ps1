$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$Cli = Join-Path $ProjectRoot '.tools/cli/arduino-cli.exe'
$CliConfig = Join-Path $ProjectRoot '.tools/arduino-cli.yaml'
$Sketch = Join-Path $ProjectRoot 'QcmScale'
$BuildPath = Join-Path $ProjectRoot 'build'
$Fqbn = 'esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB,CDCOnBoot=cdc,USBMode=hwcdc,DebugLevel=none'

function Invoke-Arduino {
    # Windows PowerShell 5 treats native stderr warnings as ErrorRecords.
    $previousPreference = $ErrorActionPreference
    try {
        $ErrorActionPreference = 'Continue'
        & $Cli @args --config-file $CliConfig 2>&1 | ForEach-Object { $_.ToString() }
        $exitCode = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $previousPreference
    }
    if ($exitCode -ne 0) { throw "Arduino CLI failed (exit $exitCode)" }
}
