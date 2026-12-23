param(
    [Parameter(Mandatory=$true)][string]$CsvFolder,
    [string]$OutputFolder
)
$ErrorActionPreference='Stop'
if (!(Test-Path -LiteralPath $CsvFolder -PathType Container)) {throw 'CSV folder not found'}
if (!$OutputFolder) {$OutputFolder=Join-Path $CsvFolder 'export'}
New-Item -ItemType Directory -Force -Path $OutputFolder | Out-Null
$catalog=Join-Path $CsvFolder 'catalog.csv'
if (Test-Path -LiteralPath $catalog) {
    $rows=Import-Csv -LiteralPath $catalog -Header type,a,b,c,d,e,f,g,h,i -Encoding UTF8
    $rows | Where-Object type -eq 'program' | ForEach-Object {
        [pscustomobject]@{ProgramID=$_.a;Name=$_.b;Status=$_.c}
    } | Export-Csv -LiteralPath (Join-Path $OutputFolder 'process.csv') -NoTypeInformation -Encoding UTF8
    $products=@($rows | Where-Object type -eq 'product')
    $products | ForEach-Object {
        [pscustomobject]@{ID=$_.a;ProductCode=$_.b;Product=$_.c;StageID=$_.d;Stage=$_.e}
    } | Export-Csv -LiteralPath (Join-Path $OutputFolder 'products.csv') -NoTypeInformation -Encoding UTF8
    $rows | Where-Object type -eq 'size' | ForEach-Object {
        $sizeRow=$_
        $product=$products | Where-Object {$_.b -eq $sizeRow.a -and $_.d -eq $sizeRow.b} | Select-Object -First 1
        [pscustomobject]@{ID=$product.a;ProductCode=$_.a;StageID=$_.b;Code=$_.c;Name=$_.d;LinkCode=$_.e;Color=$_.f;MinValue=$_.g;MaxValue=$_.h;IsInput=$_.i}
    } | Export-Csv -LiteralPath (Join-Path $OutputFolder 'size.csv') -NoTypeInformation -Encoding UTF8
    $rows | Where-Object type -eq 'worker' | ForEach-Object {
        [pscustomobject]@{RFID=$_.a;Name=$_.b;CardType=$(if($_.c){'sub'}else{'main'});ParentRFID=$_.c;SizeLinkCode=$_.d}
    } | Export-Csv -LiteralPath (Join-Path $OutputFolder 'staff.csv') -NoTypeInformation -Encoding UTF8
    $rows | Where-Object type -eq 'rule' | ForEach-Object {
        [pscustomobject]@{RuleName=$_.a;Value=$_.b}
    } | Export-Csv -LiteralPath (Join-Path $OutputFolder 'validation.csv') -NoTypeInformation -Encoding UTF8
}
$latest=[ordered]@{}
$files=@(Get-ChildItem -LiteralPath $CsvFolder -Filter 'archive-*.csv' -File | Sort-Object Name)
$active=Join-Path $CsvFolder 'records.csv'
if (Test-Path -LiteralPath $active) {$files+=Get-Item -LiteralPath $active}
foreach($file in $files) {
    Import-Csv -LiteralPath $file.FullName -Encoding UTF8 | ForEach-Object {
        if ($_.id -and $_.state -and $_.program_id -and $_.weight -and $_.stage_id) {
            $latest[$_.id]=$_
        }
    }
}
if ($latest.Count) {
    $latest.Values | Export-Csv -LiteralPath (Join-Path $OutputFolder 'data.csv') -NoTypeInformation -Encoding UTF8
    $latest.Values | Where-Object state -ne 'sent' |
        Export-Csv -LiteralPath (Join-Path $OutputFolder 'offline.csv') -NoTypeInformation -Encoding UTF8
}
Write-Output ("Exported {0} transactions to {1}" -f $latest.Count,$OutputFolder)