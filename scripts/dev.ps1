<#
.SYNOPSIS
    SevenChord development helper (PowerShell 7, Windows).

.DESCRIPTION
    Wraps the ESP-IDF environment and the common tasks of the project. It never
    runs erase-flash, eFuse, Secure Boot or Flash Encryption commands.

    Tasks:
      check      Verify the toolchain and print versions.
      ports      List serial ports and USB-UART bridges (with driver status).
      test       Build and run the host tests (CMake + CTest).
      build      Build the firmware for the esp32 target.
      chip-info  Read-only: esptool chip_id and flash_id. Requires -Port.
      flash      Flash the firmware (no erase). Requires -Port.
      monitor    Open the serial monitor (needs an interactive terminal). Requires -Port.
      sim-build  Build the QEMU simulation profile (build-qemu, sdkconfig.qemu).
      sim        Run the simulation in QEMU and check the MIDI stream for stuck notes.
      sim-check  Re-check a saved simulation log (-LogFile), e.g. build-qemu/sim-run.log.
      all        check, test and build.

    Environment overrides:
      SEVENCHORD_IDF_PATH      ESP-IDF checkout (default C:\Espressif\frameworks\esp-idf-v5.5.6)
      SEVENCHORD_HOST_GCC_DIR  Directory of the host gcc (default C:\msys64\mingw64\bin)

.EXAMPLE
    .\scripts\dev.ps1 check
    .\scripts\dev.ps1 chip-info -Port COM5
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory, Position = 0)]
    [ValidateSet('check', 'ports', 'test', 'build', 'sim-build', 'sim', 'sim-check', 'chip-info', 'flash', 'monitor', 'all')]
    [string]$Task,

    [string]$Port,

    [int]$SimSeconds = 90,

    [string]$LogFile
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$ExpectedIdfTag = 'v5.5.6'
$IdfPath = if ($env:SEVENCHORD_IDF_PATH) { $env:SEVENCHORD_IDF_PATH } else { 'C:\Espressif\frameworks\esp-idf-v5.5.6' }
$HostGccDir = if ($env:SEVENCHORD_HOST_GCC_DIR) { $env:SEVENCHORD_HOST_GCC_DIR } else { 'C:\msys64\mingw64\bin' }
$Root = Split-Path -Parent $PSScriptRoot

function Invoke-Native {
    param([Parameter(Mandatory)][string]$Exe, [string[]]$Arguments = @())
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "'$Exe $($Arguments -join ' ')' failed with exit code $LASTEXITCODE"
    }
}

function Initialize-Idf {
    if (-not (Test-Path -LiteralPath (Join-Path $IdfPath 'export.ps1'))) {
        throw "ESP-IDF not found at '$IdfPath'. Install it as described in DEVELOPMENT.md or set SEVENCHORD_IDF_PATH."
    }
    . (Join-Path $IdfPath 'export.ps1') *> $null
    if (-not (Get-Command idf.py -ErrorAction SilentlyContinue)) {
        throw "export.ps1 ran but idf.py is not on PATH. Run '$IdfPath\install.ps1 esp32' first."
    }
}

function Assert-Port {
    if (-not $Port) { throw "This task requires -Port (for example -Port COM5). Run 'ports' to list them." }
    if ($Port -notmatch '^COM\d+$') { throw "Invalid port '$Port'. Expected something like COM5." }
    if ($Port -notin [System.IO.Ports.SerialPort]::GetPortNames()) {
        throw "Port $Port is not present. Run 'ports' to see what is connected."
    }
}

function Invoke-Check {
    . Initialize-Idf
    $tag = (git -C $IdfPath describe --tags --exact-match 2>$null)
    Write-Host "ESP-IDF tag      : $tag (expected $ExpectedIdfTag)"
    if ($tag -ne $ExpectedIdfTag) { Write-Warning "ESP-IDF is not $ExpectedIdfTag." }
    Write-Host "idf.py           : $(idf.py --version)"
    Write-Host "python           : $(python --version)"
    Write-Host "cmake            : $((cmake --version | Select-Object -First 1))"
    Write-Host "ninja            : $(ninja --version)"
    Write-Host "xtensa gcc       : $((xtensa-esp32-elf-gcc --version | Select-Object -First 1))"
    Write-Host "component manager: $(compote version)"
    $gcc = Join-Path $HostGccDir 'gcc.exe'
    if (Test-Path -LiteralPath $gcc) {
        Write-Host "host gcc         : $((& $gcc --version | Select-Object -First 1))"
    } else {
        Write-Warning "Host gcc not found at '$gcc' (needed only for 'test'). Set SEVENCHORD_HOST_GCC_DIR."
    }
    Write-Host "git              : $(git --version)"
}

function Invoke-Ports {
    $names = [System.IO.Ports.SerialPort]::GetPortNames()
    Write-Host ("Serial ports: " + $(if ($names) { $names -join ', ' } else { '(none)' }))
    $bridges = Get-CimInstance Win32_PnPEntity |
        Where-Object { $_.DeviceID -match 'VID_10C4&PID_EA60|VID_1A86&PID_(7523|55D4)|VID_0403&PID_6001' }
    if (-not $bridges) {
        Write-Host 'No known USB-UART bridge (CP210x, CH340/CH9102, FTDI) detected. Check the cable (data cable) and the USB port.'
        return
    }
    foreach ($b in $bridges) {
        Write-Host ("Bridge: {0} | status {1} | problem code {2} | {3}" -f $b.Name, $b.Status, $b.ConfigManagerErrorCode, $b.DeviceID)
        if ($b.ConfigManagerErrorCode -eq 28) {
            Write-Warning 'Problem code 28: the USB-UART driver is not installed. Install the vendor driver (see DEVELOPMENT.md), then replug the board.'
        }
    }
}

function Invoke-HostTests {
    . Initialize-Idf
    if (-not (Test-Path -LiteralPath (Join-Path $HostGccDir 'gcc.exe'))) {
        throw "Host gcc not found in '$HostGccDir'. Set SEVENCHORD_HOST_GCC_DIR."
    }
    $gccPath = (Join-Path $HostGccDir 'gcc.exe') -replace '\\', '/'
    # Keep the MSYS2 directory last so ESP-IDF tools keep priority.
    $env:PATH = "$env:PATH;$HostGccDir"
    Push-Location $Root
    try {
        Invoke-Native cmake @('-S', 'tests/host', '-B', 'build-host', '-G', 'Ninja', "-DCMAKE_C_COMPILER=$gccPath")
        Invoke-Native cmake @('--build', 'build-host')
        Invoke-Native ctest @('--test-dir', 'build-host', '--output-on-failure')
    } finally { Pop-Location }
}

function Invoke-FirmwareBuild {
    . Initialize-Idf
    Push-Location $Root
    try {
        if (-not (Test-Path -LiteralPath 'sdkconfig')) { Invoke-Native idf.py @('set-target', 'esp32') }
        Invoke-Native idf.py @('build')
    } finally { Pop-Location }
}

function Invoke-ChipInfo {
    Assert-Port
    . Initialize-Idf
    Invoke-Native python @('-m', 'esptool', '--chip', 'esp32', '-p', $Port, 'chip_id')
    Invoke-Native python @('-m', 'esptool', '--chip', 'esp32', '-p', $Port, 'flash_id')
}

$SimBuildDir = 'build-qemu'

function Get-SimIdfArgs {
    # Layered configuration: the normal defaults, then the simulation overrides.
    return @('-B', $SimBuildDir, '-D', "SDKCONFIG=$SimBuildDir/sdkconfig",
             '-D', 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.qemu')
}

function Invoke-SimBuild {
    . Initialize-Idf
    Push-Location $Root
    try {
        $idfArgs = Get-SimIdfArgs
        Invoke-Native idf.py ($idfArgs + @('build'))
    } finally { Pop-Location }
}

# Replay the MIDI the firmware "sent" (logged by the simulation transport) through a model of
# a synthesizer and report anything that would leave a note stuck.
function Test-SimMidiStream {
    param([string[]]$Lines)

    $sounding = @{}
    $stats = [ordered]@{ NoteOn = 0; NoteOff = 0; OrphanOff = 0; AllNotesOff = 0; ProgramChange = 0; Volume = 0 }
    foreach ($line in $Lines) {
        if ($line -notmatch 'SIM tx ([0-9a-f]{2}) ([0-9a-f]{2}) ([0-9a-f]{2})') { continue }
        $status = [Convert]::ToInt32($Matches[1], 16)
        $d1 = [Convert]::ToInt32($Matches[2], 16)
        $d2 = [Convert]::ToInt32($Matches[3], 16)
        $type = $status -band 0xF0
        $ch = $status -band 0x0F
        $key = "$ch/$d1"
        if ($type -eq 0x90 -and $d2 -gt 0) {
            $stats.NoteOn++
            $sounding[$key] = 1 + [int]($sounding[$key])
        } elseif ($type -eq 0x80 -or $type -eq 0x90) {
            $stats.NoteOff++
            if ([int]($sounding[$key]) -gt 0) { $sounding[$key]-- } else { $stats.OrphanOff++ }
        } elseif ($type -eq 0xB0 -and $d1 -eq 123) {
            $stats.AllNotesOff++
            foreach ($k in @($sounding.Keys)) { if ($k -like "$ch/*") { $sounding[$k] = 0 } }
        } elseif ($type -eq 0xB0 -and $d1 -eq 7) {
            $stats.Volume++
        } elseif ($type -eq 0xC0) {
            $stats.ProgramChange++
        }
    }
    $stuck = @($sounding.GetEnumerator() | Where-Object { $_.Value -gt 0 })
    return [pscustomobject]@{ Stats = $stats; Stuck = $stuck }
}

# Check a simulation log; throws when anything is wrong. Usable on any saved log (sim-check).
function Assert-SimLog {
    param([string[]]$Lines, [bool]$ScriptFinished, [int]$Seconds)

    $failures = @()
    if (-not $ScriptFinished) { $failures += "the script did not finish within $Seconds s ('SIM: script complete' missing)" }
    foreach ($needle in 'instrument ready', 'MIDI link up', 'MIDI link down') {
        if (-not ($Lines -match [regex]::Escape($needle))) { $failures += "expected log line missing: '$needle'" }
    }
    $crash = @($Lines | Where-Object { $_ -match 'Guru Meditation|abort\(\)|Backtrace:|assert failed|Task watchdog|stack overflow|Rebooting' })
    if ($crash.Count -gt 0) { $failures += "crash or reboot markers found: $($crash[0])" }
    $errors = @($Lines | Where-Object { $_ -match '^E \(' })
    if ($errors.Count -gt 0) { $failures += "$($errors.Count) error log line(s), first: $($errors[0])" }

    $result = Test-SimMidiStream -Lines $Lines
    Write-Host ("MIDI stream: {0}" -f (($result.Stats.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" }) -join ' '))
    if ($result.Stats.NoteOn -eq 0) { $failures += 'no Note On was transmitted' }
    if ($result.Stats.NoteOn -gt 0 -and $result.Stats.NoteOff -eq 0) { $failures += 'Note On without any Note Off' }
    if ($result.Stats.AllNotesOff -lt 2) { $failures += 'expected All Notes Off (CC 123) on each reconnection' }
    if ($result.Stats.ProgramChange -lt 2) { $failures += 'expected a Program Change on each reconnection' }
    if ($result.Stuck.Count -gt 0) {
        $failures += ('stuck notes at the end: ' + (($result.Stuck | ForEach-Object { $_.Key }) -join ', '))
    }

    if ($failures.Count -gt 0) {
        $failures | ForEach-Object { Write-Host "FAIL: $_" -ForegroundColor Red }
        throw 'The simulation check failed.'
    }
    Write-Host 'PASS: boot, tasks, MIDI stream (no stuck notes), no crash, no error logs.' -ForegroundColor Green
}

function Invoke-Sim {
    . Initialize-Idf
    if (-not (Test-Path -LiteralPath (Join-Path $Root "$SimBuildDir\sevenchord.bin"))) {
        throw "No simulation build found. Run '.\scripts\dev.ps1 sim-build' first."
    }
    if (-not (Get-Command qemu-system-xtensa -ErrorAction SilentlyContinue)) {
        throw "qemu-system-xtensa not found. Install it with: python `$env:IDF_PATH\tools\idf_tools.py install qemu-xtensa"
    }

    $logDir = Join-Path $Root $SimBuildDir
    $log = Join-Path $logDir 'sim-run.log'
    Remove-Item -LiteralPath $log -ErrorAction SilentlyContinue
    $idfPy = Join-Path $IdfPath 'tools\idf.py'
    $idfArgs = (Get-SimIdfArgs) | ForEach-Object { if ($_ -match ';') { "`"$_`"" } else { $_ } }
    $proc = Start-Process -FilePath python -WorkingDirectory $Root -PassThru -WindowStyle Hidden `
        -ArgumentList (@("`"$idfPy`"") + $idfArgs + @('qemu')) `
        -RedirectStandardOutput $log -RedirectStandardError "$log.err"

    $deadline = (Get-Date).AddSeconds($SimSeconds)
    $done = $false
    while ((Get-Date) -lt $deadline) {
        Start-Sleep -Seconds 1
        if ((Test-Path -LiteralPath $log) -and (Select-String -Path $log -Pattern 'SIM: script complete' -Quiet)) { $done = $true; break }
        if ($proc.HasExited) { break }
    }
    # Stop QEMU and the idf.py wrapper (the guest never exits by itself).
    Get-CimInstance Win32_Process | Where-Object { $_.Name -like 'qemu-system-xtensa*' } |
        ForEach-Object { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue }
    if (-not $proc.HasExited) { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue }

    $lines = @(Get-Content -LiteralPath $log -ErrorAction SilentlyContinue)
    Write-Host "Simulation log: $log ($($lines.Count) lines)"
    Assert-SimLog -Lines $lines -ScriptFinished $done -Seconds $SimSeconds
}

switch ($Task) {
    'check'     { Invoke-Check }
    'ports'     { Invoke-Ports }
    'test'      { Invoke-HostTests }
    'build'     { Invoke-FirmwareBuild }
    'sim-build' { Invoke-SimBuild }
    'sim'       { Invoke-Sim }
    'sim-check' {
        if (-not $LogFile) { throw 'sim-check requires -LogFile.' }
        $saved = @(Get-Content -LiteralPath $LogFile)
        $finished = ($saved -match 'SIM: script complete').Count -gt 0
        Assert-SimLog -Lines $saved -ScriptFinished $finished -Seconds 0
    }
    'chip-info' { Invoke-ChipInfo }
    'flash'     {
        Assert-Port; . Initialize-Idf
        Push-Location $Root
        try { Invoke-Native idf.py @('-p', $Port, 'flash') } finally { Pop-Location }
    }
    'monitor'   {
        Assert-Port; . Initialize-Idf
        Push-Location $Root
        try { Invoke-Native idf.py @('-p', $Port, 'monitor') } finally { Pop-Location }
    }
    'all'       { Invoke-Check; Invoke-HostTests; Invoke-FirmwareBuild }
}
