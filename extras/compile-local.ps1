<#
.SYNOPSIS
  Locally compile-verifies MbedoConnect sketches using arduino-cli with build caching,
  smoke/full suites, and parallel per-board compilation.

.USAGE
  # Fast smoke check (01_QuickStart_HTTPS + unified MbedoSmokeTest across all boards in parallel):
  powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1

  # Full regression check across all 25 example/board combinations:
  powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -Suite full

  # Single board or auto-install missing cores + ArduinoJson:
  powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -Board esp32
  powershell -ExecutionPolicy Bypass -File extras/compile-local.ps1 -InstallMissing
#>
param(
  [ValidateSet('all', 'esp32', 'esp8266', 'r4', 'avr', 'rp2040', 'samd', 'stm32')]
  [string]$Board = 'all',
  [ValidateSet('smoke', 'full')]
  [string]$Suite = 'smoke',
  [switch]$InstallMissing,
  [switch]$Strict,
  [switch]$Sequential,
  [switch]$CleanCache
)

$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$LibraryRoot = Split-Path -Parent $ScriptDir
$BuildCacheRoot = Join-Path $env:TEMP 'MbedoConnect-build-cache'

if ($CleanCache -and (Test-Path $BuildCacheRoot)) {
  Remove-Item -Path $BuildCacheRoot -Recurse -Force
}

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
Write-Host "[MbedoConnect] Using CLI:   $ArduinoCli" -ForegroundColor Cyan
Write-Host "[MbedoConnect] Library:     $LibraryRoot" -ForegroundColor Cyan
Write-Host "[MbedoConnect] Suite/Cache: $Suite ($BuildCacheRoot)" -ForegroundColor Cyan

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

$smokeSketches = @(
  'examples/01_QuickStart_HTTPS',
  'extras/smoke/MbedoSmokeTest'
)

$targets = @(
  @{
    Key      = 'esp32'
    Core     = 'esp32:esp32'
    Fqbn     = 'esp32:esp32:esp32'
    BoardUrl = 'https://espressif.github.io/arduino-esp32/package_esp32_index.json'
    Sketches = if ($Suite -eq 'smoke') { $smokeSketches } else {
      @(
        'examples/01_QuickStart_HTTPS',
        'examples/02_ZeroSecret_Preferences_Provision',
        'examples/03_Spaces_Appliance_Control',
        'examples/04_Modbus_RTU_Gateway',
        'examples/05_Modbus_TCP_Bridge',
        'examples/06_WebSocket_Realtime_Control',
        'examples/07_MQTT_Telemetry_And_LWT',
        'examples/08_EspNow_Mesh_Gateway',
        'examples/09_CAN_Bus_Telemetry_Bridge',
        'examples/10_HTTPS_OTA_And_CaptivePortal',
        'examples/12_USB_Serial_Bridge',
        'examples/13_CoAP_Edge_Telemetry',
        'examples/14_BLE_Provisioning',
        'examples/15_LoRa_Gateway_And_Node',
        'examples/16_LocalWebServer_And_SoftAP'
      )
    }
  },
  @{
    Key      = 'esp8266'
    Core     = 'esp8266:esp8266'
    Fqbn     = 'esp8266:esp8266:nodemcuv2'
    BoardUrl = 'https://arduino.esp8266.com/stable/package_esp8266com_index.json'
    Sketches = if ($Suite -eq 'smoke') { $smokeSketches } else {
      @(
        'examples/01_QuickStart_HTTPS',
        'examples/03_Spaces_Appliance_Control',
        'examples/04_Modbus_RTU_Gateway',
        'examples/05_Modbus_TCP_Bridge',
        'examples/06_WebSocket_Realtime_Control',
        'examples/07_MQTT_Telemetry_And_LWT',
        'examples/08_EspNow_Mesh_Gateway',
        'examples/10_HTTPS_OTA_And_CaptivePortal',
        'examples/12_USB_Serial_Bridge',
        'examples/13_CoAP_Edge_Telemetry',
        'examples/15_LoRa_Gateway_And_Node',
        'examples/16_LocalWebServer_And_SoftAP'
      )
    }
  },
  @{
    Key      = 'r4'
    Core     = 'arduino:renesas_uno'
    Fqbn     = 'arduino:renesas_uno:unor4wifi'
    BoardUrl = ''
    Sketches = if ($Suite -eq 'smoke') { $smokeSketches } else {
      @(
        'examples/01_QuickStart_HTTPS',
        'examples/03_Spaces_Appliance_Control',
        'examples/04_Modbus_RTU_Gateway',
        'examples/05_Modbus_TCP_Bridge',
        'examples/06_WebSocket_Realtime_Control',
        'examples/07_MQTT_Telemetry_And_LWT',
        'examples/09_CAN_Bus_Telemetry_Bridge',
        'examples/12_USB_Serial_Bridge',
        'examples/13_CoAP_Edge_Telemetry',
        'examples/15_LoRa_Gateway_And_Node'
      )
    }
  },
  @{
    Key      = 'avr'
    Core     = 'arduino:avr'
    Fqbn     = 'arduino:avr:mega'
    BoardUrl = ''
    Sketches = if ($installedLibs -contains 'Ethernet' -and $Suite -eq 'full') {
      @('examples/12_USB_Serial_Bridge', 'examples/11_Ethernet_W5500_And_STM32')
    } else {
      @('examples/12_USB_Serial_Bridge')
    }
  },
  @{
    Key      = 'rp2040'
    Core     = 'rp2040:rp2040'
    Fqbn     = 'rp2040:rp2040:rpipicow'
    BoardUrl = 'https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json'
    Sketches = if ($Suite -eq 'smoke') { $smokeSketches } else {
      @(
        'examples/01_QuickStart_HTTPS',
        'examples/03_Spaces_Appliance_Control',
        'examples/04_Modbus_RTU_Gateway',
        'examples/05_Modbus_TCP_Bridge',
        'examples/06_WebSocket_Realtime_Control',
        'examples/07_MQTT_Telemetry_And_LWT',
        'examples/12_USB_Serial_Bridge',
        'examples/13_CoAP_Edge_Telemetry',
        'examples/15_LoRa_Gateway_And_Node'
      )
    }
  },
  @{
    Key      = 'samd'
    Core     = 'arduino:samd'
    Fqbn     = 'arduino:samd:nano_33_iot'
    BoardUrl = ''
    Sketches = if ($installedLibs -contains 'WiFiNINA' -and $Suite -eq 'full') {
      @(
        'examples/01_QuickStart_HTTPS',
        'examples/03_Spaces_Appliance_Control',
        'examples/06_WebSocket_Realtime_Control',
        'examples/07_MQTT_Telemetry_And_LWT',
        'examples/12_USB_Serial_Bridge',
        'examples/13_CoAP_Edge_Telemetry',
        'examples/15_LoRa_Gateway_And_Node'
      )
    } else {
      @('examples/12_USB_Serial_Bridge')
    }
  },
  @{
    Key      = 'stm32'
    Core     = 'STMicroelectronics:stm32'
    Fqbn     = 'STMicroelectronics:stm32:GenF4:pnum=BLACKPILL_F411CE'
    BoardUrl = 'https://github.com/stm32duino/BoardManagerFiles/raw/main/package_stmicroelectronics_index.json'
    Sketches = if ($installedLibs -contains 'Ethernet' -and $Suite -eq 'full') {
      @('examples/12_USB_Serial_Bridge', 'examples/11_Ethernet_W5500_And_STM32')
    } else {
      @('examples/12_USB_Serial_Bridge')
    }
  }
)

if ($Board -ne 'all') {
  $targets = @($targets | Where-Object { $_.Key -eq $Board })
}

$activeTargets = @()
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
  $activeTargets += $target
}

if ($activeTargets.Count -eq 0) {
  throw 'No sketches compiled. Install at least one target board core or pass -InstallMissing.'
}

$compiled = 0
$swTotal = [System.Diagnostics.Stopwatch]::StartNew()

if (-not $Sequential -and $activeTargets.Count -gt 1) {
  Write-Host "[MbedoConnect] Compiling $($activeTargets.Count) board targets in parallel..." -ForegroundColor Cyan
  $jobs = @()
  foreach ($target in $activeTargets) {
    $jobs += Start-Job -Name "compile-$($target.Key)" -ScriptBlock {
      param($Cli, $LibRoot, $CacheRoot, $TargetObj)
      $count = 0
      foreach ($relSketch in $TargetObj.Sketches) {
        $sketchPath = Join-Path $LibRoot $relSketch
        $sketchName = Split-Path -Leaf $relSketch
        $buildPath = Join-Path (Join-Path $CacheRoot $TargetObj.Key) $sketchName
        New-Item -ItemType Directory -Path $buildPath -Force | Out-Null
        $fqbn = $TargetObj.Fqbn
        if ($TargetObj.Key -eq 'esp32' -and $relSketch -eq 'examples/14_BLE_Provisioning') {
          $fqbn = 'esp32:esp32:esp32:PartitionScheme=huge_app'
        }
        Write-Output "[COMPILE] $fqbn -> $relSketch"
        $out = & $Cli compile --fqbn $fqbn --library $LibRoot --build-path $buildPath --jobs 0 $sketchPath 2>&1
        $out | ForEach-Object { Write-Output $_ }
        if ($LASTEXITCODE -ne 0) {
          throw "Compilation failed for $relSketch ($($TargetObj.Fqbn))."
        }
        $count++
      }
      return $count
    } -ArgumentList $ArduinoCli, $LibraryRoot, $BuildCacheRoot, $target
  }

  $failed = @()
  foreach ($job in $jobs) {
    $null = Wait-Job -Job $job
    $jobOut = Receive-Job -Job $job 2>&1
    foreach ($line in $jobOut) {
      if ($line -is [int]) {
        $compiled += $line
      } else {
        Write-Host $line
      }
    }
    if ($job.State -ne 'Completed') {
      $failed += $job.Name
    }
    Remove-Job -Job $job -Force
  }

  if ($failed.Count -gt 0) {
    throw "Parallel compilation failed for: $($failed -join ', ')"
  }
} else {
  foreach ($target in $activeTargets) {
    foreach ($relSketch in $target.Sketches) {
      $sketchPath = Join-Path $LibraryRoot $relSketch
      $sketchName = Split-Path -Leaf $relSketch
      $buildPath = Join-Path (Join-Path $BuildCacheRoot $target.Key) $sketchName
      New-Item -ItemType Directory -Path $buildPath -Force | Out-Null
      $fqbn = $target.Fqbn
      if ($target.Key -eq 'esp32' -and $relSketch -eq 'examples/14_BLE_Provisioning') {
        $fqbn = 'esp32:esp32:esp32:PartitionScheme=huge_app'
      }
      Write-Host "[COMPILE] $fqbn -> $relSketch" -ForegroundColor Green
      & $ArduinoCli compile --fqbn $fqbn --library $LibraryRoot --build-path $buildPath --jobs 0 $sketchPath
      if ($LASTEXITCODE -ne 0) {
        throw "Compilation failed for $relSketch ($($target.Fqbn))."
      }
      $compiled++
    }
  }
}

$swTotal.Stop()
Write-Host ""
Write-Host "Local verification summary: $compiled compiled, $skipped skipped in $([math]::Round($swTotal.Elapsed.TotalSeconds, 1))s." -ForegroundColor Cyan
if ($compiled -eq 0) {
  throw 'No sketches compiled. Install at least one target board core or pass -InstallMissing.'
}
