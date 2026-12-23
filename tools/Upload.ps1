param(
    [Parameter(Mandatory = $true)][string]$Port,
    [ValidateSet(9600, 57600, 115200, 230400, 460800, 921600)]
    [int]$BaudRate = 115200,
    [switch]$NoStub
)
. "$PSScriptRoot/Common.ps1"
if (!(Test-Path -LiteralPath (Join-Path $BuildPath 'release/QcmScale.ino.bin'))) {
    throw 'Run tools/Build.ps1 first.'
}
# Call only when the intended board is connected and the user requests flashing.
$uploadArguments = @('upload', '--fqbn', $Fqbn, '--port', $Port,
    '--upload-property', "upload.speed=$BaudRate",
    '--input-dir', (Join-Path $BuildPath 'release'))
if ($NoStub) {
    # Use the chip's ROM loader if the RAM flasher stub cannot start reliably.
    $uploadArguments += @('--upload-property', 'upload.flags=--no-stub')
}
$uploadArguments += $Sketch
Write-Output "Uploading to $Port at $BaudRate baud (NoStub=$NoStub)"
Invoke-Arduino @uploadArguments
