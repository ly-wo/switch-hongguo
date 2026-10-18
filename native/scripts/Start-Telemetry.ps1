param(
    [ValidateRange(1, 65535)]
    [int]$Port = 28772,
    [string]$ListenAddress,
    [string]$SdRoot,
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '..\..\hardware-debug\telemetry')
)

$ErrorActionPreference = 'Stop'

function Get-LanIPv4 {
    $probe = [System.Net.Sockets.UdpClient]::new()
    try {
        $probe.Connect('1.1.1.1', 53)
        return ([System.Net.IPEndPoint]$probe.Client.LocalEndPoint).Address.ToString()
    } finally {
        $probe.Dispose()
    }
}

if ([string]::IsNullOrWhiteSpace($ListenAddress)) {
    $ListenAddress = Get-LanIPv4
}

$parsedAddress = $null
if (-not [System.Net.IPAddress]::TryParse($ListenAddress, [ref]$parsedAddress) -or
    $parsedAddress.AddressFamily -ne [System.Net.Sockets.AddressFamily]::InterNetwork) {
    throw "ListenAddress must be an IPv4 address, got: $ListenAddress"
}

$config = @(
    '# hongguo-native telemetry; remote transport is opt-in.'
    'enabled=true'
    "host=$ListenAddress"
    "port=$Port"
) -join [Environment]::NewLine

if ($SdRoot) {
    $resolvedSdRoot = (Resolve-Path -LiteralPath $SdRoot).Path
    $configDirectory = Join-Path $resolvedSdRoot 'switch\.hongguo-native'
    $configPath = Join-Path $configDirectory 'telemetry.ini'
    New-Item -ItemType Directory -Path $configDirectory -Force | Out-Null
    Set-Content -LiteralPath $configPath -Value $config -Encoding ascii
    Write-Host "Telemetry config written to $configPath"
} else {
    Write-Host 'Remote telemetry is enabled by placing this file at:'
    Write-Host '  sdmc:/switch/.hongguo-native/telemetry.ini'
    Write-Host ''
    Write-Host $config
    Write-Host ''
}

$resolvedOutput = [System.IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Path $resolvedOutput -Force | Out-Null
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
$capturePath = Join-Path $resolvedOutput "hongguo-telemetry-$stamp.jsonl"

$listener = [System.Net.Sockets.UdpClient]::new($Port)
$listener.Client.ReceiveTimeout = 500
$remote = [System.Net.IPEndPoint]::new([System.Net.IPAddress]::Any, 0)

Write-Host "Listening on UDP 0.0.0.0:$Port (PC address $ListenAddress)"
Write-Host "Saving raw JSONL to $capturePath"
Write-Host 'Start the NRO. Press Ctrl+C to stop.'

try {
    while ($true) {
        try {
            $packet = $listener.Receive([ref]$remote)
        } catch [System.Net.Sockets.SocketException] {
            if ($_.Exception.SocketErrorCode -eq [System.Net.Sockets.SocketError]::TimedOut) { continue }
            throw
        }
        $line = [System.Text.Encoding]::UTF8.GetString($packet).Trim()
        if (-not $line) { continue }
        Add-Content -LiteralPath $capturePath -Value $line -Encoding utf8
        try {
            $event = $line | ConvertFrom-Json
            $label = "{0}.{1}" -f $event.component, $event.event
            Write-Host ("[{0}] {1,-7} {2}  from {3}" -f $event.ts, $event.level, $label, $remote.Address)
        } catch {
            Write-Warning "Invalid telemetry packet from $($remote.Address); raw packet was saved."
        }
    }
} finally {
    $listener.Dispose()
    Write-Host "Capture saved to $capturePath"
}
