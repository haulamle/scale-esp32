param(
    [Parameter(Mandatory=$true)][string]$Port,
    [ValidateSet(115200,230400,460800)][int]$BaudRate=115200,
    [switch]$NoStub
)
. "$PSScriptRoot/Common.ps1"
if ($Fqbn -notlike '*PartitionScheme=app3M_fat9M_16MB*') {throw 'Recheck CSV partition offsets for this board profile'}
$folder=Join-Path $ProjectRoot ('csv-backups/'+[DateTime]::UtcNow.ToString('yyyyMMddTHHmmssZ')+'-'+[Guid]::NewGuid().ToString('N').Substring(0,8))
$files=Join-Path $folder 'files'
New-Item -ItemType Directory -Force -Path $files | Out-Null
$image=Join-Path $folder 'ffat-littlefs.bin'
$esptool=Join-Path $ProjectRoot '.tools/data/packages/esp32/tools/esptool_py/5.1.0/esptool.exe'
$mkfs=Join-Path $ProjectRoot '.tools/data/packages/esp32/tools/mklittlefs/4.0.2-db0513a/mklittlefs.exe'
$arguments=@('--chip','esp32s3','--port',$Port,'--baud',"$BaudRate")
if ($NoStub) {$arguments+='--no-stub'}
$arguments+=@('read-flash','0x610000','0x9E0000',$image)
Write-Output 'Read-only backup: stop weighing, enter BOOT download mode, close Serial Monitor.'
& $esptool @arguments
if ($LASTEXITCODE -ne 0) {throw 'Flash read failed; nothing erased or written to the board.'}
if ((Get-Item -LiteralPath $image).Length -ne 0x9E0000) {throw 'Incomplete partition image'}
# This Windows mklittlefs release prefixes unpack paths with "./"; use relative paths.
Push-Location -LiteralPath $folder
try {
    & $mkfs -u files -b 4096 -p 256 -s 10354688 ffat-littlefs.bin
    $unpackExit=$LASTEXITCODE
} finally {Pop-Location}
if ($LASTEXITCODE -ne 0) {throw 'LittleFS unpack failed; the original flash image is retained.'}
& "$PSScriptRoot/ExportCsv.ps1" -CsvFolder $files
Write-Output "Backup saved to $folder. Press RESET to resume the scale."