# Windows PowerShell 5.1. Only the retained copy is shortened.
function Enter-CompilerBuild {
    param([string]$Root)
    $path = Join-Path $Root '.phosphor-build.lock'
    return [IO.File]::Open($path, 'OpenOrCreate', 'ReadWrite', 'None')
}

function Start-CompilerLog {
    param([string]$Root)
    $saved = Join-Path $Root 'build/compile.log'
    $active = Join-Path $Root '.phosphor-compile.log'
    # Rename within this checkout. After an interruption Invoke-Native
    # truncates the same active file. Never keep a second retained copy.
    if ([IO.File]::Exists($saved)) { [IO.File]::Move($saved, $active) }
    return $active
}

function Write-CompilerLine {
    param([System.IO.FileStream]$Stream, [string]$Line)
    $limit = 4MB
    $utf8 = [System.Text.Encoding]::UTF8
    if ($Line.Length -gt 131072) {
        $Line = $Line.Substring(0, 65536) + ' [... line shortened ...] ' + $Line.Substring($Line.Length - 65536)
    }
    $bytes = $utf8.GetBytes($Line + [Environment]::NewLine)
    if ($Stream.Length + $bytes.Length -gt $limit) {
        # Keep the initial diagnostics and most recent complete lines. Leave
        # at least 1 MiB minus the marker for incoming lines after compaction.
        $tail = [byte[]]::new(2MB)
        $Stream.Position = $Stream.Length - $tail.Length
        $read = 0
        while ($read -lt $tail.Length) {
            $n = $Stream.Read($tail, $read, $tail.Length - $read)
            if (!$n) { throw 'Unexpected end of compiler log.' }
            $read += $n
        }
        $start = [Array]::IndexOf($tail, [byte]10) + 1
        $head = [byte[]]::new(1MB)
        $Stream.Position = 0
        $n = $Stream.Read($head, 0, $head.Length)
        $keep = [Array]::LastIndexOf($head, [byte]10, $n - 1) + 1
        $Stream.SetLength($keep)
        $Stream.Position = $keep
        $marker = $utf8.GetBytes('[... compiler output omitted at 4 MiB limit ...]' + [Environment]::NewLine)
        $Stream.Write($marker, 0, $marker.Length)
        $Stream.Write($tail, $start, $tail.Length - $start)
    }
    $Stream.Write($bytes, 0, $bytes.Length)
    $Stream.Flush()
}
