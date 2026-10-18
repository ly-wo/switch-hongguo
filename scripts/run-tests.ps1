$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

function Invoke-NodeTest {
    param([Parameter(Mandatory)][string]$RelativePath)
    $file = Join-Path $root $RelativePath
    if (-not (Test-Path -LiteralPath $file)) { throw "Missing test file: $file" }
    & node $file
    if ($LASTEXITCODE -ne 0) {
        throw "Test failed: $RelativePath (exit $LASTEXITCODE)"
    }
}

Invoke-NodeTest 'test\user-message.unit.test.js'
Invoke-NodeTest 'test\episode-focus.unit.test.js'
Invoke-NodeTest 'test\playback-commit.unit.test.js'
Invoke-NodeTest 'test\cover-url.unit.test.js'
Invoke-NodeTest 'test\watch-history.unit.test.js'
Invoke-NodeTest 'test\focus-nav.unit.test.js'
Invoke-NodeTest 'test\player-layout.unit.test.js'
Invoke-NodeTest 'test\player-immersive.unit.test.js'
Invoke-NodeTest 'test\app-behavior.test.js'
Invoke-NodeTest 'test\app-ui.regression.test.js'
Invoke-NodeTest 'test\http-proxy-close.test.js'
Invoke-NodeTest 'test\play-canonical.fixture.test.js'
Invoke-NodeTest 'test\bridge-logic.test.js'
Invoke-NodeTest 'test\config-rules.test.js'
Invoke-NodeTest 'test\http.unit.test.js'
Invoke-NodeTest 'test\http-integration.test.js'
