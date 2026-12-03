<#
.SYNOPSIS
  Verifies Arduino Library Manager compliance, compiles examples locally, optionally bumps
  the version in library.properties & README.md, commits, tags vX.Y.Z, and pushes to origin.

.USAGE
  # Compliance check + local compilation only (no git/version changes):
  powershell -ExecutionPolicy Bypass -File extras/release.ps1 -CheckOnly

  # Preview a patch release without modifying files or pushing:
  powershell -ExecutionPolicy Bypass -File extras/release.ps1 -Bump patch -DryRun

  # Bump patch version, compile, commit, create tag vX.Y.Z, and push origin main --tags:
  powershell -ExecutionPolicy Bypass -File extras/release.ps1 -Bump patch

  # Release an explicit version locally without pushing:
  powershell -ExecutionPolicy Bypass -File extras/release.ps1 -Version 1.2.0 -NoPush
#>
param(
  [string]$Version = '',
  [ValidateSet('none', 'patch', 'minor', 'major')]
  [string]$Bump = 'none',
  [ValidateSet('all', 'esp32', 'esp8266', 'r4', 'avr', 'rp2040', 'samd', 'stm32')]
  [string]$Board = 'all',
  [ValidateSet('smoke', 'full')]
  [string]$Suite = 'smoke',
  [switch]$InstallMissing,
  [switch]$StrictCompile,
  [switch]$SkipCompile,
  [switch]$CheckOnly,
  [switch]$NoPush,
  [switch]$DryRun,
  [switch]$AllowDirty,
  [switch]$AllowNonMain,
  [string]$Remote = 'origin',
  [string]$Branch = 'main',
  [string]$CommitMessage = ''
)

$ErrorActionPreference = 'Stop'

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$LibraryRoot = Split-Path -Parent $ScriptDir
$Utf8NoBom = [System.Text.UTF8Encoding]::new($false)

function Write-Step {
  param([string]$Message)
  Write-Host "`n[Release] $Message" -ForegroundColor Cyan
}

function Write-Ok {
  param([string]$Message)
  Write-Host "  [PASS] $Message" -ForegroundColor Green
}

function Write-Warn {
  param([string]$Message)
  Write-Host "  [WARN] $Message" -ForegroundColor Yellow
}

function Write-Fail {
  param([string]$Message)
  Write-Host "  [FAIL] $Message" -ForegroundColor Red
}

function Read-LibraryProperties {
  param([string]$Path)

  $props = [ordered]@{}
  $duplicates = @()
  $lines = [System.IO.File]::ReadAllLines($Path)
  foreach ($rawLine in $lines) {
    $line = $rawLine.Trim()
    if ([string]::IsNullOrWhiteSpace($line) -or $line.StartsWith('#')) {
      continue
    }
    $eqIdx = $line.IndexOf('=')
    if ($eqIdx -lt 1) {
      throw "Invalid line in library.properties (expected key=value): $rawLine"
    }
    $key = $line.Substring(0, $eqIdx).Trim()
    $val = $line.Substring($eqIdx + 1).Trim()
    if ($props.Contains($key)) {
      $duplicates += $key
    }
    $props[$key] = $val
  }

  return @{
    Properties = $props
    Duplicates = $duplicates
  }
}

function Test-ArduinoLibraryCompliance {
  param([string]$Root)

  Write-Step 'Checking Arduino Library Manager compliance...'
  $errors = [System.Collections.Generic.List[string]]::new()
  $warnings = [System.Collections.Generic.List[string]]::new()

  # 1. LICENSE
  $licensePath = @('LICENSE', 'LICENSE.txt', 'LICENSE.md') |
    ForEach-Object { Join-Path $Root $_ } |
    Where-Object { Test-Path $_ -PathType Leaf } |
    Select-Object -First 1

  if (-not $licensePath) {
    $errors.Add('Missing LICENSE file (LICENSE, LICENSE.txt, or LICENSE.md) in repository root.')
  } elseif ((Get-Item $licensePath).Length -eq 0) {
    $errors.Add("License file is empty: $licensePath")
  } else {
    Write-Ok "License present ($(Split-Path -Leaf $licensePath))"
  }

  # 2. library.properties
  $propsPath = Join-Path $Root 'library.properties'
  $props = $null
  if (-not (Test-Path $propsPath -PathType Leaf)) {
    $errors.Add('Missing library.properties in repository root.')
  } else {
    $rawBytes = [System.IO.File]::ReadAllBytes($propsPath)
    if ($rawBytes.Length -ge 3 -and $rawBytes[0] -eq 0xEF -and $rawBytes[1] -eq 0xBB -and $rawBytes[2] -eq 0xBF) {
      $errors.Add('library.properties contains a UTF-8 BOM; save it as UTF-8 without BOM.')
    }

    $parsed = Read-LibraryProperties -Path $propsPath
    $props = $parsed.Properties
    foreach ($dup in $parsed.Duplicates) {
      $errors.Add("Duplicate key '$dup' in library.properties.")
    }

    $requiredKeys = @('name', 'version', 'author', 'maintainer', 'sentence', 'paragraph', 'category', 'url')
    foreach ($req in $requiredKeys) {
      if (-not $props.Contains($req) -or [string]::IsNullOrWhiteSpace($props[$req])) {
        $errors.Add("library.properties missing required non-empty field '$req'.")
      }
    }

    if ($props.Contains('name') -and -not [string]::IsNullOrWhiteSpace($props['name'])) {
      $libName = $props['name']
      if ($libName -notmatch '^[a-zA-Z0-9][a-zA-Z0-9_.\-+ ]{0,62}$') {
        $errors.Add("library.properties 'name' ('$libName') must start with alphanumeric, be <= 63 chars, and use only [a-zA-Z0-9_.-+ ].")
      } elseif ($libName -match '^Arduino') {
        $warnings.Add("library.properties 'name' starts with 'Arduino'; arduino/library-registry reserves this prefix for official libraries.")
      }
    }

    if ($props.Contains('version') -and $props['version'] -notmatch '^\d+\.\d+\.\d+$') {
      $errors.Add("library.properties 'version' ('$($props['version'])') must follow strict SemVer X.Y.Z.")
    }

    if ($props.Contains('sentence') -and $props.Contains('paragraph')) {
      if ($props['sentence'] -eq $props['paragraph']) {
        $errors.Add("library.properties 'sentence' and 'paragraph' must not be identical.")
      }
      if ($props['sentence'] -match '\b(TODO|TBD)\b' -or $props['paragraph'] -match '\b(TODO|TBD)\b') {
        $errors.Add("library.properties 'sentence'/'paragraph' contains placeholder TODO/TBD text.")
      }
    }

    $validCategories = @(
      'Display',
      'Communication',
      'Signal Input/Output',
      'Sensors',
      'Device Control',
      'Timing',
      'Data Storage',
      'Data Processing',
      'Other'
    )
    if ($props.Contains('category') -and $validCategories -notcontains $props['category']) {
      $errors.Add("library.properties 'category' ('$($props['category'])') is not a valid Arduino Library Manager category: $($validCategories -join ', ').")
    }

    if ($props.Contains('url') -and $props['url'] -notmatch '^https?://.+') {
      $errors.Add("library.properties 'url' ('$($props['url'])') must be an http:// or https:// URL.")
    }

    if ($props.Contains('architectures') -and -not [string]::IsNullOrWhiteSpace($props['architectures'])) {
      $archs = $props['architectures'].Split(',')
      foreach ($arch in $archs) {
        if ([string]::IsNullOrWhiteSpace($arch) -or $arch -match '\s') {
          $errors.Add("library.properties 'architectures' contains invalid entry '$arch' (use comma-separated IDs without spaces).")
        }
      }
    }

    Write-Ok "library.properties valid (name=$($props['name']), version=$($props['version']), category=$($props['category']))"
  }

  # 3. src/ (Arduino 1.5 library format)
  $srcDir = Join-Path $Root 'src'
  if (-not (Test-Path $srcDir -PathType Container)) {
    $errors.Add('Missing src/ directory.')
  } else {
    $headers = @(Get-ChildItem -Path $srcDir -Recurse -File | Where-Object { $_.Extension -in '.h', '.hpp' })
    $inoInSrc = @(Get-ChildItem -Path $srcDir -Recurse -File -Filter '*.ino')
    if ($headers.Count -eq 0) {
      $errors.Add('src/ must contain at least one .h or .hpp header file.')
    }
    if ($inoInSrc.Count -gt 0) {
      $errors.Add("src/ must not contain .ino sketch files ($($inoInSrc[0].Name)).")
    }

    $rootSources = @(Get-ChildItem -Path $Root -File | Where-Object { $_.Extension -in '.h', '.hpp', '.c', '.cpp' })
    if ($rootSources.Count -gt 0) {
      $errors.Add("Arduino 1.5 libraries with src/ must not place source/header files in repository root ($($rootSources[0].Name)).")
    }

    if ($props -and $props.Contains('includes') -and -not [string]::IsNullOrWhiteSpace($props['includes'])) {
      foreach ($inc in $props['includes'].Split(',')) {
        $incTrim = $inc.Trim()
        $incPath = Join-Path $srcDir $incTrim
        if (-not (Test-Path $incPath -PathType Leaf)) {
          $errors.Add("library.properties 'includes' header '$incTrim' was not found in src/.")
        }
      }
    }

    if ($headers.Count -gt 0 -and $inoInSrc.Count -eq 0 -and $rootSources.Count -eq 0) {
      Write-Ok "src/ layout valid ($($headers.Count) header(s))"
    }
  }

  # 4. keywords.txt
  $keywordsPath = Join-Path $Root 'keywords.txt'
  if (-not (Test-Path $keywordsPath -PathType Leaf)) {
    $errors.Add('Missing keywords.txt in repository root.')
  } else {
    $kwLines = [System.IO.File]::ReadAllLines($keywordsPath)
    $kwCount = 0
    $lineNo = 0
    $kwBad = 0
    foreach ($rawLine in $kwLines) {
      $lineNo++
      $trimmed = $rawLine.Trim()
      if ([string]::IsNullOrWhiteSpace($trimmed) -or $trimmed.StartsWith('#')) {
        continue
      }
      if ($rawLine -notmatch '^[^\s]+\t(KEYWORD[123]|LITERAL[12])$') {
        $errors.Add("keywords.txt line $lineNo must be '<identifier><TAB><KEYWORD1|2|3|LITERAL1|2>': '$rawLine'")
        $kwBad++
      } else {
        $kwCount++
      }
    }
    if ($kwCount -eq 0) {
      $errors.Add('keywords.txt contains no keyword entries.')
    } elseif ($kwBad -eq 0) {
      Write-Ok "keywords.txt valid ($kwCount tab-delimited entries)"
    }
  }

  # 5. examples/
  $examplesDir = Join-Path $Root 'examples'
  if (-not (Test-Path $examplesDir -PathType Container)) {
    $errors.Add('Missing examples/ directory.')
  } else {
    $exampleDirs = @(Get-ChildItem -Path $examplesDir -Directory)
    if ($exampleDirs.Count -eq 0) {
      $errors.Add('examples/ must contain at least one example sketch directory.')
    } else {
      $validExamples = 0
      foreach ($exDir in $exampleDirs) {
        $expectedIno = Join-Path $exDir.FullName "$($exDir.Name).ino"
        if (-not (Test-Path $expectedIno -PathType Leaf)) {
          $errors.Add("Example directory '$($exDir.Name)' is missing matching '$($exDir.Name).ino'.")
        } elseif ((Get-Item $expectedIno).Length -eq 0) {
          $errors.Add("Example sketch '$($exDir.Name).ino' is empty.")
        } else {
          $validExamples++
        }
      }
      if ($validExamples -eq $exampleDirs.Count) {
        Write-Ok "examples/ valid ($validExamples sketch(es))"
      }
    }
  }

  # 6. README & unwanted binary/archive files
  $readmePath = Join-Path $Root 'README.md'
  if (-not (Test-Path $readmePath -PathType Leaf) -or (Get-Item $readmePath).Length -eq 0) {
    $warnings.Add('README.md is missing or empty.')
  } else {
    Write-Ok 'README.md present'
  }

  $badArtifacts = @(Get-ChildItem -Path $Root -Recurse -File | Where-Object {
    $_.FullName -notmatch '[\\/]\.(git|pio|build-cache)([\\/]|$)' -and
    $_.Extension -in '.zip', '.gz', '.tgz', '.exe', '.bin', '.elf', '.hex'
  })
  if ($badArtifacts.Count -gt 0) {
    foreach ($art in $badArtifacts) {
      $errors.Add("Disallowed binary/archive artifact in repository: $($art.FullName)")
    }
  }

  # 7. Embedded Root CA PEM integrity in src/MbedoConnect.cpp
  $coreCppPath = Join-Path $Root 'src\MbedoConnect.cpp'
  if (Test-Path $coreCppPath -PathType Leaf) {
    $coreCppText = [System.IO.File]::ReadAllText($coreCppPath)
    $pemMatches = [regex]::Matches($coreCppText, '-----BEGIN CERTIFICATE-----\s*([\s\S]*?)\s*-----END CERTIFICATE-----')
    if ($pemMatches.Count -eq 0) {
      $errors.Add('src/MbedoConnect.cpp contains no embedded PEM Root CA certificates.')
    } else {
      $validCerts = 0
      foreach ($pm in $pemMatches) {
        try {
          $bodyLines = @(
            ($pm.Groups[1].Value -split "\r?\n") |
            ForEach-Object { $_.Trim() } |
            Where-Object { -not [string]::IsNullOrWhiteSpace($_) }
          )
          if ($bodyLines.Count -eq 0) {
            throw 'Empty PEM certificate body.'
          }
          for ($li = 0; $li -lt ($bodyLines.Count - 1); $li++) {
            if (($bodyLines[$li].Length % 4) -ne 0) {
              throw "Non-final PEM Base64 line $($li + 1) has length $($bodyLines[$li].Length) (BearSSL requires multiples of 4)."
            }
          }
          $b64 = ($pm.Groups[1].Value -replace '\s+', '')
          $der = [System.Convert]::FromBase64String($b64)
          $cert = New-Object System.Security.Cryptography.X509Certificates.X509Certificate2 -ArgumentList (, [byte[]]$der)
          if ($cert.Thumbprint) { $validCerts++ }
        } catch {
          $errors.Add("Corrupted embedded Root CA PEM certificate in src/MbedoConnect.cpp: $($_.Exception.Message)")
        }
      }
      if ($validCerts -eq $pemMatches.Count) {
        Write-Ok "Embedded Root CA bundle valid ($validCerts PEM certificate(s))"
      }
    }
  }

  foreach ($w in $warnings) { Write-Warn $w }
  foreach ($e in $errors) { Write-Fail $e }

  if ($errors.Count -gt 0) {
    throw "Arduino Library Manager compliance failed with $($errors.Count) error(s)."
  }

  return $props
}

function Get-BumpedVersion {
  param(
    [string]$Current,
    [string]$BumpKind
  )
  if ($Current -notmatch '^(\d+)\.(\d+)\.(\d+)$') {
    throw "Current version '$Current' is not strict SemVer X.Y.Z."
  }
  $major = [int]$Matches[1]
  $minor = [int]$Matches[2]
  $patch = [int]$Matches[3]

  switch ($BumpKind) {
    'major' { return "$($major + 1).0.0" }
    'minor' { return "$major.$($minor + 1).0" }
    'patch' { return "$major.$minor.$($patch + 1)" }
    default { return $Current }
  }
}

function Invoke-Git {
  param(
    [string[]]$GitArgs,
    [switch]$CaptureOutput
  )
  if ($CaptureOutput) {
    $out = & git -C $LibraryRoot @GitArgs
    if ($LASTEXITCODE -ne 0) {
      throw "git $($GitArgs -join ' ') failed with exit code $LASTEXITCODE."
    }
    return $out
  } else {
    & git -C $LibraryRoot @GitArgs
    if ($LASTEXITCODE -ne 0) {
      throw "git $($GitArgs -join ' ') failed with exit code $LASTEXITCODE."
    }
  }
}

# Validate version parameters
if (-not [string]::IsNullOrWhiteSpace($Version) -and $Bump -ne 'none') {
  throw 'Specify either -Version or -Bump, not both.'
}
if (-not [string]::IsNullOrWhiteSpace($Version) -and $Version -notmatch '^\d+\.\d+\.\d+$') {
  throw "Invalid -Version '$Version'. Expected strict SemVer X.Y.Z (e.g. 1.2.0)."
}

# Step 1: Compliance checks
$props = Test-ArduinoLibraryCompliance -Root $LibraryRoot
$currentVersion = $props['version']
$targetVersion = if (-not [string]::IsNullOrWhiteSpace($Version)) {
  $Version
} elseif ($Bump -ne 'none') {
  Get-BumpedVersion -Current $currentVersion -BumpKind $Bump
} else {
  $currentVersion
}

Write-Step "Version plan: current=$currentVersion -> target=$targetVersion"

# Step 2: Local compilation
if (-not $SkipCompile) {
  Write-Step "Running local sketch compilation (Board=$Board, Suite=$Suite)..."
  $compileScript = Join-Path $ScriptDir 'compile-local.ps1'
  if (-not (Test-Path $compileScript -PathType Leaf)) {
    throw "Missing compile script: $compileScript"
  }
  $compileArgs = @{ Board = $Board; Suite = $Suite }
  if ($InstallMissing) { $compileArgs['InstallMissing'] = $true }
  if ($StrictCompile) { $compileArgs['Strict'] = $true }
  & $compileScript @compileArgs
} else {
  Write-Step 'Skipping local compilation (-SkipCompile).'
}

if ($CheckOnly) {
  Write-Step 'CheckOnly complete. No files modified and no git actions performed.'
  exit 0
}

# Step 3: Git pre-flight checks
Write-Step 'Running Git pre-flight checks...'
if (-not (Get-Command 'git' -ErrorAction SilentlyContinue)) {
  throw 'git is not installed or not in PATH.'
}

$inWorkTree = (Invoke-Git -GitArgs @('rev-parse', '--is-inside-work-tree') -CaptureOutput).Trim()
if ($inWorkTree -ne 'true') {
  throw "Directory '$LibraryRoot' is not a git work tree."
}

$currentBranch = (Invoke-Git -GitArgs @('rev-parse', '--abbrev-ref', 'HEAD') -CaptureOutput).Trim()
if (-not $AllowNonMain -and $currentBranch -ne $Branch) {
  throw "Current branch is '$currentBranch', expected '$Branch'. Switch to '$Branch' or pass -AllowNonMain."
}
Write-Ok "Branch: $currentBranch"

$dirtyLines = @(Invoke-Git -GitArgs @('status', '--porcelain') -CaptureOutput)
if ($dirtyLines.Count -gt 0 -and -not $AllowDirty) {
  throw "Working tree has uncommitted changes ($($dirtyLines.Count) item(s)). Commit/stash them first or pass -AllowDirty."
}
if ($dirtyLines.Count -gt 0) {
  Write-Warn "Working tree has $($dirtyLines.Count) uncommitted item(s); will include via -AllowDirty."
} else {
  Write-Ok 'Working tree clean'
}

if (-not $NoPush) {
  $null = Invoke-Git -GitArgs @('remote', 'get-url', $Remote) -CaptureOutput
  Write-Ok "Remote '$Remote' configured"
}

$tagName = "v$targetVersion"
$localTag = Invoke-Git -GitArgs @('tag', '-l', $tagName) -CaptureOutput
if ($localTag) {
  throw "Git tag '$tagName' already exists locally. Pass -Bump patch|minor|major or -Version X.Y.Z."
}

if (-not $NoPush) {
  $remoteTag = Invoke-Git -GitArgs @('ls-remote', '--tags', $Remote, "refs/tags/$tagName") -CaptureOutput
  if ($remoteTag) {
    throw "Git tag '$tagName' already exists on '$Remote'. Pass -Bump patch|minor|major or -Version X.Y.Z."
  }
}
Write-Ok "Tag '$tagName' is available"

# Step 4: Version bump preview / apply
$propsPath = Join-Path $LibraryRoot 'library.properties'
$readmePath = Join-Path $LibraryRoot 'README.md'

$propsContent = [System.IO.File]::ReadAllText($propsPath)
$newPropsContent = [regex]::Replace($propsContent, '(?m)^version=.*$', "version=$targetVersion")
$propsChanged = ($newPropsContent -ne $propsContent)

$readmeExists = Test-Path $readmePath -PathType Leaf
$readmeChanged = $false
$newReadmeContent = ''
if ($readmeExists) {
  $readmeContent = [System.IO.File]::ReadAllText($readmePath)
  $newReadmeContent = [regex]::Replace($readmeContent, '\bv\d+\.\d+\.\d+\b', $tagName)
  $readmeChanged = ($newReadmeContent -ne $readmeContent)
}

if ($DryRun) {
  Write-Step '[DRY RUN] Planned actions:'
  Write-Host "  - library.properties version update: $propsChanged ($currentVersion -> $targetVersion)"
  Write-Host "  - README.md version tag sync:        $readmeChanged (-> $tagName)"
  Write-Host "  - git commit (if changes staged):    $(if ($CommitMessage) { $CommitMessage } else { "chore(release): $tagName" })"
  Write-Host "  - git tag -a $tagName -m `"Release $tagName`""
  if ($NoPush) {
    Write-Host '  - git push:                          SKIPPED (-NoPush)'
  } else {
    Write-Host "  - git push $Remote $Branch --tags"
  }
  exit 0
}

if ($propsChanged) {
  Write-Step "Updating library.properties to $targetVersion..."
  [System.IO.File]::WriteAllText($propsPath, $newPropsContent, $Utf8NoBom)
  Write-Ok "Updated library.properties -> version=$targetVersion"
}

if ($readmeChanged) {
  Write-Step "Syncing README.md version references to $tagName..."
  [System.IO.File]::WriteAllText($readmePath, $newReadmeContent, $Utf8NoBom)
  Write-Ok "Updated README.md -> $tagName"
}

# Step 5: Git commit & tag
Write-Step 'Staging, committing, and tagging...'
if ($AllowDirty) {
  Invoke-Git -GitArgs @('add', '-A')
} else {
  if ($propsChanged) { Invoke-Git -GitArgs @('add', 'library.properties') }
  if ($readmeChanged) { Invoke-Git -GitArgs @('add', 'README.md') }
}

& git -C $LibraryRoot diff --cached --quiet
if ($LASTEXITCODE -eq 1) {
  $msg = if (-not [string]::IsNullOrWhiteSpace($CommitMessage)) { $CommitMessage } else { "chore(release): $tagName" }
  Invoke-Git -GitArgs @('commit', '-m', $msg)
  Write-Ok "Committed: $msg"
} elseif ($LASTEXITCODE -eq 0) {
  Write-Ok 'No file changes to commit; tagging current HEAD'
} else {
  throw "git diff --cached --quiet failed with exit code $LASTEXITCODE."
}

Invoke-Git -GitArgs @('tag', '-a', $tagName, '-m', "Release $tagName")
Write-Ok "Created annotated tag $tagName"

# Step 6: Push
if ($NoPush) {
  Write-Step "Release $tagName prepared locally (-NoPush specified). To publish, run:"
  Write-Host "  git push $Remote $Branch --tags" -ForegroundColor Yellow
} else {
  Write-Step "Pushing $Branch and tags to $Remote..."
  Invoke-Git -GitArgs @('push', $Remote, $Branch, '--tags')
  Write-Ok "Successfully pushed $Remote $Branch --tags ($tagName)"
}
