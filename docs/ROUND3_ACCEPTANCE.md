# Lab Round 3 physical acceptance and manual build handoff

## Wavy02 evidence supplied by Alex, 18 December 2026

Development v2.0.3-61-gcaea854 only. Alex confirmed MD-349 immediately after Radio and instant loading with the current SD library, top-level retro Agenda and appointment creation/display, background MD-349 and Radio, both switching directions, Snowy Night with both sources, sustained playback while rendering and automatic background track progression. Alarm formatting in 12/24-hour modes and AM/PM transitions during setup passed. Release version, Phosphor System, night dim, battery cold boot and dim retention passed. Classic accepted as-is. Full animated KIDD observed in preview and cold boot, too fast. Earlier incomplete boot was inconsistent and remains unexplained. Device name was visible with no editor in ordinary settings.

## Candidate 0109cf5

Host checks only. See DEVNOTES §42. Golden Master approval remains open. Keep §41 rollback archives and matching source caea854. No change to provisioning or deployment authorization.

- PA-R3-02. Time preview and actual boot from first visible frame. Expect a two-second sweep, three-second MD-349 deck and three seconds of skull, KIDD and optional personalized greeting. Check skip without click-through and alarm/timer priority in each phase. Check greeting off, maximum name, static, System, Classic and None.
- PA-R3-03. With Wi-Fi disabled use Settings → Device Name → Edit, change the name and Save. Check cancel, empty rejection, 31 characters, normalization, immediate preview and retention across restart. Confirm unrelated settings, timezone, weather and profiles are unchanged. During playback verify no forced restart, interruption or reconnect.
- On a trusted LAN open /settings, send a name and within two minutes open Settings → Device Name → Review LAN. Check the actual draft before tapping Save. Reload the page to verify. Test expiration before review, rejected input, cancel, competing proposals and missing X-Phosphor header. A later proposal can replace a pending one but cannot modify an open draft. LAN HTTP is unencrypted. DHCP hostname and mDNS keep the boot name through reconnects until manual restart. Verify About and the new address then.
- Both builds, archive checks, candidate Wavy02 tests, protected physical acceptance and remaining §§38–41 security, recovery and runtime checks are outstanding. Defer Agenda minimum readable size, scrolling long titles and better on-device creation/editing.

## Manual commands for Alex

Use one Windows PowerShell 5.1 session. Check untracked inputs first. Paste the block once. Protected runs first so development remains active. Each build is verified and archived before the next overwrites build/. Review the reported measurements against §41. Stop on errors. Keep logs and archives local. For a targeted retry preserve failed logs and partial directories under unused names, then call only the affected function invocation in that session. No target is supplied.

```powershell
Set-Location 'C:\Users\lexko\repos\phosphor'
$ErrorActionPreference = 'Stop'
$revision = git rev-parse HEAD
$short = git rev-parse --short HEAD
if (!$revision -or !$short -or (git branch --show-current) -ne 'christmas-2026' -or
    (git status --porcelain --untracked-files=no) -or $env:PHOSPHOR_VERSION) {
    throw 'Check branch, tracked changes and PHOSPHOR_VERSION'
}
git diff --exit-code 0109cf5 HEAD -- firmware libraries tools assets build.ps1
if ($LASTEXITCODE) { throw 'Candidate inputs changed since 0109cf5' }
$review = "phosphor-pa-r3-$short-review.diff"
if (Test-Path $review) { throw "Preserve $review before repeating" }
git diff --binary "--output=$review" 7de92ca $revision
if ($LASTEXITCODE) { throw 'Review diff failed' }

function Invoke-PhosphorCandidate([ValidateSet('development','protected')]$Mode) {
    $dir = ".git\round3-pa-$Mode-$short"
    $log = "$dir.log"
    if (Test-Path $dir) { throw "Archive already exists: $dir" }
    $flags = @('-SkipLibraryInstall')
    if ($Mode -eq 'protected') { $flags += @('-ProtectedKey','0') }
    if (Test-Path $log) { throw "Preserve the previous log before retrying: $log" }
    Write-Host "Building $Mode. Log $log"
    $ErrorActionPreference = 'Continue'
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1 @flags *> $log
    $code = $LASTEXITCODE
    $ErrorActionPreference = 'Stop'
    if ($code -ne 0) {
        Get-Content $log -Tail 30
        throw "$Mode build failed. Inspect $log and build\compile.log"
    }
    if ((git rev-parse HEAD) -ne $revision -or (git status --porcelain --untracked-files=no)) {
        throw 'Checkout changed during build'
    }
    $options = Get-Content build\build.options.json -Raw
    if (($options.Contains('PHOSPHOR_REQUIRE_PROTECTED_NVS') -ne ($Mode -eq 'protected')) -or
        ($Mode -eq 'protected' -and !$options.Contains('PHOSPHOR_HMAC_ID=0'))) {
        throw 'Wrong storage flags'
    }
    python tools/check_artifacts.py
    if ($LASTEXITCODE) { throw 'Package or crash privacy check failed' }
    python tools/check_storage_elf.py
    if ($LASTEXITCODE) { throw 'ELF check failed' }
    Select-String -Path $log -Pattern 'Build complete|duration|Compilation.*[0-9] s|warning:|error:'
    Select-String -Path build\compile.log -Pattern '^Sketch uses |^Global variables use |warning:|error:'
    $app = (Get-Item build\firmware.ino.bin).Length
    $assets = (Get-Item build\assets.bin).Length
    $ram = Select-String -Path build\compile.log -Pattern '^Global variables use (\d+) bytes' | Select-Object -Last 1
    if (!$ram) { throw 'Missing static RAM summary' }
    $bytes = [int]$ram.Matches[0].Groups[1].Value
    [pscustomobject]@{Mode=$Mode; AppBytes=$app; OtaFreeBytes=4718592-$app; StaticRamBytes=$bytes; AssetBytes=$assets} | Format-List
    if ($app -ge 3774873 -or $bytes -ge 212992 -or $assets -ge 5033164) { throw 'Review resource thresholds before continuing' }

    New-Item -ItemType Directory -Path $dir | Out-Null
    $files = 'assets.bin','boot_app0.bin','build.options.json','compile.log','firmware.ino.bin',
        'firmware.ino.bootloader.bin','firmware.ino.elf','firmware.ino.map','firmware.ino.merged.bin',
        'firmware.ino.partitions.bin','flash_args','partitions.csv','phosphor-full.bin','sdkconfig'
    foreach ($file in $files) {
        Copy-Item -LiteralPath "build\$file" -Destination $dir
        if ((Get-FileHash "build\$file").Hash -ne (Get-FileHash "$dir\$file").Hash) { throw $file }
    }
    Copy-Item build.ps1 $dir
    "$revision $Mode $($flags -join ' ')" | Set-Content "$dir\provenance.txt" -Encoding ASCII
    git archive --format=zip "--output=$dir\source.zip" $revision
    if ($LASTEXITCODE) { throw 'Source archive failed' }
    python -c "import sys,zipfile; z=zipfile.ZipFile(sys.argv[1]); sys.exit(z.comment.decode()!=sys.argv[2] or z.testzip()!=None)" "$dir\source.zip" $revision
    if ($LASTEXITCODE) { throw 'ZIP revision or integrity check failed' }
    $entries = @(Get-ChildItem $dir -File | Sort-Object Name | ForEach-Object {
        '{0} {1}' -f (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash,$_.Name
    })
    if ($entries.Count -ne 17) { throw 'Unexpected archive contents' }
    $entries | Set-Content "$dir\SHA256SUMS" -Encoding ASCII
    foreach ($line in Get-Content "$dir\SHA256SUMS") {
        $hash,$file = $line -split ' ',2
        if ((Get-FileHash -LiteralPath "$dir\$file" -Algorithm SHA256).Hash -ne $hash) { throw $file }
    }
    Write-Host "Verified $dir"
}
Invoke-PhosphorCandidate protected
Invoke-PhosphorCandidate development
```

For errors or summaries in the same session use

```powershell
Select-String -Path ".git\round3-pa-*-$short.log",build\compile.log -Pattern 'error:|failed|warning:|^Sketch uses |^Global variables use |Build duration' | Select-Object -Last 30
Get-Content ".git\round3-pa-*-$short\SHA256SUMS"
```
