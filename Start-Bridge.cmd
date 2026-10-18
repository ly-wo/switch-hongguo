@echo off
setlocal EnableExtensions
where node >nul 2>&1
if errorlevel 1 (
  echo [hongguo-switch] Node.js not found. Install from https://nodejs.org/ ^(Node 18+ direct OK; proxy needs Node 24.5+ with NODE_USE_ENV_PROXY^).
  pause
  exit /b 1
)
cd /d "%~dp0bridge"
if errorlevel 1 (
  echo [hongguo-switch] bridge folder missing next to this script.
  pause
  exit /b 1
)
echo [hongguo-switch] Default: direct connection, listen 0.0.0.0:8765
echo Optional: set HONGGUO_BRIDGE_PORT / HONGGUO_BRIDGE_HOST before run.
echo Optional proxy: see README ^(NODE_USE_ENV_PROXY on supported Node only^).
node server.js
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" echo [hongguo-switch] server exited with code %RC%
pause
exit /b %RC%
