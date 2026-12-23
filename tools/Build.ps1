param([switch]$Clean)
. "$PSScriptRoot/Common.ps1"
if (!(Test-Path -LiteralPath $Cli)) { throw 'Run tools/Setup.ps1 first.' }
$includeFlag = '-DLV_CONF_INCLUDE_SIMPLE -I"' + $Sketch.Replace('\', '/') + '"'
$arguments = @('compile', '--fqbn', $Fqbn, '--build-path', $BuildPath,
    '--warnings', 'default',
    '--build-property', "compiler.c.extra_flags=$includeFlag",
    '--build-property', "compiler.cpp.extra_flags=$includeFlag")
if ($Clean) { $arguments += '--clean' }
$arguments += $Sketch
# Arduino CLI may clean the entire build directory; keep binaries outside it.
$previousRelease = Join-Path $BuildPath 'release'
if (Test-Path -LiteralPath $previousRelease) {
    $backupName = 'before-build-' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfffZ')
    $backupPath = Join-Path (Join-Path $ProjectRoot '.firmware-backups') $backupName
    New-Item -ItemType Directory -Force -Path $backupPath | Out-Null
    Get-ChildItem -LiteralPath $previousRelease -File |
        Where-Object { $_.Extension -eq '.bin' -or $_.Name -in @('partitions.csv','flash_args','build.options.json') } |
        Copy-Item -Destination $backupPath -Force
    Write-Output "Previous firmware backed up to $backupPath"
}
Invoke-Arduino @arguments

# Export locally: stock Arduino ESP32 3.3.5 savehex hooks assume the IDE's output
# directory and fail when Arduino CLI --output-dir points elsewhere on Windows.
$release = Join-Path $BuildPath 'release'
New-Item -ItemType Directory -Force -Path $release | Out-Null
Get-ChildItem -LiteralPath $BuildPath -Filter 'QcmScale.ino.*' -File | Copy-Item -Destination $release -Force
foreach ($name in @('partitions.csv', 'sdkconfig', 'flash_args', 'build.options.json')) {
    Copy-Item -LiteralPath (Join-Path $BuildPath $name) -Destination $release -Force
}
$bootApp = Join-Path $ProjectRoot '.tools/data/packages/esp32/hardware/esp32/3.3.5/tools/partitions/boot_app0.bin'
Copy-Item -LiteralPath $bootApp -Destination $release -Force
Write-Output "Firmware exported to $release"