param(
    [string]$Output = ""
)
$ErrorActionPreference = 'Stop'
if (-not $Output) {
    $Output = Join-Path (Resolve-Path (Join-Path $PSScriptRoot '..')).Path 'resources\icon.jpg'
}

Add-Type -AssemblyName System.Drawing
$bitmap = [System.Drawing.Bitmap]::new(256, 256)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
try {
    $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $graphics.Clear([System.Drawing.Color]::FromArgb(250, 250, 248))
    $coral = [System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(244, 77, 88))
    $white = [System.Drawing.SolidBrush]::new([System.Drawing.Color]::White)
    try {
        $graphics.FillEllipse($coral, 28, 28, 200, 200)
        $triangle = [System.Drawing.Point[]]@(
            [System.Drawing.Point]::new(105, 82),
            [System.Drawing.Point]::new(105, 174),
            [System.Drawing.Point]::new(177, 128)
        )
        $graphics.FillPolygon($white, $triangle)
    } finally {
        $coral.Dispose()
        $white.Dispose()
    }
    $codec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() |
        Where-Object MimeType -eq 'image/jpeg' |
        Select-Object -First 1
    $parameters = [System.Drawing.Imaging.EncoderParameters]::new(1)
    try {
        $parameters.Param[0] = [System.Drawing.Imaging.EncoderParameter]::new(
            [System.Drawing.Imaging.Encoder]::Quality, [long]95)
        $bitmap.Save($Output, $codec, $parameters)
    } finally {
        $parameters.Dispose()
    }
} finally {
    $graphics.Dispose()
    $bitmap.Dispose()
}
Write-Host "Generated $Output"
