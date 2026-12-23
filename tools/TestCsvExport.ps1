$ErrorActionPreference='Stop'
$project=Split-Path -Parent $PSScriptRoot
$run=Get-ChildItem (Join-Path $project '.tools/native-test-build') -Directory -Filter 'run-*' |
    Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
if (!$run) {throw 'Run TestBusiness.ps1 first'}
$source=Join-Path $run.FullName 'rollover'
& "$PSScriptRoot/ExportCsv.ps1" -CsvFolder $source
$export=Join-Path $source 'export'
$data=@(Import-Csv (Join-Path $export 'data.csv') -Encoding UTF8)
$staff=@(Import-Csv (Join-Path $export 'staff.csv') -Encoding UTF8)
$size=@(Import-Csv (Join-Path $export 'size.csv') -Encoding UTF8)
if ($data.Count -ne 2001) {throw "Expected 2001 unique journal+archive records, got $($data.Count)"}
if (@($data | Where-Object id -eq 'after-reset').Count -ne 1) {throw 'Recovered record missing'}
if ($staff.Count -ne 2 -or $staff[1].ParentRFID -ne '000123') {throw 'Main/sub card export mismatch'}
if ($size.Count -ne 1 -or $size[0].LinkCode -ne 'link-l') {throw 'Size link export mismatch'}
Write-Output 'PASS: UTF-8 CSV export, main/sub cards, size links and 2001 unique journal/archive records.'