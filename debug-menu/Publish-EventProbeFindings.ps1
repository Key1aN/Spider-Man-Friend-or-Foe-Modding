[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory)] [string]$Session,
    [switch]$PublishResearchNotes,
    [string[]]$PromoteAddress = @()
)

$ErrorActionPreference = 'Stop'
$sessionPath = (Resolve-Path -LiteralPath $Session).Path
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$researchPath = Join-Path $projectRoot 'docs\RESEARCH_NOTES.md'
$knownPath = Join-Path $projectRoot 'docs\KNOWN_ADDRESSES.md'
$exportPath = Join-Path $sessionPath 'research-export.md'
$candidatePath = Join-Path $sessionPath 'known-address-candidates.csv'

if ($PublishResearchNotes) {
    if (-not (Test-Path -LiteralPath $exportPath)) { throw "Missing export: $exportPath" }
    $text = Get-Content -LiteralPath $exportPath -Raw
    if ($PSCmdlet.ShouldProcess($researchPath, 'Append reviewed Event Probe session summary')) {
        Add-Content -LiteralPath $researchPath -Value "`r`n$text"
    }
}

if ($PromoteAddress.Count) {
    if (-not (Test-Path -LiteralPath $candidatePath)) { throw "Missing candidates: $candidatePath" }
    $wanted = @($PromoteAddress | ForEach-Object { $_.ToUpperInvariant() })
    $rows = @(Import-Csv -LiteralPath $candidatePath | Where-Object { $_.address.ToUpperInvariant() -in $wanted })
    if ($rows.Count -ne $wanted.Count) { throw 'Every promoted address must match exactly one staged candidate row.' }
    $lines = @('', "## Reviewed Event Probe promotions - $(Split-Path $sessionPath -Leaf)", '',
        '| Assigned label | Example VA | Evidence | Confidence |', '|---|---:|---|---|')
    foreach ($row in $rows) {
        $lines += "| ``$($row.label)`` | ``$($row.address)`` | Event Probe session ``$(Split-Path $sessionPath -Leaf)``; $($row.evidence) | Low - runtime candidate pending static corroboration |"
    }
    if ($PSCmdlet.ShouldProcess($knownPath, 'Append explicitly selected Event Probe candidates')) {
        Add-Content -LiteralPath $knownPath -Value ($lines -join "`r`n")
    }
}

if (-not $PublishResearchNotes -and -not $PromoteAddress.Count) {
    Get-ChildItem -LiteralPath $sessionPath -File | Select-Object Name, Length, LastWriteTime
}
