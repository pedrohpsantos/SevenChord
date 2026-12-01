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
      sim-build  Build the QEMU simulation profile (build-qemu, profiles/sdkconfig.qemu).
      sim        Run the simulation in QEMU and check the MIDI stream for stuck notes.
      bench-build  Build the bench profile (build-bench, profiles/sdkconfig.bench): scripted input + diagnostics.
      bench-flash  Flash the bench build. Requires -Port.
      hw-build   Build the hardware-diagnostic profile (build-hw, profiles/sdkconfig.hw): real drivers + input log.
      hw-flash   Flash the hardware-diagnostic build. Requires -Port.
      cable-build  Build the cable profile (build-cable, profiles/sdkconfig.cable): no Bluetooth, PC plays through the cable.
      cable-flash  Flash the cable build. Requires -Port.
      speaker-build / speaker-flash  Standalone instrument with speaker, USB viewer and jingles.
      buzzer-build / buzzer-flash    Passive buzzer with BLE, USB viewer and softer startup volume.
      log        Time-limited serial capture: -Port COMx -Seconds N [-Reset] [-LogFile f].
      midi-monitor PC BLE MIDI monitor (-Seconds N [-LogFile f]); needs bleak, phone disconnected.
      pc-synth   Play the instrument on the PC through the USB serial MIDI mirror: -Port COMx [-Seconds N].
      pc-synth-test  Play a C major chord on the PC's Windows synthesizer (checks the PC's sound).
      live-view    Show chords and notes locally at http://127.0.0.1:8765 (-Port COM3).
      format       Format the C code (clang-format) and the Python tools (ruff) in place.
      format-check Fail if any file is not formatted.
      lint         format-check + clang-tidy on the core + ruff on the Python tools.
      test-san     Host tests with AddressSanitizer and UndefinedBehaviorSanitizer (clang).
      coverage     Host tests with coverage; fails below 98 % of lines or 95 % of branches.
      test-tools   pytest on the Python tools (tests/tools).
      verify       Everything above plus the plain host tests: what the CI pipeline runs.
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
    [ValidateSet('check', 'ports', 'test', 'build', 'sim-build', 'sim', 'sim-check', 'bench-build', 'bench-flash', 'hw-build', 'hw-flash', 'cable-build', 'cable-flash', 'speaker-build', 'speaker-flash', 'buzzer-build', 'buzzer-flash', 'live-view', 'log', 'midi-monitor', 'pc-synth', 'pc-synth-test', 'format', 'format-check', 'lint', 'test-san', 'coverage', 'test-tools', 'verify', 'chip-info', 'flash', 'monitor', 'all')]
    [string]$Task,

    [string]$Port,

    [int]$SimSeconds = 90,

    [string]$LogFile,

    [int]$Seconds = 60,

    [switch]$Reset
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
             '-D', 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/sdkconfig.qemu')
}

function Invoke-SimBuild {
    . Initialize-Idf
    Push-Location $Root
    try {
        $idfArgs = Get-SimIdfArgs
        Invoke-Native idf.py ($idfArgs + @('build'))
    } finally { Pop-Location }
}

# The simulation oracle (replays the MIDI the firmware "sent" through a synthesizer model and fails on a stuck
# note, a crash or an error) lives in tools/sim_check.py, so the CI pipeline runs exactly the same check.
function Assert-SimLog {
    param([Parameter(Mandatory)][string]$LogPath, [int]$Seconds = 0)
    Invoke-Native python @('-I', (Join-Path $Root 'tools\sim_check.py'), $LogPath, '--seconds', "$Seconds")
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

    if (-not (Test-Path -LiteralPath $log)) { throw "The simulation produced no log ($log)." }
    Assert-SimLog -LogPath $log -Seconds $SimSeconds
}

$BenchBuildDir = 'build-bench'

function Get-BenchIdfArgs {
    # sdkconfig.defaults first, then the bench overrides (scripted input + diagnostics).
    return @('-B', $BenchBuildDir, '-D', "SDKCONFIG=$BenchBuildDir/sdkconfig",
             '-D', 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/sdkconfig.bench')
}

function Get-HwIdfArgs {
    return @('-B', 'build-hw', '-D', 'SDKCONFIG=build-hw/sdkconfig',
             '-D', 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/sdkconfig.hw')
}

function Invoke-HwBuild {
    . Initialize-Idf
    Push-Location $Root
    try { Invoke-Native idf.py ((Get-HwIdfArgs) + @('build')) } finally { Pop-Location }
}

function Invoke-HwFlash {
    Assert-Port; . Initialize-Idf
    Push-Location $Root
    try { Invoke-Native idf.py ((Get-HwIdfArgs) + @('-p', $Port, 'flash')) } finally { Pop-Location }
}

function Invoke-AudioProfile {
    param([switch]$Buzzer, [switch]$Flash)
    if ($Flash) { Assert-Port }
    . Initialize-Idf
    $name = if ($Buzzer) { 'buzzer' } else { 'speaker' }
    $idfArgs = @('-B', "build-$name", '-D', "SDKCONFIG=build-$name/sdkconfig.tone",
                 '-D', "SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/sdkconfig.local-audio;profiles/sdkconfig.$name")
    if ($Flash) { $idfArgs += @('-p', $Port, 'flash') } else { $idfArgs += 'build' }
    Push-Location $Root
    try { Invoke-Native idf.py $idfArgs } finally { Pop-Location }
}

function Get-CableIdfArgs {
    return @('-B', 'build-cable', '-D', 'SDKCONFIG=build-cable/sdkconfig',
             '-D', 'SDKCONFIG_DEFAULTS=sdkconfig.defaults;profiles/sdkconfig.cable')
}

function Invoke-CableBuild {
    . Initialize-Idf
    Push-Location $Root
    try { Invoke-Native idf.py ((Get-CableIdfArgs) + @('build')) } finally { Pop-Location }
}

function Invoke-CableFlash {
    Assert-Port; . Initialize-Idf
    Push-Location $Root
    try { Invoke-Native idf.py ((Get-CableIdfArgs) + @('-p', $Port, 'flash')) } finally { Pop-Location }
}

function Invoke-BenchBuild {
    . Initialize-Idf
    Push-Location $Root
    try { Invoke-Native idf.py ((Get-BenchIdfArgs) + @('build')) } finally { Pop-Location }
}

function Invoke-BenchFlash {
    Assert-Port; . Initialize-Idf
    Push-Location $Root
    try { Invoke-Native idf.py ((Get-BenchIdfArgs) + @('-p', $Port, 'flash')) } finally { Pop-Location }
}

# Time-limited serial capture (never blocks forever). -Reset pulses EN first to catch the boot log.
function Invoke-SerialLog {
    Assert-Port; . Initialize-Idf
    $extra = @(); if ($Reset) { $extra = @('reset') }
    $cmd = @((Join-Path $Root 'tools\serial_capture.py'), $Port, "$Seconds") + $extra
    if ($LogFile) { python -I @cmd 2>&1 | Tee-Object -FilePath $LogFile } else { python -I @cmd }
}

# ---- Quality checks (no board needed) -------------------------------------------------------------
# The same checks run in the CI pipeline (.gitlab-ci.yml). clang-format, clang-tidy, ruff, pytest and gcovr are
# pinned in requirements-dev.txt (installed into build-tools\venv), so a formatting result is the same here and in
# CI. Only the sanitizer build needs a clang compiler: SEVENCHORD_CLANG_DIR (default C:\msys64\clang64\bin).
$ClangDir = if ($env:SEVENCHORD_CLANG_DIR) { $env:SEVENCHORD_CLANG_DIR } else { 'C:\msys64\clang64\bin' }

function Get-ClangTool {
    param([Parameter(Mandatory)][string]$Name)
    $exe = Join-Path $ClangDir "$Name.exe"
    if (-not (Test-Path -LiteralPath $exe)) { throw "$Name not found in '$ClangDir'. Install clang (MSYS2 clang64) or set SEVENCHORD_CLANG_DIR." }
    return $exe
}

# Python from the tools virtual environment with the pinned developer packages installed.
function Get-DevPython {
    $venv = Join-Path $Root 'build-tools\venv'
    $py = Join-Path $venv 'Scripts\python.exe'
    if (-not (Test-Path -LiteralPath $py)) { Invoke-Native python @('-m', 'venv', $venv) | Out-Host }
    & $py -c 'import pytest, ruff, gcovr' 2>$null | Out-Null
    $missing = ($LASTEXITCODE -ne 0)
    if (-not $missing) {
        $have = (& $py -m pip freeze 2>$null) -join ' '
        foreach ($line in (Get-Content (Join-Path $Root 'requirements-dev.txt') | Where-Object { $_ -match '^[^#]+==' })) {
            if ($have -notmatch [regex]::Escape($line.Trim())) { $missing = $true }
        }
    }
    if ($missing) {
        Invoke-Native $py @('-m', 'pip', 'install', '--disable-pip-version-check', '-r', (Join-Path $Root 'requirements-dev.txt')) | Out-Host
    }
    return $py
}

# A command-line tool installed by a pinned package of requirements-dev.txt.
function Get-DevTool {
    param([Parameter(Mandatory)][string]$Name)
    $py = Get-DevPython
    $exe = Join-Path (Split-Path -Parent $py) "$Name.exe"
    if (-not (Test-Path -LiteralPath $exe)) { throw "$Name not found next to $py. Run: $py -m pip install -r requirements-dev.txt" }
    return $exe
}

function Get-CSources {
    Push-Location $Root
    try { return @(git ls-files 'components/*.c' 'components/*.h' 'main/*.c' 'main/*.h' 'tests/host/*.c' 'tests/host/*.h' 'tests/board/*.c') } finally { Pop-Location }
}

function Initialize-HostToolchain {
    . Initialize-Idf
    $script:HostGcc = (Join-Path $HostGccDir 'gcc.exe') -replace '\\', '/'
    if (-not (Test-Path -LiteralPath $script:HostGcc)) { throw "Host gcc not found in '$HostGccDir'. Set SEVENCHORD_HOST_GCC_DIR." }
    $env:PATH = "$env:PATH;$HostGccDir"
}

function Invoke-FormatCheck {
    $fmt = Get-DevTool 'clang-format'
    $files = Get-CSources
    Push-Location $Root
    try {
        Invoke-Native $fmt (@('--dry-run', '--Werror') + $files)
        $py = Get-DevPython
        Invoke-Native $py @('-m', 'ruff', 'format', '--check', 'tools', 'tests/tools', 'tests/board')
    } finally { Pop-Location }
    Write-Host 'format: PASS'
}

function Invoke-Format {
    $fmt = Get-DevTool 'clang-format'
    $files = Get-CSources
    Push-Location $Root
    try {
        Invoke-Native $fmt (@('-i') + $files)
        $py = Get-DevPython
        Invoke-Native $py @('-m', 'ruff', 'format', 'tools', 'tests/tools', 'tests/board')
    } finally { Pop-Location }
}

function Invoke-Lint {
    Invoke-FormatCheck
    # The pip wheel of clang-tidy has no C library headers on Windows; the MSYS2 one finds them. (CI, on
    # Linux, installs the pinned wheel: see .gitlab-ci.yml.)
    $tidy = Get-ClangTool 'clang-tidy'
    Push-Location $Root
    try {
        $core = @(Get-ChildItem 'components/sevenchord_core' -Filter '*.c' | ForEach-Object { $_.FullName })
        Invoke-Native $tidy ($core + @('--', '-std=c11', '-Icomponents/sevenchord_core/include'))
        $py = Get-DevPython
        Invoke-Native $py @('-m', 'ruff', 'check', 'tools', 'tests/tools', 'tests/board')
    } finally { Pop-Location }
    Write-Host 'lint: PASS'
}

function Invoke-TestSanitizers {
    . Initialize-Idf
    $clang = (Get-ClangTool 'clang') -replace '\\', '/'
    Push-Location $Root
    try {
        Invoke-Native cmake @('-S', 'tests/host', '-B', 'build-san', '-G', 'Ninja', "-DCMAKE_C_COMPILER=$clang", '-DSC_SANITIZE=ON')
        Invoke-Native cmake @('--build', 'build-san')
        Invoke-Native ctest @('--test-dir', 'build-san', '--output-on-failure')
    } finally { Pop-Location }
}

function Invoke-Coverage {
    Initialize-HostToolchain
    $py = Get-DevPython
    Push-Location $Root
    try {
        Remove-Item -Recurse -Force build-cov -ErrorAction SilentlyContinue
        Invoke-Native cmake @('-S', 'tests/host', '-B', 'build-cov', '-G', 'Ninja', "-DCMAKE_C_COMPILER=$script:HostGcc", '-DSC_COVERAGE=ON')
        Invoke-Native cmake @('--build', 'build-cov')
        Invoke-Native ctest @('--test-dir', 'build-cov', '--output-on-failure')
        $gcov = (Join-Path $HostGccDir 'gcov.exe') -replace '\\', '/'
        # The thresholds are the same as in the CI pipeline; the uncovered lines are defensive branches.
        Invoke-Native $py @('-m', 'gcovr', '-r', '.', '--object-directory', 'build-cov', '--gcov-executable', $gcov,
            '--filter', '.*sevenchord_core/.*\.c', '--exclude-throw-branches', '--print-summary',
            '--fail-under-line', '98', '--fail-under-branch', '95')
    } finally { Pop-Location }
}

function Invoke-ToolTests {
    $py = Get-DevPython
    Push-Location $Root
    try { Invoke-Native $py @('-m', 'pytest') } finally { Pop-Location }
}

# Everything that needs no board and no firmware build: the checks the pipeline runs on every push.
function Invoke-Verify {
    Invoke-HostTests
    Invoke-TestSanitizers
    Invoke-ToolTests
    Invoke-Lint
    Invoke-Coverage
    Write-Host 'verify: all checks PASS'
}

# Virtual environment for the PC-side tools (pinned versions; build-tools\ is git-ignored by build-*/).
function Get-ToolsPython {
    $venv = Join-Path $Root 'build-tools\venv'
    $py = Join-Path $venv 'Scripts\python.exe'
    if (-not (Test-Path -LiteralPath $py)) {
        Write-Host "creating $venv"
        Invoke-Native python @('-m', 'venv', $venv) | Out-Host
    }
    & $py -c 'import serial, winrt.windows.devices.midi' 2>$null | Out-Null
    if ($LASTEXITCODE -ne 0) {
        $v = '4!10.0.28000.2957'
        Invoke-Native $py @('-m', 'pip', 'install', '--disable-pip-version-check', 'pyserial==3.5', 'winrt-runtime==4.2.1',
            "winrt-Windows.Devices.Midi==$v", "winrt-Windows.Devices.Enumeration==$v", "winrt-Windows.Foundation==$v",
            "winrt-Windows.Foundation.Collections==$v", "winrt-Windows.Storage.Streams==$v") | Out-Host
    }
    return $py
}

# Instrument on the PC without Bluetooth: the firmware mirrors every MIDI message on the USB serial
# port; this plays them on the Windows synthesizer. Always time-limited.
function Invoke-PcSynth {
    Assert-Port
    $py = Get-ToolsPython
    Invoke-Native $py @((Join-Path $Root 'tools\serial_midi_synth.py'), '--port', $Port, '--seconds', "$Seconds")
}

function Invoke-PcSynthTest {
    $py = Get-ToolsPython
    Invoke-Native $py @((Join-Path $Root 'tools\serial_midi_synth.py'), '--selftest')
    Invoke-Native $py @((Join-Path $Root 'tools\serial_midi_synth.py'), '--test-chord')
}

# PC-side BLE MIDI monitor (needs bleak; see DEVELOPMENT.md). The phone must be disconnected.
function Invoke-MidiMonitor {
    $py = if ($env:SEVENCHORD_BLE_PYTHON) { $env:SEVENCHORD_BLE_PYTHON } else { 'python' }
    & $py -c 'import bleak' 2>$null
    if ($LASTEXITCODE -ne 0) { throw "bleak not found for '$py'. Install it in a virtual environment (pip install bleak==3.1.0) and set SEVENCHORD_BLE_PYTHON." }
    $monitorArgs = @((Join-Path $Root 'tools\ble_midi_monitor.py'), '--seconds', "$Seconds", '--require-messages')
    if ($LogFile) { $monitorArgs += @('--log', $LogFile) }
    Invoke-Native $py $monitorArgs
}

switch ($Task) {
    'check'     { Invoke-Check }
    'ports'     { Invoke-Ports }
    'test'      { Invoke-HostTests }
    'build'     { Invoke-FirmwareBuild }
    'sim-build' { Invoke-SimBuild }
    'bench-build' { Invoke-BenchBuild }
    'bench-flash' { Invoke-BenchFlash }
    'hw-build'  { Invoke-HwBuild }
    'hw-flash'  { Invoke-HwFlash }
    'buzzer-build' { Invoke-AudioProfile -Buzzer }
    'buzzer-flash' { Invoke-AudioProfile -Buzzer -Flash }
    'speaker-build' { Invoke-AudioProfile }
    'speaker-flash' { Invoke-AudioProfile -Flash }
    'cable-build' { Invoke-CableBuild }
    'cable-flash' { Invoke-CableFlash }
    'log'       { Invoke-SerialLog }
    'midi-monitor' { Invoke-MidiMonitor }
    'pc-synth'  { Invoke-PcSynth }
    'live-view' {
        . Initialize-Idf
        if (-not $Port) { $Port = 'COM3' }
        Invoke-Native python @((Join-Path $Root 'tools/live_view.py'), '--port', $Port)
    }
    'pc-synth-test' { Invoke-PcSynthTest }
    'format'    { Invoke-Format }
    'format-check' { Invoke-FormatCheck }
    'lint'      { Invoke-Lint }
    'test-san'  { Invoke-TestSanitizers }
    'coverage'  { Invoke-Coverage }
    'test-tools' { Invoke-ToolTests }
    'verify'    { Invoke-Verify }
    'sim'       { Invoke-Sim }
    'sim-check' {
        if (-not $LogFile) { throw 'sim-check requires -LogFile.' }
        Assert-SimLog -LogPath $LogFile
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
