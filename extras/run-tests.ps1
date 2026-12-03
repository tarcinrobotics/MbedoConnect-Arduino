<#
.SYNOPSIS
  Compiles and runs the host-native MbedoConnect C++ unit test suite using MSVC (cl.exe) or g++.
#>
param(
  [string]$ArduinoJsonInclude = ''
)

$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RepoRoot = Split-Path -Parent $ScriptDir
$TestDir = Join-Path $ScriptDir 'tests'
$MockDir = Join-Path $TestDir 'mock'
$SrcDir = Join-Path $RepoRoot 'src'
$OutDir = Join-Path $env:TEMP 'MbedoConnect-unit-tests'

New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

if ([string]::IsNullOrWhiteSpace($ArduinoJsonInclude)) {
  $docsDir = [Environment]::GetFolderPath('MyDocuments')
  $candidates = @()
  if (-not [string]::IsNullOrWhiteSpace($docsDir)) {
    $candidates += (Join-Path $docsDir 'Arduino\libraries\ArduinoJson\src')
  }
  $candidates += @(
    "$env:USERPROFILE\OneDrive\Documents\Arduino\libraries\ArduinoJson\src",
    "$env:USERPROFILE\Documents\Arduino\libraries\ArduinoJson\src",
    "$env:LOCALAPPDATA\Arduino15\libraries\ArduinoJson\src",
    (Join-Path $RepoRoot '.pio\libdeps\esp32\ArduinoJson\src')
  )
  $ArduinoJsonInclude = $candidates | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
}

if (-not $ArduinoJsonInclude -or -not (Test-Path $ArduinoJsonInclude)) {
  throw 'ArduinoJson include folder not found. Pass -ArduinoJsonInclude <path>.'
}

$outExe = Join-Path $OutDir 'mbedoconnect_tests.exe'

$gpp = Get-Command 'g++' -ErrorAction SilentlyContinue
if ($gpp) {
  Write-Host "[Tests] Compiling with g++ ($($gpp.Source))..." -ForegroundColor Cyan
  & $gpp.Source -std=c++17 -Wall -Wextra `
    -I"$MockDir" -I"$SrcDir" -I"$ArduinoJsonInclude" `
    "$TestDir\test_main.cpp" "$SrcDir\MbedoConnect.cpp" "$SrcDir\MbedoHttpTransport.cpp" `
    -o "$outExe"
  if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
} else {
  $cl = Get-Command 'cl.exe' -ErrorAction SilentlyContinue
  $vcvarsCandidates = @(
    'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat',
    'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat',
    'C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat',
    'C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat',
    'C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
  )
  $vcvars = $vcvarsCandidates | Where-Object { Test-Path $_ } | Select-Object -First 1

  if ($vcvars) {
    Write-Host "[Tests] Compiling with MSVC ($vcvars)..." -ForegroundColor Cyan
    $cmd = "call `"$vcvars`" >nul && cl /nologo /EHsc /std:c++17 /W3 /D_CRT_SECURE_NO_WARNINGS /I`"$MockDir`" /I`"$SrcDir`" /I`"$ArduinoJsonInclude`" /Fo`"$OutDir\\`" /Fe`"$outExe`" `"$TestDir\test_main.cpp`" `"$SrcDir\MbedoConnect.cpp`" `"$SrcDir\MbedoHttpTransport.cpp`""
    cmd.exe /c $cmd
    if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
  } elseif ($cl) {
    Write-Host "[Tests] Compiling with cl.exe ($($cl.Source))..." -ForegroundColor Cyan
    & $cl.Source /nologo /EHsc /std:c++17 /W3 /I"$MockDir" /I"$SrcDir" /I"$ArduinoJsonInclude" /Fo"$OutDir\\" /Fe"$outExe" "$TestDir\test_main.cpp" "$SrcDir\MbedoConnect.cpp" "$SrcDir\MbedoHttpTransport.cpp"
    if ($LASTEXITCODE -ne 0) { throw 'Test compilation failed.' }
  } else {
    throw 'Neither g++ nor MSVC cl.exe was found.'
  }
}

Write-Host "[Tests] Running $outExe..." -ForegroundColor Cyan
& $outExe
if ($LASTEXITCODE -ne 0) { throw "Unit tests failed with exit code $LASTEXITCODE." }
