<#
.SYNOPSIS
  Locally compile-verifies MbedoConnect example sketches using arduino-cli (saving GitHub Actions minutes).

.USAGE
  powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1
  powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -Board esp32
  powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -InstallMissing
#>
param(
  [ValidateSet('all', 'esp32', 'esp8266', 'r4')]
  [string]$Board = 'all',
  [switch]$InstallMissing,
  [switch]$Strict
)

$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$LibraryRoot = Split-Path -Parent $ScriptDir

function Resolve-ArduinoCli {
  $cmd = Get-Command 'arduino-cli' -ErrorAction SilentlyContinue
  if ($cmd) { return $cmd.Source }

  $candidates = @(
    "$env:LOCALAPPDATA\Programs\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe",
    "$env:ProgramFiles\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe",
    "$env:LOCALAPPDATA\Arduino15\arduino-cli.exe"
  )
  foreach ($path in $candidates) {
    if (Test-Path $path) { return $path }
  }
  throw 'arduino-cli was not found in PATH or Arduino IDE bundled resources.'
}

$ArduinoCli = Resolve-ArduinoCli
Write-Host "[MbedoConnect] Using CLI: $ArduinoCli" -ForegroundColor Cyan
Write-Host "[MbedoConnect] Library:   $LibraryRoot" -ForegroundColor Cyan

# Ensure ArduinoJson dependency exists locally
$libListJson = & $ArduinoCli lib list --format json | ConvertFrom-Json
$installedLibs = @()
if ($libListJson.installed_libraries) {
  $installedLibs = $libListJson.installed_libraries | ForEach-Object { $_.library.name }
}
if ($installedLibs -notcontains 'ArduinoJson') {
  if ($InstallMissing) {
    Write-Host '[MbedoConnect] Installing ArduinoJson...' -ForegroundColor Yellow
    & $ArduinoCli lib install ArduinoJson
  } else {
    throw 'ArduinoJson library is missing. Install it in Arduino IDE or re-run with -InstallMissing.'
  }
}

$coreListJson = & $ArduinoCli core list --format json | ConvertFrom-Json
$installedCores = @()
if ($coreListJson.platforms) {
  $installedCores = $coreListJson.platforms | ForEach-Object { $_.id }
} elseif ($coreListJson -is [System.Array]) {
  $installedCores = $coreListJson | ForEach-Object { $_.id }
}

$targets = @(
  @{
    Key      = 'esp32'
    Core     = 'esp32:esp32'
    Fqbn     = 'esp32:esp32:esp32'
    BoardUrl = 'https://espressif.github.io/arduino-esp32/package_esp32_index.json'
    Sketches = @(
      'examples/01_QuickStart_HTTPS',
      'examples/02_ZeroSecret_Preferences_Provision',
      'examples/03_Spaces_Appliance_Control',
      'examples/04_Modbus_RTU_Gateway',
      'examples/05_Modbus_TCP_Bridge',
      'examples/06_WebSocket_Realtime_Control',
      'examples/07_MQTT_Telemetry_And_LWT',
      'examples/08_EspNow_Mesh_Gateway',
      'examples/09_CAN_Bus_Telemetry_Bridge'
    )
  },
  @{
    Key      = 'esp8266'
    Core     = 'esp8266:esp8266'
    Fqbn     = 'esp8266:esp8266:nodemcuv2'
    BoardUrl = 'https://arduino.esp8266.com/stable/package_esp8266com_index.json'
    Sketches = @(
      'examples/01_QuickStart_HTTPS',
      'examples/03_Spaces_Appliance_Control',
      'examples/04_Modbus_RTU_Gateway',
      'examples/05_Modbus_TCP_Bridge',
      'examples/06_WebSocket_Realtime_Control',
      'examples/07_MQTT_Telemetry_And_LWT',
      'examples/08_EspNow_Mesh_Gateway'
    )
  },
  @{
    Key      = 'r4'
    Core     = 'arduino:renesas_uno'
    Fqbn     = 'arduino:renesas_uno:unor4wifi'
    BoardUrl = ''
    Sketches = @(
      'examples/01_QuickStart_HTTPS',
      'examples/03_Spaces_Appliance_Control',
      'examples/04_Modbus_RTU_Gateway',
      'examples/05_Modbus_TCP_Bridge',
      'examples/06_WebSocket_Realtime_Control',
      'examples/07_MQTT_Telemetry_And_LWT',
      'examples/09_CAN_Bus_Telemetry_Bridge'
    )
  }
)

if ($Board -ne 'all') {
  $targets = @($targets | Where-Object { $_.Key -eq $Board })
}

$compiled = 0
$skipped = 0

foreach ($target in $targets) {
  if ($installedCores -notcontains $target.Core) {
    if ($InstallMissing) {
      Write-Host "[MbedoConnect] Installing core $($target.Core)..." -ForegroundColor Yellow
      if ($target.BoardUrl) {
        & $ArduinoCli core update-index --additional-urls $target.BoardUrl
        & $ArduinoCli core install $target.Core --additional-urls $target.BoardUrl
      } else {
        & $ArduinoCli core update-index
        & $ArduinoCli core install $target.Core
      }
      $installedCores += $target.Core
    } elseif ($Strict) {
      throw "Required board core '$($target.Core)' is not installed locally. Re-run with -InstallMissing."
    } else {
      Write-Host "[SKIP] Core $($target.Core) not installed locally (pass -InstallMissing to install)." -ForegroundColor DarkYellow
      $skipped += $target.Sketches.Count
      continue
    }
  }

  foreach ($relSketch in $target.Sketches) {
    $sketchPath = Join-Path $LibraryRoot $relSketch
    Write-Host "[COMPILE] $($target.Fqbn) -> $relSketch" -ForegroundColor Green
    & $ArduinoCli compile --fqbn $target.Fqbn --library $LibraryRoot $sketchPath
    if ($LASTEXITCODE -ne 0) {
      throw "Compilation failed for $relSketch ($($target.Fqbn))."
    }
    $compiled++
  }
}

Write-Host ""
Write-Host "Local verification summary: $compiled compiled, $skipped skipped." -ForegroundColor Cyan
if ($compiled -eq 0) {
  throw 'No sketches compiled. Install at least one target board core or pass -InstallMissing.'
}
