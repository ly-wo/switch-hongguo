$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$stamp = Get-Date -Format 'yyyyMMddHHmmss'
$stage = Join-Path $root "dist\staging-pack-$stamp"
$pkgRoot = Join-Path $stage 'hongguo-switch'
$meta = Join-Path $pkgRoot 'dist-meta'
$early = Join-Path $meta 'early'

New-Item -ItemType Directory -Force -Path $pkgRoot, $meta, $early | Out-Null

function Copy-Tree($rel) {
    $src = Join-Path $root $rel
    $dst = Join-Path $pkgRoot $rel
    if (-not (Test-Path -LiteralPath $src)) { throw "Missing: $src" }
    Copy-Item -LiteralPath $src -Destination $dst -Recurse -Force
}

Copy-Tree 'bridge'
Copy-Tree 'scripts'
Copy-Tree 'test'
Copy-Tree 'sd_install'

$swDst = Join-Path $pkgRoot 'switch'
New-Item -ItemType Directory -Force -Path $swDst | Out-Null
Copy-Item (Join-Path $root 'switch\Makefile') -Destination $swDst -Force
Copy-Item (Join-Path $root 'switch\hongguo-switch.nacp') -Destination $swDst -Force
Copy-Item (Join-Path $root 'switch\source') -Destination (Join-Path $swDst 'source') -Recurse -Force

foreach ($f in @('LICENSE', 'NOTICE', 'PROGRESS.md', 'WILIWILI-REFERENCE.md', 'Start-Bridge.cmd')) {
    Copy-Item (Join-Path $root $f) -Destination $pkgRoot -Force
}

Copy-Item (Join-Path $root 'README.md') -Destination $pkgRoot -Force
$readmePath = Join-Path $pkgRoot 'README.md'
$readme = [System.IO.File]::ReadAllText($readmePath)
$readme = $readme.Replace('dist/desktop-verification.md', 'dist-meta/desktop-verification.md')
$readme = $readme.Replace('dist/build-verify.txt', 'dist-meta/build-verify.txt')
$readme = $readme.Replace('dist/test-results.txt', 'dist-meta/test-results.txt')
$readme = $readme.Replace('dist/ui-*.png', 'dist-meta/ui-*.png')
$readme = $readme.Replace('dist/checksums.txt', 'dist-meta/checksums.txt (NRO only; ZIP hash on release host)')
$readme = $readme.Replace('dist/hongguo-switch-delivery.zip', 'hongguo-switch-delivery.zip')
[System.IO.File]::WriteAllText($readmePath, $readme)

Copy-Item (Join-Path $root 'dist\desktop-verification.md') -Destination $meta -Force
Copy-Item (Join-Path $root 'dist\build-verify.txt') -Destination $meta -Force
Copy-Item (Join-Path $root 'dist\test-results.txt') -Destination $meta -Force

$nroHash = (Get-FileHash -LiteralPath (Join-Path $root 'sd_install\switch\hongguo-switch.nro') -Algorithm SHA256).Hash
@(
    "generated: $(Get-Date -Format o)"
    "sha256_nro: $nroHash"
    "note: NRO only; delivery ZIP hash is in repository dist/checksums.txt outside this folder."
) | Set-Content -LiteralPath (Join-Path $meta 'checksums.txt') -Encoding UTF8

Get-ChildItem -LiteralPath (Join-Path $root 'dist') -Filter 'ui-*.png' | ForEach-Object {
    Copy-Item $_.FullName -Destination $meta -Force
}

$earlyNames = @(
    'desktop-playback.png', 'landscape-playback.png', 'rotated-playback.png',
    'portrait-playback.png', 'narrow-playback.png', 'short-landscape-playback.png',
    'narrow-browse.png', 'immersive-rotated.png', 'immersive-portrait.png'
)
foreach ($n in $earlyNames) {
    $p = Join-Path $root "dist\$n"
    if (Test-Path -LiteralPath $p) {
        Copy-Item $p -Destination (Join-Path $early $n) -Force
    }
}

$zipPath = Join-Path $root 'dist\hongguo-switch-delivery.zip'
if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
Compress-Archive -LiteralPath $pkgRoot -DestinationPath $zipPath -CompressionLevel Optimal

$zipHash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash
$zipSize = (Get-Item -LiteralPath $zipPath).Length
@(
    "generated: $(Get-Date -Format o)"
    "sha256_nro: $nroHash"
    "sha256_delivery_zip: $zipHash"
    "delivery_zip_bytes: $zipSize"
    "note: ZIP hash here only; dist-meta/checksums.txt inside ZIP is NRO-only."
) | Set-Content -LiteralPath (Join-Path $root 'dist\checksums.txt') -Encoding UTF8

Write-Output "STAGED: $stage"
Write-Output "ZIP: $zipPath"
Write-Output "ZIP_BYTES: $zipSize"
Write-Output "ZIP_SHA256: $zipHash"
Write-Output "NRO_SHA256: $nroHash"
