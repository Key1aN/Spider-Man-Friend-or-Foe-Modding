[CmdletBinding()]
param(
    [ValidateSet('console', 'menu', 'status', 'launch', 'selftest', 'cheat-status',
        'invuln-on', 'invuln-off', 'invuln-status',
        'health-on', 'health-off', 'health-status',
        'onehit-on', 'onehit-off', 'onehit-status')]
    [string]$Mode = 'console',
    [string]$GamePath,
    [int]$ProcessId = 0
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$SupportedBuilds = @{
    'E6C9F2BBE3BA72AAE18EC93BF5C088A2E0B4861A073CFBFCF899806AFB413E5A' = 'Retail 1.0.0.111'
    '4431FABF46D1252663D8B0A83BB7D26F5C81C4090E9538802227B9C6CC24AEB6' = 'FoFDev Skip Startup V10'
}
$BridgeRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$ProjectRoot = (Resolve-Path (Join-Path $BridgeRoot '..\..')).Path
if (-not $GamePath) {
    $GamePath = Join-Path $ProjectRoot 'Game Files\Spider-Man - Friend or Foe\Game.FoFDev.SkipStartup.v10.exe'
}
$GamePath = [IO.Path]::GetFullPath($GamePath)
$LogRoot = Join-Path $BridgeRoot 'logs'
$SnapshotRoot = Join-Path $BridgeRoot 'snapshots'
[IO.Directory]::CreateDirectory($LogRoot) | Out-Null
[IO.Directory]::CreateDirectory($SnapshotRoot) | Out-Null
$LogPath = Join-Path $LogRoot ('{0}-bridge.log' -f (Get-Date -Format 'yyyyMMdd-HHmmss'))

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;

public static class FofNative {
    [Flags]
    public enum ProcessAccess : uint {
        QueryInformation = 0x0400,
        VmOperation = 0x0008,
        VmRead = 0x0010,
        VmWrite = 0x0020
    }

    [StructLayout(LayoutKind.Sequential)]
    public struct MEMORY_BASIC_INFORMATION {
        public IntPtr BaseAddress;
        public IntPtr AllocationBase;
        public uint AllocationProtect;
        public UIntPtr RegionSize;
        public uint State;
        public uint Protect;
        public uint Type;
    }

    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern IntPtr OpenProcess(ProcessAccess access, bool inherit, int processId);

    [DllImport("kernel32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool ReadProcessMemory(
        IntPtr process, IntPtr address, byte[] buffer, UIntPtr size, out UIntPtr bytesRead);

    [DllImport("kernel32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool WriteProcessMemory(
        IntPtr process, IntPtr address, byte[] buffer, UIntPtr size, out UIntPtr bytesWritten);

    [DllImport("kernel32.dll", SetLastError = true)]
    public static extern UIntPtr VirtualQueryEx(
        IntPtr process, IntPtr address, out MEMORY_BASIC_INFORMATION info, UIntPtr length);

    [DllImport("kernel32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool CloseHandle(IntPtr handle);

    [DllImport("dbghelp.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    public static extern bool MiniDumpWriteDump(
        IntPtr process, int processId, IntPtr file, int dumpType,
        IntPtr exception, IntPtr userStream, IntPtr callback);
}
'@

function Write-BridgeLog([string]$Message) {
    $line = '[{0}] {1}' -f (Get-Date -Format 'HH:mm:ss.fff'), $Message
    Write-Host $line
    Add-Content -LiteralPath $LogPath -Value $line
}

function Confirm-GameBuild {
    if (-not (Test-Path -LiteralPath $GamePath -PathType Leaf)) {
        throw "Game executable not found: $GamePath"
    }
    $actual = (Get-FileHash -LiteralPath $GamePath -Algorithm SHA256).Hash
    if (-not $SupportedBuilds.ContainsKey($actual)) {
        throw "Unsupported executable hash: $actual"
    }
    Write-BridgeLog "Build accepted: $($SupportedBuilds[$actual]) [$actual]"
}

function Find-GameProcess {
    if ($ProcessId) {
        return Get-Process -Id $ProcessId -ErrorAction Stop
    }
    $matches = @(Get-Process -ErrorAction SilentlyContinue | Where-Object {
        try { [IO.Path]::GetFullPath($_.Path) -eq $GamePath } catch { $false }
    })
    if ($matches.Count -eq 0) { return $null }
    return @($matches | Sort-Object StartTime -Descending)[0]
}

function Open-GameProcess([Diagnostics.Process]$Process) {
    $access = [FofNative+ProcessAccess]::QueryInformation -bor
        [FofNative+ProcessAccess]::VmOperation -bor
        [FofNative+ProcessAccess]::VmRead -bor
        [FofNative+ProcessAccess]::VmWrite
    $handle = [FofNative]::OpenProcess($access, $false, $Process.Id)
    if ($handle -eq [IntPtr]::Zero) {
        throw "OpenProcess failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
    }
    return $handle
}

function Write-GameMemory([IntPtr]$Handle, [uint64]$Address, [byte[]]$Bytes) {
    if ($Bytes.Length -lt 1 -or $Bytes.Length -gt 4096) { throw 'Write length must be 1..4096.' }
    $written = [UIntPtr]::Zero
    $ok = [FofNative]::WriteProcessMemory(
        $Handle, [IntPtr]::new([int64]$Address), $Bytes,
        [UIntPtr]::new([uint64]$Bytes.Length), [ref]$written)
    if (-not $ok -or $written.ToUInt64() -ne [uint64]$Bytes.Length) {
        throw ('WriteProcessMemory failed at 0x{0:X8}: {1}' -f $Address,
            [Runtime.InteropServices.Marshal]::GetLastWin32Error())
    }
}

function Get-TuningBoolState(
    [IntPtr]$Handle,
    [uint64]$DescriptorAddress,
    [uint32]$ExpectedLabel,
    [uint32]$ExpectedHash,
    [string]$Name
) {
    $descriptor = Read-GameMemory $Handle $DescriptorAddress 16
    $type = [BitConverter]::ToUInt32($descriptor, 0)
    $label = [BitConverter]::ToUInt32($descriptor, 4)
    $hash = [BitConverter]::ToUInt32($descriptor, 8)
    if ($type -ne 0x00560370 -or $label -ne $ExpectedLabel -or $hash -ne $ExpectedHash) {
        throw ('{0} descriptor guard failed: type=0x{1:X8}, label=0x{2:X8}, hash=0x{3:X8}' -f
            $Name, $type, $label, $hash)
    }
    return ($descriptor[12] -ne 0)
}

function Set-TuningBoolState(
    [IntPtr]$Handle,
    [uint64]$DescriptorAddress,
    [uint32]$ExpectedLabel,
    [uint32]$ExpectedHash,
    [string]$Name,
    [bool]$Enabled
) {
    throw "$Name is withdrawn: gameplay testing proved the registered tuning byte has no active retail effect."
    $before = Get-TuningBoolState $Handle $DescriptorAddress $ExpectedLabel $ExpectedHash $Name
    $value = if ($Enabled) { [byte]1 } else { [byte]0 }
    Write-GameMemory $Handle ($DescriptorAddress + 12) ([byte[]]@($value))
    $after = Get-TuningBoolState $Handle $DescriptorAddress $ExpectedLabel $ExpectedHash $Name
    if ($after -ne $Enabled) { throw "$Name write verification failed." }
    Write-BridgeLog ('{0} {1} (was {2})' -f $Name,
        $(if ($after) { 'ON' } else { 'OFF' }), $(if ($before) { 'ON' } else { 'OFF' }))
}

function Get-InvulnerabilityState([IntPtr]$Handle) {
    Get-TuningBoolState $Handle 0x0058ED3C 0x005641F8 ([Convert]::ToUInt32('D60CFBB3', 16)) 'Invincibility'
}

function Set-InvulnerabilityState([IntPtr]$Handle, [bool]$Enabled) {
    Set-TuningBoolState $Handle 0x0058ED3C 0x005641F8 ([Convert]::ToUInt32('D60CFBB3', 16)) 'Invincibility' $Enabled
}

function Get-DeathBlowState([IntPtr]$Handle) {
    Get-TuningBoolState $Handle 0x0058ED28 0x005641EC 0x5F44EA99 'One-hit kill (experimental)'
}

function Set-DeathBlowState([IntPtr]$Handle, [bool]$Enabled) {
    Set-TuningBoolState $Handle 0x0058ED28 0x005641EC 0x5F44EA99 'One-hit kill (experimental)' $Enabled
}

function Get-InfiniteHealthState([IntPtr]$Handle) {
    Get-TuningBoolState $Handle 0x0058ED50 0x00564210 ([Convert]::ToUInt32('D4D7E6A3', 16)) 'Infinite health'
}

function Set-InfiniteHealthState([IntPtr]$Handle, [bool]$Enabled) {
    Set-TuningBoolState $Handle 0x0058ED50 0x00564210 ([Convert]::ToUInt32('D4D7E6A3', 16)) 'Infinite health' $Enabled
}

function Read-GameMemory([IntPtr]$Handle, [uint64]$Address, [int]$Length) {
    if ($Length -lt 1 -or $Length -gt 16777216) { throw 'Read length must be 1..16777216.' }
    $buffer = [byte[]]::new($Length)
    $read = [UIntPtr]::Zero
    $ok = [FofNative]::ReadProcessMemory(
        $Handle, [IntPtr]::new([int64]$Address), $buffer, [UIntPtr]::new([uint64]$Length), [ref]$read)
    $count = [int]$read.ToUInt64()
    if (-not $ok -and $count -eq 0) {
        throw ('ReadProcessMemory failed at 0x{0:X8}: {1}' -f $Address,
            [Runtime.InteropServices.Marshal]::GetLastWin32Error())
    }
    if ($count -ne $Length) { return $buffer[0..($count - 1)] }
    return $buffer
}

function Get-MemoryRegions([IntPtr]$Handle) {
    $cursor = [uint64]0
    $limit = [uint64]0x100000000
    $size = [UIntPtr]::new([uint64][Runtime.InteropServices.Marshal]::SizeOf([type][FofNative+MEMORY_BASIC_INFORMATION]))
    while ($cursor -lt $limit) {
        $info = [FofNative+MEMORY_BASIC_INFORMATION]::new()
        $result = [FofNative]::VirtualQueryEx($Handle, [IntPtr]::new([int64]$cursor), [ref]$info, $size)
        if ($result -eq [UIntPtr]::Zero) { break }
        $regionSize = $info.RegionSize.ToUInt64()
        if ($regionSize -eq 0) { break }
        [pscustomobject]@{
            Base = [uint64]$info.BaseAddress.ToInt64()
            Size = $regionSize
            State = $info.State
            Protect = $info.Protect
            Type = $info.Type
        }
        $next = [uint64]$info.BaseAddress.ToInt64() + $regionSize
        if ($next -le $cursor) { break }
        $cursor = $next
    }
}

function Convert-HexAddress([string]$Text) {
    $clean = $Text.Trim()
    if ($clean.StartsWith('0x', [StringComparison]::OrdinalIgnoreCase)) { $clean = $clean.Substring(2) }
    return [Convert]::ToUInt64($clean, 16)
}

function Convert-Number([string]$Text) {
    $clean = $Text.Trim()
    if ($clean.StartsWith('0x', [StringComparison]::OrdinalIgnoreCase)) {
        return [Convert]::ToInt32($clean.Substring(2), 16)
    }
    return [Convert]::ToInt32($clean, 10)
}

function Show-Hex([byte[]]$Bytes, [uint64]$Base) {
    for ($offset = 0; $offset -lt $Bytes.Length; $offset += 16) {
        $count = [Math]::Min(16, $Bytes.Length - $offset)
        $slice = $Bytes[$offset..($offset + $count - 1)]
        $hex = (($slice | ForEach-Object { $_.ToString('X2') }) -join ' ').PadRight(47)
        $ascii = -join ($slice | ForEach-Object { if ($_ -ge 32 -and $_ -le 126) { [char]$_ } else { '.' } })
        Write-Host ('{0:X8}  {1}  {2}' -f ($Base + $offset), $hex, $ascii)
    }
}

function Convert-Signature([string]$Signature) {
    $tokens = @($Signature -split '\s+' | Where-Object { $_ })
    if ($tokens.Count -eq 0) { throw 'Empty signature.' }
    return @($tokens | ForEach-Object {
        if ($_ -eq '?' -or $_ -eq '??') { -1 }
        elseif ($_ -match '^[0-9A-Fa-f]{2}$') { [Convert]::ToInt32($_, 16) }
        else { throw "Invalid signature token: $_" }
    })
}

function Find-Signature([byte[]]$Data, [int[]]$Pattern) {
    $hits = [Collections.Generic.List[int]]::new()
    for ($i = 0; $i -le $Data.Length - $Pattern.Length; $i++) {
        $matched = $true
        for ($j = 0; $j -lt $Pattern.Length; $j++) {
            if ($Pattern[$j] -ge 0 -and $Data[$i + $j] -ne $Pattern[$j]) { $matched = $false; break }
        }
        if ($matched) { $hits.Add($i) }
    }
    return $hits
}

function Show-Status([Diagnostics.Process]$Process) {
    $Process.Refresh()
    $module = $Process.MainModule
    Write-BridgeLog ('Attached PID={0}, base=0x{1:X8}, imageSize=0x{2:X}, responding={3}' -f
        $Process.Id, $module.BaseAddress.ToInt64(), $module.ModuleMemorySize, $Process.Responding)
    $overlayModules = @($Process.Modules | Where-Object {
        $_.ModuleName -match '^(RTSSHooks|nvspcap).*\.dll$'
    } | ForEach-Object { $_.ModuleName })
    if ($overlayModules.Count) {
        Write-BridgeLog ('WARNING: injected overlay modules detected: {0}' -f ($overlayModules -join ', '))
    }
}

function Capture-MysterioState([Diagnostics.Process]$Process) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
    $dumpPath = Join-Path $SnapshotRoot ("mysterio-live-$stamp-pid$($Process.Id).dmp")
    $reportPath = Join-Path $SnapshotRoot ("mysterio-live-$stamp-pid$($Process.Id).json")
    $stream = [IO.File]::Open(
        $dumpPath, [IO.FileMode]::Create, [IO.FileAccess]::Write, [IO.FileShare]::None
    )
    try {
        $ok = [FofNative]::MiniDumpWriteDump(
            $Process.Handle, $Process.Id,
            $stream.SafeFileHandle.DangerousGetHandle(), 2,
            [IntPtr]::Zero, [IntPtr]::Zero, [IntPtr]::Zero
        )
        if (-not $ok) {
            throw "MiniDumpWriteDump failed: $([Runtime.InteropServices.Marshal]::GetLastWin32Error())"
        }
    } finally {
        $stream.Dispose()
    }
    Write-BridgeLog "Focused Mysterio dump: $dumpPath"
    $analyzer = Join-Path $BridgeRoot 'Analyze-MysterioDump.py'
    & python $analyzer $dumpPath --json $reportPath
    if ($LASTEXITCODE -ne 0) { throw "Mysterio analyzer failed with exit code $LASTEXITCODE" }
    Write-BridgeLog "Focused Mysterio report: $reportPath"
}

function Write-CheatStatus([IntPtr]$Handle) {
    Write-Host ''
    Write-Host ('  [1] Invincibility             {0}' -f $(if (Get-InvulnerabilityState $Handle) { 'ON' } else { 'OFF' }))
    Write-Host ('  [2] Infinite health           {0}' -f $(if (Get-InfiniteHealthState $Handle) { 'ON' } else { 'OFF' }))
    Write-Host ('  [3] One-hit kill (experimental) {0}' -f $(if (Get-DeathBlowState $Handle) { 'ON' } else { 'OFF' }))
    Write-Host '  [4] Runtime status'
    Write-Host '  [5] Advanced console'
    Write-Host '  [Q] Quit menu (game stays open)'
    Write-Host ''
}

function Invoke-DebugMenu([Diagnostics.Process]$Process, [IntPtr]$Handle) {
    while (-not $Process.HasExited) {
        Clear-Host
        Write-Host 'Spider-Man: Friend or Foe - FoFDev Runtime Menu'
        Write-Host 'Exact-build guarded; changes last only for this game process.'
        Write-CheatStatus $Handle
        $choice = (Read-Host 'Choose').Trim().ToLowerInvariant()
        try {
            switch ($choice) {
                '1' { Set-InvulnerabilityState $Handle (-not (Get-InvulnerabilityState $Handle)) }
                '2' { Set-InfiniteHealthState $Handle (-not (Get-InfiniteHealthState $Handle)) }
                '3' { Set-DeathBlowState $Handle (-not (Get-DeathBlowState $Handle)) }
                '4' { Show-Status $Process; Read-Host 'Press Enter to continue' | Out-Null }
                '5' { Invoke-BridgeConsole $Process $Handle }
                { $_ -in @('q','quit','exit') } { return }
                default { Write-Host 'Unknown selection.'; Start-Sleep -Milliseconds 700 }
            }
        } catch {
            Write-BridgeLog "Menu error: $($_.Exception.Message)"
            Read-Host 'Press Enter to continue' | Out-Null
        }
    }
}

function Invoke-BridgeConsole([Diagnostics.Process]$Process, [IntPtr]$Handle) {
    Write-Host 'Commands: help, cheats, invuln, health, onehit, menu, mysterio, modules, regions, read, u32, ptr, scan, watch, snapshot, quit'
    while (-not $Process.HasExited) {
        $line = Read-Host 'fof'
        if (-not $line) { continue }
        $parts = @($line.Trim() -split '\s+', 3)
        try {
            switch ($parts[0].ToLowerInvariant()) {
                'help' { Write-Host 'cheats | invuln on|off|status | health on|off|status | onehit on|off|status | menu | mysterio | read ADDRESS LENGTH | u32 ADDRESS | ptr ADDRESS [OFFSETS] | scan ADDRESS LENGTH "AA BB ??" | watch ADDRESS [SECONDS] | snapshot ADDRESS LENGTH [NAME] | modules | regions | status | quit' }
                'status' { Show-Status $Process }
                'cheats' { Write-CheatStatus $Handle }
                'menu' { Invoke-DebugMenu $Process $Handle }
                'invuln' {
                    $setting = if ($parts.Count -ge 2) { $parts[1].ToLowerInvariant() } else { 'status' }
                    switch ($setting) {
                        'on' { Set-InvulnerabilityState $Handle $true }
                        'off' { Set-InvulnerabilityState $Handle $false }
                        'status' { Write-BridgeLog ('Invulnerability {0}' -f $(if (Get-InvulnerabilityState $Handle) { 'ON' } else { 'OFF' })) }
                        default { throw 'Usage: invuln on|off|status' }
                    }
                }
                'health' {
                    $setting = if ($parts.Count -ge 2) { $parts[1].ToLowerInvariant() } else { 'status' }
                    switch ($setting) {
                        'on' { Set-InfiniteHealthState $Handle $true }
                        'off' { Set-InfiniteHealthState $Handle $false }
                        'status' { Write-BridgeLog ('Infinite health {0}' -f $(if (Get-InfiniteHealthState $Handle) { 'ON' } else { 'OFF' })) }
                        default { throw 'Usage: health on|off|status' }
                    }
                }
                'onehit' {
                    $setting = if ($parts.Count -ge 2) { $parts[1].ToLowerInvariant() } else { 'status' }
                    switch ($setting) {
                        'on' { Set-DeathBlowState $Handle $true }
                        'off' { Set-DeathBlowState $Handle $false }
                        'status' { Write-BridgeLog ('One-hit kill (experimental) {0}' -f $(if (Get-DeathBlowState $Handle) { 'ON' } else { 'OFF' })) }
                        default { throw 'Usage: onehit on|off|status' }
                    }
                }
                'mysterio' { Capture-MysterioState $Process }
                'modules' { $Process.Modules | Sort-Object ModuleName | Format-Table ModuleName,@{n='Base';e={'0x{0:X8}' -f $_.BaseAddress.ToInt64()}},ModuleMemorySize,FileName -AutoSize }
                'regions' { Get-MemoryRegions $Handle | Where-Object { $_.State -eq 0x1000 } | Format-Table @{n='Base';e={'0x{0:X8}' -f $_.Base}},@{n='Size';e={'0x{0:X}' -f $_.Size}},@{n='Protect';e={'0x{0:X}' -f $_.Protect}},@{n='Type';e={'0x{0:X}' -f $_.Type}} -AutoSize }
                'read' { $address = Convert-HexAddress $parts[1]; $length = Convert-Number $parts[2]; Show-Hex (Read-GameMemory $Handle $address $length) $address }
                'u32' { $address = Convert-HexAddress $parts[1]; $value = [BitConverter]::ToUInt32((Read-GameMemory $Handle $address 4), 0); Write-Host ('0x{0:X8} ({0})' -f $value) }
                'ptr' {
                    $address = Convert-HexAddress $parts[1]
                    $offsets = if ($parts.Count -ge 3) { @($parts[2] -split ',' | ForEach-Object { Convert-HexAddress $_ }) } else { @() }
                    $value = [uint64][BitConverter]::ToUInt32((Read-GameMemory $Handle $address 4), 0)
                    Write-Host ('[0x{0:X8}] -> 0x{1:X8}' -f $address, $value)
                    foreach ($offset in $offsets) { $address = $value + $offset; $value = [uint64][BitConverter]::ToUInt32((Read-GameMemory $Handle $address 4), 0); Write-Host ('[0x{0:X8}] -> 0x{1:X8}' -f $address, $value) }
                }
                'scan' {
                    $args = @($line -split '\s+', 4); $address = Convert-HexAddress $args[1]; $length = Convert-Number $args[2]
                    $pattern = Convert-Signature ($args[3].Trim('"')); $data = Read-GameMemory $Handle $address $length
                    $hits = Find-Signature $data $pattern; $hits | ForEach-Object { Write-Host ('0x{0:X8}' -f ($address + $_)) }; Write-BridgeLog "Signature hits: $($hits.Count)"
                }
                'watch' {
                    $address = Convert-HexAddress $parts[1]; $seconds = if ($parts.Count -ge 3) { [int]$parts[2] } else { 30 }; $old = $null
                    $until = (Get-Date).AddSeconds($seconds); while ((Get-Date) -lt $until -and -not $Process.HasExited) { $now = [BitConverter]::ToString((Read-GameMemory $Handle $address 16)); if ($now -ne $old) { Write-BridgeLog ('watch 0x{0:X8}: {1}' -f $address,$now); $old=$now }; Start-Sleep -Milliseconds 50 }
                }
                'snapshot' {
                    $args = @($line -split '\s+', 4); $address = Convert-HexAddress $args[1]; $length = Convert-Number $args[2]; $name = if ($args.Count -ge 4) { $args[3] } else { 'memory' }
                    $path = Join-Path $SnapshotRoot ('{0}-{1}-0x{2:X8}.bin' -f (Get-Date -Format 'yyyyMMdd-HHmmss'),$name,$address); [IO.File]::WriteAllBytes($path,(Read-GameMemory $Handle $address $length)); Write-BridgeLog "Snapshot: $path"
                }
                { $_ -in @('quit','exit') } { return }
                default { Write-Host 'Unknown command. Type help.' }
            }
        } catch { Write-BridgeLog "Command error: $($_.Exception.Message)" }
    }
    Write-BridgeLog "Game exited with code $($Process.ExitCode)."
}

Confirm-GameBuild
if ($Mode -eq 'selftest') {
    $probe = [byte[]](0x10,0x20,0x30,0x40,0x20,0x99,0x40)
    $hits = @(Find-Signature $probe (Convert-Signature '20 ?? 40'))
    if ($hits.Count -ne 2 -or $hits[0] -ne 1 -or $hits[1] -ne 4) { throw 'Signature self-test failed.' }
    if ((Convert-Number '0x20') -ne 32 -or (Convert-Number '32') -ne 32) { throw 'Number parser self-test failed.' }
    Write-BridgeLog 'Self-test passed: hash gate, wildcard scanner, and number parser.'
    exit 0
}
$gameProcess = Find-GameProcess
if (-not $gameProcess -and $Mode -eq 'launch') {
    $gameProcess = Start-Process -FilePath $GamePath -WorkingDirectory (Split-Path -Parent $GamePath) -PassThru
    Start-Sleep -Milliseconds 750
}
if (-not $gameProcess) { throw 'Game.exe is not running. Start it or use -Mode launch.' }
$gameHandle = Open-GameProcess $gameProcess
try {
    Show-Status $gameProcess
    if ($Mode -eq 'menu' -or $Mode -eq 'launch') { Invoke-DebugMenu $gameProcess $gameHandle }
    elseif ($Mode -eq 'console') { Invoke-BridgeConsole $gameProcess $gameHandle }
    elseif ($Mode -eq 'invuln-on') { Set-InvulnerabilityState $gameHandle $true }
    elseif ($Mode -eq 'invuln-off') { Set-InvulnerabilityState $gameHandle $false }
    elseif ($Mode -eq 'invuln-status') {
        Write-BridgeLog ('Invulnerability {0}' -f $(if (Get-InvulnerabilityState $gameHandle) { 'ON' } else { 'OFF' }))
    }
    elseif ($Mode -eq 'cheat-status') { Write-CheatStatus $gameHandle }
    elseif ($Mode -eq 'health-on') { Set-InfiniteHealthState $gameHandle $true }
    elseif ($Mode -eq 'health-off') { Set-InfiniteHealthState $gameHandle $false }
    elseif ($Mode -eq 'health-status') {
        Write-BridgeLog ('Infinite health {0}' -f $(if (Get-InfiniteHealthState $gameHandle) { 'ON' } else { 'OFF' }))
    }
    elseif ($Mode -eq 'onehit-on') { Set-DeathBlowState $gameHandle $true }
    elseif ($Mode -eq 'onehit-off') { Set-DeathBlowState $gameHandle $false }
    elseif ($Mode -eq 'onehit-status') {
        Write-BridgeLog ('One-hit kill (experimental) {0}' -f $(if (Get-DeathBlowState $gameHandle) { 'ON' } else { 'OFF' }))
    }
} finally {
    [FofNative]::CloseHandle($gameHandle) | Out-Null
}
