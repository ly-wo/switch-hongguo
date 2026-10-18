param(
    [string]$ProdKeys = "",
    [string]$HacBrewPack = "",
    [string]$BuildDir = "",
    [string]$OutDir = "",
    [string]$BundleDir = "",
    [switch]$PrepareOnly,
    [switch]$VerifyOnly
)
$ErrorActionPreference = 'Stop'
$native = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$root = (Resolve-Path (Join-Path $native '..')).Path
if (-not $BuildDir) { $BuildDir = Join-Path $native 'build-switch' }
if (-not $OutDir) { $OutDir = Join-Path $root 'dist\native' }
if (-not $BundleDir) { $BundleDir = Join-Path $OutDir 'forwarder-input' }
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

$exefs = Join-Path $BuildDir 'forwarder\exefs'
$controlSource = Join-Path $BuildDir 'forwarder\control'
$titleId = '0500ff00ffff1000'
$titleIdValue = [Convert]::ToUInt64($titleId, 16)
if ($titleIdValue -lt [Convert]::ToUInt64('0100000000000000', 16) -or
    $titleIdValue -gt [Convert]::ToUInt64('0fffffffffffffff', 16) -or
    ($titleIdValue -band [uint64]0xfff) -ne 0) {
    throw "base application ID must be in hacbrewpack's application range and have low 12 bits clear"
}
$version = (Get-Content -LiteralPath (Join-Path $native 'VERSION') -Raw).Trim()
$metadataTool = Join-Path $PSScriptRoot 'forwarder-package.py'
$releaseNro = Join-Path $OutDir 'hongguo-native.nro'
$iconSource = Join-Path $native 'resources\icon.jpg'

function To-WslPath([string]$path) {
    $resolved = (Resolve-Path -LiteralPath $path).Path
    $converted = (wsl wslpath -a ($resolved -replace '\\','/')).Trim()
    if ($LASTEXITCODE -ne 0 -or -not $converted) { throw "cannot convert to WSL path: $path" }
    return $converted
}

function Invoke-MetadataTool([string[]]$Arguments) {
    $python = Get-Command python -ErrorAction Stop
    $output = & $python.Source $metadataTool @Arguments
    if ($LASTEXITCODE -ne 0) { throw "forwarder metadata validation failed" }
    return ($output | Select-Object -Last 1 | ConvertFrom-Json)
}

function Prepare-ForwarderBundle {
    $required = @(
        (Join-Path $exefs 'main'),
        (Join-Path $exefs 'main.npdm'),
        (Join-Path $controlSource 'control.nacp'),
        $releaseNro,
        $iconSource
    )
    foreach ($path in $required) {
        if (-not (Test-Path -LiteralPath $path)) { throw "required input missing: $path; run build-native.ps1 first" }
    }
    Invoke-MetadataTool @(
        'prepare',
        '--bundle', $BundleDir,
        '--main', (Join-Path $exefs 'main'),
        '--npdm', (Join-Path $exefs 'main.npdm'),
        '--nacp', (Join-Path $controlSource 'control.nacp'),
        '--icon', $iconSource,
        '--nro', $releaseNro,
        '--version', $version,
        '--title-id', $titleId
    ) | Out-Null
}

function Verify-ForwarderBundle {
    return Invoke-MetadataTool @('verify', '--bundle', $BundleDir)
}

function Write-Utf8Lines([string]$path, [string[]]$lines) {
    $utf8 = New-Object System.Text.UTF8Encoding $true
    [System.IO.File]::WriteAllLines($path, $lines, $utf8)
}

function Write-Preflight($report) {
    $preflightPy = Join-Path $PSScriptRoot 'write-nsp-preflight.py'
    $jsonFile = Join-Path $OutDir 'nsp-preflight-report.json'
    $report | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $jsonFile -Encoding UTF8
    & python $preflightPy --out (Join-Path $OutDir 'nsp-preflight-verify.txt') --bundle $BundleDir --report-json "@$jsonFile"
    if ($LASTEXITCODE -ne 0) { throw 'write-nsp-preflight failed' }
}

if ($PrepareOnly) {
    Prepare-ForwarderBundle
    $report = Verify-ForwarderBundle
    Write-Preflight $report
    $archive = Join-Path $OutDir 'forwarder-input.zip'
    if (Test-Path -LiteralPath $archive) { Remove-Item -LiteralPath $archive -Force }
    Compress-Archive -LiteralPath $BundleDir -DestinationPath $archive
    Write-Host "OK prepared unsigned forwarder-input bundle: $BundleDir"
    Write-Host "OK forwarder-input archive: $archive"
    exit 0
}

if ($VerifyOnly) {
    $report = Verify-ForwarderBundle
    Write-Preflight $report
    Write-Host "OK verified existing unsigned forwarder-input bundle: $BundleDir"
    exit 0
}

Prepare-ForwarderBundle
$preparedReport = Verify-ForwarderBundle
Write-Preflight $preparedReport

if (-not $ProdKeys -or -not (Test-Path -LiteralPath $ProdKeys)) { throw "prod.keys filepath is required" }
if (-not $HacBrewPack -or -not (Test-Path -LiteralPath $HacBrewPack)) { throw "hacbrewpack filepath is required" }

# Validate only the fields hacbrewpack actually requires. Never print a key
# line, value, or file contents.
$hasHeaderKey = $false
$hasApplicationKey = $false
foreach ($line in [System.IO.File]::ReadLines((Resolve-Path -LiteralPath $ProdKeys).Path)) {
    if ($line -match '^\s*header_key\s*=\s*([0-9A-Fa-f]{64})\s*(?:#.*)?$' -and $Matches[1] -notmatch '^0+$') {
        $hasHeaderKey = $true
    }
    if ($line -match '^\s*key_area_key_application_00\s*=\s*([0-9A-Fa-f]{32})\s*(?:#.*)?$' -and
        $Matches[1] -notmatch '^0+$') {
        $hasApplicationKey = $true
    }
}
if (-not $hasHeaderKey -or -not $hasApplicationKey) {
    throw "prod.keys is missing a valid header_key or key_area_key_application_00"
}

$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$work = Join-Path $OutDir "nsp-work-$stamp"
$packInput = Join-Path $work 'input'
$nspStage = Join-Path $work 'nsp'
$ncaStage = Join-Path $work 'nca'
$tempStage = Join-Path $work 'temp'
$backupStage = Join-Path $work 'backup'
foreach ($dir in @($work, $packInput, $nspStage, $ncaStage, $tempStage, $backupStage)) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}
# hacbrewpack mutates NPDM/NACP in place. It only ever receives this copy.
Get-ChildItem -LiteralPath $BundleDir | Copy-Item -Destination $packInput -Recurse
$packExefs = Join-Path $packInput 'exefs'
$packControl = Join-Path $packInput 'control'

$toolIsWindows = [System.IO.Path]::GetExtension($HacBrewPack).Equals('.exe', [StringComparison]::OrdinalIgnoreCase)
if ($toolIsWindows) {
    & $HacBrewPack -k $ProdKeys --titleid $titleId --exefsdir $packExefs --controldir $packControl `
        --noromfs --nologo --nopatchnacplogo --keepncadir --nspdir $nspStage --ncadir $ncaStage `
        --tempdir $tempStage --backupdir $backupStage
} else {
    $toolWsl = To-WslPath $HacBrewPack
    $keysWsl = To-WslPath $ProdKeys
    $exefsWsl = To-WslPath $packExefs
    $controlWsl = To-WslPath $packControl
    $nspWsl = To-WslPath $nspStage
    $ncaWsl = To-WslPath $ncaStage
    $tempWsl = To-WslPath $tempStage
    $backupWsl = To-WslPath $backupStage
    wsl $toolWsl -k $keysWsl --titleid $titleId --exefsdir $exefsWsl --controldir $controlWsl `
        --noromfs --nologo --nopatchnacplogo --keepncadir --nspdir $nspWsl --ncadir $ncaWsl `
        --tempdir $tempWsl --backupdir $backupWsl
}
if ($LASTEXITCODE -ne 0) { throw 'hacbrewpack failed' }
$packedInputReport = Invoke-MetadataTool @('verify-stage', '--bundle', $packInput)

$builtNsp = Join-Path $nspStage "$titleId.nsp"
if (-not (Test-Path $builtNsp)) { throw "hacbrewpack did not create expected NSP: $builtNsp" }
$pfsReport = Invoke-MetadataTool @('verify-pfs0', '--nsp', $builtNsp, '--nca-dir', $ncaStage)
$nsp = Join-Path $OutDir 'hongguo-forwarder.nsp'
Copy-Item -LiteralPath $builtNsp -Destination $nsp -Force
$hash = (Get-FileHash -LiteralPath $nsp -Algorithm SHA256).Hash
$buildLines = @(
    "built: $(Get-Date -Format o)",
    "base_application_id: $titleId",
    "desktop_title: $($preparedReport.title)",
    "version: $version",
    "nsp: $nsp",
    "sha256: $hash",
    "pfs0_entries: $($pfsReport.pfs0_entries)",
    "pfs0_size: $($pfsReport.pfs0_size)",
    "nca_names: $($pfsReport.nca_names -join ',')",
    "npdm_program_id: $($preparedReport.npdm.program_id)",
    "npdm_program_id_range: $($preparedReport.npdm.program_id_range)",
    "nacp_title_slots: 16",
    "packed_nacp_title: $($packedInputReport.title)",
    "nacp_startup_user_account: 0",
    "nacp_startup_user_account_option: 0",
    "language_icons: 16",
    "canonical_nro_path: sdmc:/switch/hongguo-native/hongguo-native.nro",
    "install_zip: dist/native/hongguo-native-sd-install.zip"
)
Write-Utf8Lines (Join-Path $OutDir 'nsp-build-verify.txt') $buildLines
Write-Host "OK NSP $nsp SHA256=$hash"
