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
    [ValidateSet('check', 'ports', 'test', 'build', 'chip-info', 'flash', 'monitor', 'all')]
    [string]$Task,

    [string]$Port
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

switch ($Task) {
    'check'     { Invoke-Check }
    'ports'     { Invoke-Ports }
    'test'      { Invoke-HostTests }
    'build'     { Invoke-FirmwareBuild }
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
