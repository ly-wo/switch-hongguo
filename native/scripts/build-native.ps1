param(
    [switch]$Clean,
    [switch]$HostTestsOnly,
    [switch]$DebugOnly,
    [switch]$WithDebug
)
$ErrorActionPreference = 'Stop'
$native = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$root = (Resolve-Path (Join-Path $native '..')).Path
$dist = Join-Path $root 'dist\native'
$versionFile = Join-Path $native 'VERSION'
$appVersion = (Get-Content -LiteralPath $versionFile -Raw).Trim()
$bash = 'D:\NS\msys64\usr\bin\bash.exe'
if (-not (Test-Path $bash)) { throw "MSYS bash not found at $bash" }

function To-MsysPath([string]$winPath) {
    $p = $winPath -replace '\\', '/'
    if ($p -match '^([A-Za-z]):(.*)$') {
        return ('/' + $Matches[1].ToLower() + $Matches[2])
    }
    return $p
}

function Get-NacpDisplayVersion([string]$nacpPath) {
    $nacpBytes = [System.IO.File]::ReadAllBytes($nacpPath)
    return [System.Text.Encoding]::UTF8.GetString($nacpBytes, 0x3060, 16).TrimEnd([char]0)
}

function Verify-NroArtifact([string]$nroPath, [string]$nacpPath, [string]$expectedVersion) {
    $bytes = [System.IO.File]::ReadAllBytes($nroPath)
    $nroMagic = [System.Text.Encoding]::ASCII.GetString($bytes, 0x10, 4)
    if ($nroMagic -ne 'NRO0') { throw "NRO magic at 0x10 expected NRO0, got $nroMagic" }
    $nacpVer = Get-NacpDisplayVersion $nacpPath
    if ($nacpVer -notmatch "^$expectedVersion") {
        throw "NACP display version expected $expectedVersion, got $nacpVer"
    }
    return @{ Magic = $nroMagic; NacpVersion = $nacpVer; Sha256 = (Get-FileHash $nroPath -Algorithm SHA256).Hash }
}

function Get-ZipEntrySha256([string]$zipPath, [string]$entrySuffix) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [System.IO.Compression.ZipFile]::OpenRead($zipPath)
    try {
        $entry = $zip.Entries | Where-Object { $_.FullName -like "*$entrySuffix" } | Select-Object -First 1
        if (-not $entry) { throw "ZIP entry matching *$entrySuffix not found in $zipPath" }
        $stream = $entry.Open()
        try {
            $sha = [System.Security.Cryptography.SHA256]::Create()
            return [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-', '')
        } finally {
            $stream.Close()
        }
    } finally {
        $zip.Dispose()
    }
}

function Ensure-Previous012DebugBackup([string]$debugDistDir) {
    $prev = Join-Path $debugDistDir 'previous-0.1.2'
    $prevNro = Join-Path $prev 'hongguo-native-debug.nro'
    $prevElf = Join-Path $prev 'hongguo-native.elf'
    if ((Test-Path -LiteralPath $prevNro) -and (Test-Path -LiteralPath $prevElf)) {
        return @{
            Nro = $prevNro
            Elf = $prevElf
            NroSha = (Get-FileHash -LiteralPath $prevNro -Algorithm SHA256).Hash
            ElfSha = (Get-FileHash -LiteralPath $prevElf -Algorithm SHA256).Hash
            Note = 'preserved existing backup'
        }
    }
    $liveNro = Join-Path $debugDistDir 'hongguo-native-debug.nro'
    $liveElf = Join-Path $debugDistDir 'hongguo-native.elf'
    if ((Test-Path -LiteralPath $liveNro) -and (Test-Path -LiteralPath $liveElf)) {
        New-Item -ItemType Directory -Force -Path $prev | Out-Null
        Copy-Item -LiteralPath $liveNro -Destination $prevNro -Force
        Copy-Item -LiteralPath $liveElf -Destination $prevElf -Force
        return @{
            Nro = $prevNro
            Elf = $prevElf
            NroSha = (Get-FileHash -LiteralPath $prevNro -Algorithm SHA256).Hash
            ElfSha = (Get-FileHash -LiteralPath $prevElf -Algorithm SHA256).Hash
            Note = 'captured from dist/debug before this build'
        }
    }
    return @{ Nro = $prevNro; Elf = $prevElf; NroSha = $null; ElfSha = $null; Note = 'no prior debug artifacts to preserve' }
}

function Ensure-Previous014DebugBackup([string]$debugDistDir) {
    $prev = Join-Path $debugDistDir 'previous-0.1.4'
    $prevNro = Join-Path $prev 'hongguo-native-debug.nro'
    $prevElf = Join-Path $prev 'hongguo-native.elf'
    if ((Test-Path -LiteralPath $prevNro) -and (Test-Path -LiteralPath $prevElf)) {
        return @{
            Nro = $prevNro
            Elf = $prevElf
            NroSha = (Get-FileHash -LiteralPath $prevNro -Algorithm SHA256).Hash
            ElfSha = (Get-FileHash -LiteralPath $prevElf -Algorithm SHA256).Hash
            Note = 'preserved existing backup'
        }
    }
    $liveNro = Join-Path $debugDistDir 'hongguo-native-debug.nro'
    $liveElf = Join-Path $debugDistDir 'hongguo-native.elf'
    if ((Test-Path -LiteralPath $liveNro) -and (Test-Path -LiteralPath $liveElf)) {
        New-Item -ItemType Directory -Force -Path $prev | Out-Null
        Copy-Item -LiteralPath $liveNro -Destination $prevNro -Force
        Copy-Item -LiteralPath $liveElf -Destination $prevElf -Force
        return @{
            Nro = $prevNro
            Elf = $prevElf
            NroSha = (Get-FileHash -LiteralPath $prevNro -Algorithm SHA256).Hash
            ElfSha = (Get-FileHash -LiteralPath $prevElf -Algorithm SHA256).Hash
            Note = 'captured v0.1.4 pair from dist/debug before this build'
        }
    }
    return @{ Nro = $prevNro; Elf = $prevElf; NroSha = $null; ElfSha = $null; Note = 'no prior debug artifacts to preserve' }
}

function Ensure-Previous010Backup([string]$distDir) {
    $prev = Join-Path $distDir 'previous-0.1.0'
    $prevNro = Join-Path $prev 'hongguo-native.nro'
    $expectedOriginal = '071CFC9E413662F9AECE528BB1C0A72055038C1E7BBE56D9C16F2D5AE1F52FBE'
    if (Test-Path -LiteralPath $prevNro) {
        $sha = (Get-FileHash -LiteralPath $prevNro -Algorithm SHA256).Hash
        $note = if ($sha -eq $expectedOriginal) { 'matches known 0.1.0 release' } else { 'NOT original 0.1.0 (likely overwritten by later build)' }
        return @{ Path = $prevNro; Sha256 = $sha; Note = $note }
    }
    return @{ Path = $prevNro; Sha256 = $null; Note = 'missing (never captured or removed)' }
}

$nativeMsys = To-MsysPath $native
$drive = $native.Substring(0, 1).ToLower()
$rest = $native.Substring(2).Replace('\', '/')
$wslScript = "/mnt/$drive$rest/scripts/run-host-tests-wsl.sh"

$sslDir = Join-Path $native 'resources\ssl'
New-Item -ItemType Directory -Force -Path $sslDir | Out-Null
$caDest = Join-Path $sslDir 'cacert.pem'
if (-not (Test-Path $caDest)) {
    $msysCa = '/opt/devkitpro/msys2/usr/ssl/certs/ca-bundle.crt'
    & $bash -lc "test -f '$msysCa' && cp '$msysCa' '$(To-MsysPath $caDest)'"
    if (-not (Test-Path $caDest)) {
        Write-Warning 'CA bundle not copied; TLS may fail until resources/ssl/cacert.pem exists'
    }
}

# Host tests use committed fixtures under native/host-tests/fixtures (see validate-fixtures.sh).

if ($HostTestsOnly) {
    wsl bash -lc "bash '$wslScript'"
    if ($LASTEXITCODE -ne 0) { throw 'host tests failed' }
    exit 0
}

$proxyExport = ''
if ($env:HTTP_PROXY) { $proxyExport = "export HTTP_PROXY='$($env:HTTP_PROXY)'; export HTTPS_PROXY='$($env:HTTPS_PROXY)';" }

function Invoke-SwitchBuild([string]$buildDirName, [string]$cmakeBuildType, [string]$nroTarget) {
    $buildWin = Join-Path $native $buildDirName
    if ($Clean -and (Test-Path -LiteralPath $buildWin)) {
        Remove-Item -LiteralPath $buildWin -Recurse -Force
    }
    $buildMsys = To-MsysPath $buildWin
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    & $bash -lc "${proxyExport} export DEVKITPRO=/opt/devkitpro; cd '$nativeMsys' && cmake -B '$buildDirName' -DCMAKE_BUILD_TYPE=$cmakeBuildType -G Ninja && cmake --build '$buildDirName' --target $nroTarget hongguo_forwarder.pfs0 -j`$(nproc)"
    $ErrorActionPreference = $prevEap
    if ($LASTEXITCODE -ne 0) { throw "Switch build failed ($buildDirName)" }
}

$buildRelease = -not $DebugOnly
$buildDebug = $DebugOnly -or $WithDebug

$releaseInfo = $null
if ($buildRelease) {
    $releaseBuild = Join-Path $native 'build-switch'
    Invoke-SwitchBuild 'build-switch' 'Release' 'hongguo-native.nro'
    New-Item -ItemType Directory -Force -Path $dist | Out-Null
    $distNro = Join-Path $dist 'hongguo-native.nro'
    $prevBackup = Ensure-Previous010Backup $dist
    if (-not (Test-Path -LiteralPath $prevBackup.Path)) {
        $candidate = $distNro
        if (Test-Path -LiteralPath $candidate) {
            New-Item -ItemType Directory -Force -Path (Split-Path $prevBackup.Path) | Out-Null
            Copy-Item -LiteralPath $candidate -Destination $prevBackup.Path -Force
            $prevBackup.Sha256 = (Get-FileHash -LiteralPath $prevBackup.Path -Algorithm SHA256).Hash
            $prevBackup.Note = 'captured from dist before this build'
        }
    }
    Copy-Item (Join-Path $releaseBuild 'hongguo-native.nro') $distNro -Force
    $sd = Join-Path $dist 'sd_install\switch\hongguo-native'
    New-Item -ItemType Directory -Force -Path $sd | Out-Null
    Copy-Item $distNro (Join-Path $sd 'hongguo-native.nro') -Force

    $zipPath = Join-Path $dist 'hongguo-native-sd-install.zip'
    if (Test-Path $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
    Compress-Archive -Path (Join-Path $dist 'sd_install\*') -DestinationPath $zipPath -Force

    $releaseInfo = Verify-NroArtifact $distNro (Join-Path $releaseBuild 'hongguo-native.nacp') $appVersion
    $sdHash = (Get-FileHash (Join-Path $sd 'hongguo-native.nro') -Algorithm SHA256).Hash
    if ($releaseInfo.Sha256 -ne $sdHash) { throw 'sd_install NRO SHA256 mismatch' }
    $zipNroHash = Get-ZipEntrySha256 $zipPath 'hongguo-native.nro'
    if ($releaseInfo.Sha256 -ne $zipNroHash) { throw 'ZIP entry NRO SHA256 mismatch' }

    @(
        "built: $(Get-Date -Format o)",
        "version: $appVersion",
        "nacp_display_version: $($releaseInfo.NacpVersion)",
        "nro_magic_0x10: $($releaseInfo.Magic)",
        "sha256: $($releaseInfo.Sha256)",
        "sha256_sd_install: $sdHash",
        "sha256_zip_entry_nro: $zipNroHash",
        "sha256_zip_archive: $((Get-FileHash $zipPath -Algorithm SHA256).Hash)",
        "previous_0.1.0_backup: $($prevBackup.Path)",
        "previous_0.1.0_sha256: $($prevBackup.Sha256)",
        "previous_0.1.0_note: $($prevBackup.Note)",
        "path: dist/native/hongguo-native.nro",
        "release: see dist/native/RELEASE.md"
    ) | Set-Content (Join-Path $dist 'build-verify.txt') -Encoding UTF8
}

$debugInfo = $null
if ($buildDebug) {
    $debugBuild = Join-Path $native 'build-switch-debug'
    Invoke-SwitchBuild 'build-switch-debug' 'Debug' 'hongguo-native-debug.nro'
    $debugDist = Join-Path $dist 'debug'
    New-Item -ItemType Directory -Force -Path $debugDist | Out-Null
    $prevDbg = Ensure-Previous012DebugBackup $debugDist
    $prev014 = Ensure-Previous014DebugBackup $debugDist
    $debugNro = Join-Path $debugDist 'hongguo-native-debug.nro'
    $debugElf = Join-Path $debugDist 'hongguo-native.elf'
    Copy-Item (Join-Path $debugBuild 'hongguo-native-debug.nro') $debugNro -Force
    Copy-Item (Join-Path $debugBuild 'hongguo-native.elf') $debugElf -Force

    $debugInfo = Verify-NroArtifact $debugNro (Join-Path $debugBuild 'hongguo-native-debug.nacp') $appVersion
    $nm = 'D:\NS\devkitPro\devkitA64\bin\aarch64-none-elf-nm.exe'
    $objdump = 'D:\NS\devkitPro\devkitA64\bin\aarch64-none-elf-objdump.exe'
    $elfHasNxlink = $false
    if (Test-Path $nm) {
        $nmOut = & $nm $debugElf 2>$null | Out-String
        $elfHasNxlink = $nmOut -match 'nxlink(Setup|ConnectToHost)'
    }
    $wrapperObj = Join-Path $debugBuild 'CMakeFiles\hongguo-native.dir\deps\borealis\library\lib\platforms\switch\switch_wrapper.o'
    $wrapperDebugCompile = $false
    $wrapperCallsNxlink = $false
    $ninja = Join-Path $debugBuild 'build.ninja'
    if (Test-Path $ninja) {
        $ninjaText = Get-Content -LiteralPath $ninja -Raw
        $wrapperDebugCompile = $ninjaText -match 'switch_wrapper\.c[\s\S]{0,800}-DDEBUG'
    }
    if ((Test-Path $objdump) -and (Test-Path $wrapperObj)) {
        $dump = & $objdump -d $wrapperObj 2>$null | Out-String
        $wrapperCallsNxlink = $dump -match 'nxlinkConnectToHost'
    }
    $usesGles2 = $false
    if (Test-Path $ninja) {
        $usesGles2 = (Get-Content -LiteralPath $ninja -Raw) -match '\-DUSE_GLES2'
    }

    @(
        "built: $(Get-Date -Format o)",
        "version: $appVersion",
        "nacp_display_version: $($debugInfo.NacpVersion)",
        "nro_magic_0x10: $($debugInfo.Magic)",
        "sha256_nro: $($debugInfo.Sha256)",
        "sha256_elf: $((Get-FileHash $debugElf -Algorithm SHA256).Hash)",
        "elf_has_nxlink_symbols: $elfHasNxlink",
        "switch_wrapper_compiled_with_DEBUG: $wrapperDebugCompile",
        "switch_wrapper_userAppInit_calls_nxlink: $wrapperCallsNxlink",
        "compile_defines_USE_GLES2: $usesGles2",
        "nanovg_backend: GL3",
        "previous_0.1.2_debug_nro: $($prevDbg.Nro)",
        "previous_0.1.2_debug_nro_sha256: $($prevDbg.NroSha)",
        "previous_0.1.2_debug_elf_sha256: $($prevDbg.ElfSha)",
        "previous_0.1.2_note: $($prevDbg.Note)",
        "previous_0.1.4_debug_nro: $($prev014.Nro)",
        "previous_0.1.4_debug_nro_sha256: $($prev014.NroSha)",
        "previous_0.1.4_debug_elf_sha256: $($prev014.ElfSha)",
        "previous_0.1.4_note: $($prev014.Note)",
        "path_nro: dist/native/debug/hongguo-native-debug.nro",
        "path_elf: dist/native/debug/hongguo-native.elf",
        "nxlink: upload with nxlink -a -s $debugNro (PC listens e.g. port 28771)"
    ) | Set-Content (Join-Path $debugDist 'build-verify.txt') -Encoding UTF8
}

wsl bash -lc "bash '$wslScript'"
if ($LASTEXITCODE -ne 0) { throw 'host tests failed' }

if ($releaseInfo) {
    Write-Host "OK Release: $dist\hongguo-native.nro v$appVersion SHA256=$($releaseInfo.Sha256)"
}
if ($debugInfo) {
    Write-Host "OK Debug: $dist\debug\hongguo-native-debug.nro v$appVersion SHA256=$($debugInfo.Sha256)"
}
