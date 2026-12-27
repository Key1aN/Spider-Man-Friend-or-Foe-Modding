[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$SourceFeDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory
)

$ErrorActionPreference = 'Stop'
[IO.Directory]::CreateDirectory($OutputDirectory) | Out-Null

$displayModeId = [Convert]::ToUInt32('F0F0D001', 16)
$fullscreenId = [Convert]::ToUInt32('F0F0D002', 16)
$windowedId = [Convert]::ToUInt32('F0F0D003', 16)
$newText = [ordered]@{
    ([uint32]$displayModeId) = 'Display Mode'
    ([uint32]$fullscreenId) = 'Fullscreen'
    ([uint32]$windowedId) = 'Windowed'
}

function Patch-LocFile([string]$source, [string]$destination) {
    $bytes = [IO.File]::ReadAllBytes($source)
    if ([Text.Encoding]::ASCII.GetString($bytes, 0, 4) -ne 'NLOC') { throw "Not an NLOC file: $source" }
    $count = [BitConverter]::ToInt32($bytes, 12)
    $tableStart = 20
    $dataStart = $tableStart + $count * 8
    $records = [Collections.Generic.List[object]]::new()
    for ($index = 0; $index -lt $count; ++$index) {
        $records.Add([pscustomobject]@{
            Id = [BitConverter]::ToUInt32($bytes, $tableStart + $index * 8)
            Offset = [BitConverter]::ToInt32($bytes, $tableStart + $index * 8 + 4)
        })
    }
    $data = [Collections.Generic.List[byte]]::new()
    for ($index = 0; $index -lt $records.Count; ++$index) {
        $start = $dataStart + $records[$index].Offset * 2
        $end = if ($index + 1 -lt $records.Count) {
            $dataStart + $records[$index + 1].Offset * 2
        } else { $bytes.Length }
        for ($position = $start; $position -lt $end; ++$position) { $data.Add($bytes[$position]) }
    }
    $ids = [Collections.Generic.HashSet[uint32]]::new()
    foreach ($record in $records) { [void]$ids.Add($record.Id) }
    foreach ($entry in $newText.GetEnumerator()) {
        if ($ids.Contains([uint32]$entry.Key)) { continue }
        $records.Add([pscustomobject]@{ Id = [uint32]$entry.Key; Offset = [int]($data.Count / 2) })
        foreach ($value in [Text.Encoding]::Unicode.GetBytes([string]$entry.Value + [char]0)) { $data.Add($value) }
    }
    $records = @($records | Sort-Object Id)
    $stream = [IO.MemoryStream]::new()
    $writer = [IO.BinaryWriter]::new($stream)
    $writer.Write($bytes, 0, 12)
    $writer.Write([int]$records.Count)
    $writer.Write($bytes, 16, 4)
    foreach ($record in $records) { $writer.Write([uint32]$record.Id); $writer.Write([int]$record.Offset) }
    $writer.Write($data.ToArray())
    $writer.Flush()
    [IO.File]::WriteAllBytes($destination, $stream.ToArray())
    $writer.Dispose()
    $stream.Dispose()
}

function Replace-UInt32([byte[]]$bytes, [uint32]$oldValue, [uint32]$newValue) {
    $old = [BitConverter]::GetBytes($oldValue)
    $new = [BitConverter]::GetBytes($newValue)
    $count = 0
    for ($index = 0; $index -le $bytes.Length - 4; ++$index) {
        if ($bytes[$index] -eq $old[0] -and $bytes[$index + 1] -eq $old[1] -and
            $bytes[$index + 2] -eq $old[2] -and $bytes[$index + 3] -eq $old[3]) {
            [Array]::Copy($new, 0, $bytes, $index, 4)
            ++$count
        }
    }
    return $count
}

foreach ($name in 'english.loc', 'ukenglish.loc') {
    Patch-LocFile (Join-Path $SourceFeDirectory $name) (Join-Path $OutputDirectory $name)
}

$fenSource = Join-Path $SourceFeDirectory 'options_video.fen'
$fenBytes = [IO.File]::ReadAllBytes($fenSource)
$changes = Replace-UInt32 $fenBytes ([uint32]0x69D76F0F) $displayModeId
if ($changes -lt 1) { throw "Reset-to-default label was not found in options_video.fen" }
[IO.File]::WriteAllBytes((Join-Path $OutputDirectory 'options_video.fen'), $fenBytes)

Get-ChildItem -LiteralPath $OutputDirectory | Get-FileHash -Algorithm SHA256 |
    Select-Object Path, Hash
