#requires -Version 5.1
<#
.SYNOPSIS
    Native Windows build of Phosphor, based on upstream build.sh.
.EXAMPLE
    .\build.ps1
.EXAMPLE
    .\build.ps1 -Port COM3
.EXAMPLE
    .\build.ps1 -Target phosphor-1a2b.local
.EXAMPLE
    .\build.ps1 -SkipLibraryInstall -VerboseBuild -Jobs 8
.EXAMPLE
    .\build.ps1 -SkipLibraryInstall -Clean
.NOTES
    Requires Arduino CLI, ESP32 Arduino core 3.3.12 and Python 3.
    USB asset flashing and the optional merge fallback require python -m esptool.
    OTA requires curl.exe and a matching OTA_TOKEN in firmware/secrets.h.
    The default action compiles only; it never flashes a device.
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [Alias('Port')]
    [string]$Target = '',

    [switch]$SkipLibraryInstall,

    [string]$LocalStartupGifs = '',

    [ValidateRange(0,5)]
    [int]$ProtectedKey,

    [switch]$VerboseBuild,

    [ValidateRange(0, 2147483647)]
    [int]$Jobs = 0,

    [switch]$Clean
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/tools/CompilerLog.ps1"

function Start-BuildStage {
    param([string]$Name)
    Write-Host ('[{0:HH:mm:ss}] {1} ...' -f (Get-Date), $Name)
    return [System.Diagnostics.Stopwatch]::StartNew()
}

function Complete-BuildStage {
    param([string]$Name, [System.Diagnostics.Stopwatch]$Timer)
    $Timer.Stop()
    Write-Host ('[{0:HH:mm:ss}] {1} complete ({2:c})' -f (Get-Date), $Name, $Timer.Elapsed)
}

# Use Windows command-line quoting explicitly. PowerShell 5.1's native
# argument marshalling otherwise removes embedded quotes from FW_VERSION.
function ConvertTo-WindowsArgument {
    param([AllowEmptyString()][string]$Value)
    $escaped = [regex]::Replace($Value, '(\\*)"', {
        param($m)
        $m.Groups[1].Value + $m.Groups[1].Value + '\"'
    })
    $escaped = [regex]::Replace($escaped, '(\\+)$', {
        param($m)
        $m.Value + $m.Value
    })
    return '"' + $escaped + '"'
}

function Invoke-Native {
    param(
        [Parameter(Mandatory = $true)][string]$Program,
        [string[]]$Arguments = @(),
        [switch]$Capture,
        [string]$LogPath = ''
    )
    $command = Get-Command -Name $Program -CommandType Application -ErrorAction Stop | Select-Object -First 1
    $info = New-Object System.Diagnostics.ProcessStartInfo
    $info.FileName = $command.Source
    $info.Arguments = (($Arguments | ForEach-Object { ConvertTo-WindowsArgument $_ }) -join ' ')
    $info.WorkingDirectory = (Get-Location).ProviderPath
    $info.UseShellExecute = $false
    $logging = -not [string]::IsNullOrWhiteSpace($LogPath)
    if ($logging -and $Capture) { throw 'Capture and LogPath are mutually exclusive.' }
    $info.RedirectStandardOutput = $Capture.IsPresent -or $logging
    $info.RedirectStandardError = $logging
    $writer = $null
    $process = $null
    try {
        if ($logging) {
            $writer = [IO.File]::Open($LogPath, 'Create', 'ReadWrite', 'Read')
            Write-CompilerLine $writer ('Compilation started: {0:yyyy-MM-dd HH:mm:ss}' -f (Get-Date))
        }
        $process = [System.Diagnostics.Process]::Start($info)
        if ($Capture) { $output = $process.StandardOutput.ReadToEnd() }
        if ($logging) {
            # Drain both pipes concurrently. Reading one pipe to EOF first can
            # deadlock when the compiler fills the other pipe. Avoid PS event
            # callbacks on worker threads (no guaranteed runspace in PS 5.1).
            $outTask = $process.StandardOutput.ReadLineAsync()
            $errTask = $process.StandardError.ReadLineAsync()
            $heartbeat = [System.Diagnostics.Stopwatch]::StartNew()
            $compileTimer = [System.Diagnostics.Stopwatch]::StartNew()
            while ($null -ne $outTask -or $null -ne $errTask) {
                $activity = $false
                if ($null -ne $outTask -and $outTask.IsCompleted) {
                    $line = $outTask.GetAwaiter().GetResult()
                    if ($null -eq $line) { $outTask = $null }
                    else {
                        Write-CompilerLine $writer $line
                        Write-Host $line
                        $outTask = $process.StandardOutput.ReadLineAsync()
                    }
                    $activity = $true
                }
                if ($null -ne $errTask -and $errTask.IsCompleted) {
                    $line = $errTask.GetAwaiter().GetResult()
                    if ($null -eq $line) { $errTask = $null }
                    else {
                        Write-CompilerLine $writer $line
                        Write-Host $line
                        $errTask = $process.StandardError.ReadLineAsync()
                    }
                    $activity = $true
                }
                if ($activity) { $heartbeat.Restart() }
                elseif ($heartbeat.Elapsed.TotalSeconds -ge 15) {
                    Write-Host ('[{0:HH:mm:ss}] Compiler process still running ({1:c} elapsed; no recent output).' -f (Get-Date), $compileTimer.Elapsed)
                    $heartbeat.Restart()
                }
                if (-not $activity) { Start-Sleep -Milliseconds 50 }
            }
        }
        $process.WaitForExit()
        if ($logging) { Write-CompilerLine $writer "Compiler exit code: $($process.ExitCode)" }
        if ($process.ExitCode -ne 0) {
            # Never include arguments here: OTA arguments contain credentials.
            throw "$Program failed with exit code $($process.ExitCode)."
        }
        if ($Capture) { return $output }
    }
    finally {
        if ($null -ne $process) { $process.Dispose() }
        if ($null -ne $writer) { $writer.Dispose() }
    }
}

function Assert-Binary {
    param([string]$Path, [long]$Maximum = 0)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) {
        throw "Expected build output missing: $Path"
    }
    $size = (Get-Item -LiteralPath $Path).Length
    if ($size -le 0) { throw "Empty build output: $Path" }
    if ($Maximum -gt 0 -and $size -gt $Maximum) {
        throw "$Path is $size bytes; partition capacity is $Maximum bytes."
    }
}

Push-Location -LiteralPath $PSScriptRoot
$buildLock = $null
try {
    $buildLock = Enter-CompilerBuild $PSScriptRoot
    $totalTimer = [System.Diagnostics.Stopwatch]::StartNew()
    $stage = Start-BuildStage 'Checking environment'
    $sketch = 'firmware'
    $build = 'build'
    $fqbn = 'esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi,CDCOnBoot=cdc'
    $appMax = 0x480000
    $assetsMax = 0x600000
    $assetsOffset = '0x910000'
    $defines = '-DBOARD_TOUCH349 -DAUDIO_NO_FLAC -DAUDIO_NO_OPUS -DAUDIO_NO_VORBIS'
    if ($Target) { throw 'New storage layout is build-only pending separate deployment review.' }
    if ($PSBoundParameters.ContainsKey('ProtectedKey')) {
        $defines += " -DPHOSPHOR_REQUIRE_PROTECTED_NVS -DPHOSPHOR_HMAC_ID=$ProtectedKey"
        Write-Host "Protected profiles, pre-enrolled HMAC block $ProtectedKey required"
    } else {
        Write-Warning 'DEVELOPMENT ONLY - ordinary NVS profiles'
    }
    $app = "$build/firmware.ino.bin"
    $merged = "$build/firmware.ino.merged.bin"
    $full = "$build/phosphor-full.bin"
    $assets = "$build/assets.bin"

    foreach ($required in @('firmware/firmware.ino', 'firmware/partitions.csv', 'libraries', 'assets', 'tools/pack_assets.py')) {
        if (-not (Test-Path -LiteralPath $required)) { throw "Missing repository component: $required" }
    }
    foreach ($program in @('arduino-cli', 'python')) {
        $null = Get-Command -Name $program -CommandType Application -ErrorAction Stop
    }
    $version = $env:PHOSPHOR_VERSION
    if ([string]::IsNullOrWhiteSpace($version)) {
        try { $version = (Invoke-Native -Program git -Arguments @('describe', '--tags', '--always') -Capture).Trim() }
        catch { $version = 'dev' }
    }
    if ($version -notmatch '^[A-Za-z0-9._+\-]+$') { throw 'Unsupported characters in firmware version.' }

    Write-Host "Phosphor $version | Windows PowerShell build"
    $cores = Invoke-Native -Program arduino-cli -Arguments @('core', 'list') -Capture
    if ($cores -notmatch '(?m)^\s*esp32:esp32\s+3\.3\.12(?:\s|$)') {
        throw 'ESP32 Arduino core 3.3.12 is required, matching upstream CI.'
    }
    Complete-BuildStage 'Environment check' $stage
    if (-not $SkipLibraryInstall) {
        $stage = Start-BuildStage 'Installing pinned libraries'
        Invoke-Native -Program arduino-cli -Arguments @('lib', 'install', 'U8g2@2.36.18', 'WiFiManager@2.0.17', 'SensorLib@0.3.1')
        Complete-BuildStage 'Library installation' $stage
    }
    else { Write-Host 'Skipping library installation; installed versions are the caller''s responsibility.' }

    $null = New-Item -ItemType Directory -Path $build -Force
    $compileLog = Join-Path (Get-Location).ProviderPath 'build/compile.log'
    # Do not accidentally accept stale binaries after an incomplete build.
    foreach ($path in @($app, $merged, $full, $assets, "$build/firmware.ino.bootloader.bin", "$build/firmware.ino.partitions.bin")) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
    }

    $cppFlags = '{0} -DFW_VERSION="{1}"' -f $defines, $version
    $compileArgs = @(
        'compile', '--fqbn', $fqbn,
        '--libraries', 'libraries',
        '--build-property', "compiler.c.extra_flags=$defines",
        '--build-property', "compiler.cpp.extra_flags=$cppFlags",
        '--build-property', "upload.maximum_size=$appMax",
        '--build-path', $build, '--jobs', ([string]$Jobs)
    )
    if ($VerboseBuild) { $compileArgs += '--verbose' }
    if ($Clean) { $compileArgs += '--clean' }
    $compileArgs += $sketch
    $jobLabel = if ($Jobs -eq 0) { 'auto' } else { [string]$Jobs }
    $stage = Start-BuildStage "Compiling firmware (jobs: $jobLabel)"
    # Keep the active log outside the build path: Arduino CLI may clean that
    # directory during compilation. Publish the log even on compiler failure.
    $activeLog = Start-CompilerLog $PSScriptRoot
    Write-Host "  Live log: $activeLog"
    Write-Host "  Saved log: $compileLog"
    try {
        Invoke-Native -Program arduino-cli -Arguments $compileArgs -LogPath $activeLog
    }
    catch {
        Write-Host "Compilation failed. See $compileLog (or $activeLog if log publication fails)."
        throw
    }
    finally {
        $null = New-Item -ItemType Directory -Path $build -Force
        [IO.File]::Move($activeLog, $compileLog)
    }
    Assert-Binary -Path $app -Maximum $appMax
    # Fail before packaging if the SDK's memory-bearing dump writer returned.
    Invoke-Native -Program python -Arguments @('tools/check_crash_privacy.py')
    Complete-BuildStage 'Firmware compilation' $stage

    $stage = Start-BuildStage 'Preparing merged firmware image'

    if (Test-Path -LiteralPath $merged -PathType Leaf) {
        Copy-Item -LiteralPath $merged -Destination $full -Force
    }
    else {
        Write-Host 'Core did not emit a merged image; using esptool fallback.'
        $properties = Invoke-Native -Program arduino-cli -Arguments @('compile', '--fqbn', $fqbn, '--show-properties', $sketch) -Capture
        $match = [regex]::Match($properties, '(?m)^runtime\.platform\.path=(.+)\r?$')
        if (-not $match.Success) { throw 'Could not locate ESP32 platform path.' }
        $bootApp = Join-Path $match.Groups[1].Value.Trim() 'tools/partitions/boot_app0.bin'
        Assert-Binary -Path $bootApp
        Assert-Binary -Path "$build/firmware.ino.bootloader.bin"
        Assert-Binary -Path "$build/firmware.ino.partitions.bin"
        Invoke-Native -Program python -Arguments @(
            '-m', 'esptool', '--chip', 'esp32s3', 'merge-bin', '-o', $full,
            '--flash-mode', 'dio', '--flash-freq', '80m', '--flash-size', '16MB',
            '0x0', "$build/firmware.ino.bootloader.bin",
            '0x8000', "$build/firmware.ino.partitions.bin",
            '0xe000', $bootApp, '0x10000', $app
        )
    }
    Assert-Binary -Path $full -Maximum 0x1000000
    Complete-BuildStage 'Merged image' $stage
    $stage = Start-BuildStage 'Packaging assets'
    $packArgs = @('-B', 'tools/pack_assets.py', 'assets', $assets, $version)
    if ($LocalStartupGifs) {
        Write-Warning 'Local test pack only. Artwork redistribution is not cleared.'
        $packArgs += $LocalStartupGifs
    }
    Invoke-Native -Program python -Arguments $packArgs
    Assert-Binary -Path $assets -Maximum $assetsMax
    Complete-BuildStage 'Asset packaging' $stage

    Write-Host "`nBuild complete: $version"
    foreach ($entry in @(@{Path=$app; Max=$appMax}, @{Path=$assets; Max=$assetsMax})) {
        $bytes = (Get-Item -LiteralPath $entry.Path).Length
        Write-Host ('  {0}: {1:N0} / {2:N0} bytes ({3:N2}%; {4:N0} bytes free)' -f $entry.Path, $bytes, $entry.Max, (100.0 * $bytes / $entry.Max), ($entry.Max - $bytes))
    }
    $ramSummary = Select-String -LiteralPath $compileLog -Pattern '^Global variables use ' | Select-Object -Last 1
    if ($null -ne $ramSummary) { Write-Host "  $($ramSummary.Line)" }
    Write-Host ('  Build duration: {0:c}' -f $totalTimer.Elapsed)
    Write-Host "  Compilation log: $compileLog"
    Write-Host "  $full (merged firmware image, flash at 0x0; assets are separate)"
    Write-Host "  $assets (flash at $assetsOffset)"

    if ([string]::IsNullOrWhiteSpace($Target)) { return }

    $stage = Start-BuildStage "Deploying to $Target"
    if ($Target -match '^COM[1-9][0-9]*$') {
        Invoke-Native -Program python -Arguments @('-m', 'esptool', 'version')
        Invoke-Native -Program arduino-cli -Arguments @('upload', '--fqbn', $fqbn, '--port', $Target, '--input-dir', $build, $sketch)
        Invoke-Native -Program python -Arguments @('-m', 'esptool', '--chip', 'esp32s3', '--port', $Target, 'write-flash', $assetsOffset, $assets)
    }
    else {
        if ($Target -notmatch '^[A-Za-z0-9][A-Za-z0-9.\-]*$') { throw 'Target must be a COM port, IPv4 address or hostname (without URL scheme).' }
        $secrets = Join-Path $sketch 'secrets.h'
        if (-not (Test-Path -LiteralPath $secrets -PathType Leaf)) { throw 'OTA requires firmware/secrets.h with a matching OTA_TOKEN.' }
        $tokenMatch = [regex]::Match((Get-Content -LiteralPath $secrets -Raw), '(?m)^\s*#define\s+OTA_TOKEN\s+"([^"\r\n]+)"')
        if (-not $tokenMatch.Success) { throw 'OTA_TOKEN is missing or empty.' }
        $token = $tokenMatch.Groups[1].Value
        $base = "http://$Target"
        Write-Host "OTA firmware upload to $Target ..."
        Invoke-Native -Program curl.exe -Arguments @('-4', '-fsS', '--max-time', '120', '-H', "X-Token: $token", '-F', "firmware=@$app", "$base/update")
        $ready = $false
        for ($i = 0; $i -lt 30; $i++) {
            Start-Sleep -Seconds 2
            try {
                $null = Invoke-Native -Program curl.exe -Arguments @('-4', '-fsS', '--max-time', '3', "$base/status") -Capture
                $ready = $true
                break
            }
            catch { }
        }
        if (-not $ready) { throw 'Firmware upload completed, but device did not become reachable. Assets were not uploaded.' }
        Invoke-Native -Program curl.exe -Arguments @('-4', '-fsS', '--max-time', '120', '-H', "X-Token: $token", '-F', "assets=@$assets", "$base/assets")
    }
    Complete-BuildStage 'Deployment' $stage
    Write-Host "Uploaded firmware and assets to $Target"
}
finally {
    if ($null -ne $buildLock) { $buildLock.Dispose() }
    Pop-Location
}
