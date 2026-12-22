# Run in a disposable Windows 11 x64 VM as an ordinary user. No Python required.
param([Parameter(Mandatory=$true)][string]$Archive)
$ErrorActionPreference = 'Stop'
$Expected = '715F0AC52D2CE8124795FA9D88361A163D20F9894EC47893AC8113083DDFFCE5'
if ((Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash -ne $Expected) {
    throw 'Expected the reviewed FT-06B Windows practice ZIP.'
}
$Destination = Join-Path $env:TEMP ('PST test ' + [guid]::NewGuid().ToString('N'))
if (Test-Path -LiteralPath $Destination) { throw 'Output collision.' }
Expand-Archive -LiteralPath $Archive -DestinationPath $Destination
$Root = Join-Path $Destination 'PST'
$Listing = Get-Content -LiteralPath (Join-Path $Root 'SHA256SUMS.txt') -Encoding UTF8
if ($Listing.Count -ne 1005) { throw 'Unexpected inventory size.' }
foreach ($Line in $Listing) {
    $Hash, $Relative = $Line -split '  ', 2
    if ((Get-FileHash -LiteralPath (Join-Path $Root $Relative) -Algorithm SHA256).Hash -ne $Hash) {
        throw 'File integrity check failed.'
    }
}
$OriginalPath = $env:Path
try {
    $env:Path = Join-Path $env:SystemRoot 'System32'
    $Result = & (Join-Path $Root 'PST.exe') --self-test
    if ($LASTEXITCODE -ne 0 -or $Result -notmatch '^PASS ') { throw 'Practice self-test failed.' }
    Write-Output $Result
    Write-Output "Verified $($Listing.Count) files. Extracted practice copy retained in $Root"
} finally {
    $env:Path = $OriginalPath
}
