$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/CompilerLog.ps1"
$root = Join-Path ([IO.Path]::GetTempPath()) ([Guid]::NewGuid().ToString())
$dir = [IO.Directory]::CreateDirectory((Join-Path $root 'build'))
$savedLog = Join-Path $dir.FullName 'compile.log'
$lock = Enter-CompilerBuild $root
try {
    $blocked = $false
    try { $other = Enter-CompilerBuild $root; $other.Dispose() } catch [IO.IOException] { $blocked = $true }
    if (!$blocked) { throw 'Concurrent build accepted' }
    [IO.File]::WriteAllBytes($savedLog, [byte[]]::new(4MB))
    $active = Start-CompilerLog $root
    if ([IO.File]::Exists($savedLog) -or (Get-Item -LiteralPath $active).Length -ne 4MB) {
        throw 'Prior log was duplicated or lost'
    }
    if ((Start-CompilerLog $root) -ne $active) { throw 'Interrupted log not reused' }
    [IO.File]::Move($active, $savedLog)
} finally {
    $lock.Dispose()
    [IO.File]::Delete((Join-Path $root '.phosphor-build.lock'))
    [IO.File]::Delete($savedLog)
    [IO.File]::Delete((Join-Path $root '.phosphor-compile.log'))
    $dir.Delete()
    [IO.Directory]::Delete($root)
}
$path = [IO.Path]::GetTempFileName()
try {
    $stream = [IO.File]::Open($path, 'Create', 'ReadWrite', 'Read')
    try {
        Write-CompilerLine $stream 'early error'
        $wide = ([string][char]0x2603) * 63000
        for ($i = 0; $i -lt 100; ++$i) {
            Write-CompilerLine $stream "$i $wide"
            if ($stream.Length -gt 4MB) { throw 'Log exceeded cap' }
        }
        Write-CompilerLine $stream ('long ' + $wide * 30 + ' last')
        Write-CompilerLine $stream 'Compiler exit code: 17'
    } finally { $stream.Dispose() }
    $text = [IO.File]::ReadAllText($path, [Text.UTF8Encoding]::new($false, $true))
    if ((Get-Item -LiteralPath $path).Length -gt 4MB -or
        !$text.StartsWith('early error') -or !$text.Contains('output omitted') -or
        !$text.Contains('99 ') -or !$text.Contains('line shortened') -or
        !$text.Contains(' last') -or !$text.TrimEnd().EndsWith('exit code: 17')) {
        throw 'Compiler retention check failed'
    }
    # Load just the real quoting and native invocation functions. Do not
    # execute build/deployment code during a host-side failure test.
    $script = Get-Content -Raw -LiteralPath "$PSScriptRoot/../build.ps1"
    $start = $script.IndexOf('# Use Windows command-line quoting')
    $end = $script.IndexOf('function Assert-Binary')
    . ([scriptblock]::Create($script.Substring($start, $end - $start)))
    $failure = $false
    try {
        Invoke-Native -Program powershell.exe -Arguments @(
            '-NoProfile', '-Command', 'Write-Output "stdout"; [Console]::Error.WriteLine("stderr"); exit 17'
        ) -LogPath $path
    } catch { $failure = $_.Exception.Message -like '*failed with exit code 17.*' }
    $saved = [IO.File]::ReadAllText($path)
    if (!$failure -or !$saved.Contains('stdout') -or !$saved.Contains('stderr') -or
        !$saved.TrimEnd().EndsWith('exit code: 17')) { throw 'Native failure reporting failed' }
    'Compiler log cap, UTF-8, head, tail and native failure status passed.'
} finally { Remove-Item -LiteralPath $path }
