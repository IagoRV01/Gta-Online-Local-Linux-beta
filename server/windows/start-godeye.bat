@echo off
rem Starts GodEye's web server in this window, without the desktop window (./build.sh godeye makes GodEye.exe).
rem Config: godeye\backend\godeye.json (copy godeye.example.json). The map data comes from tools\godeye-map.
cd /d "%~dp0..\.."
title GodEye
build\GodEye.exe --server godeye\backend\godeye.json
echo.
echo GodEye stopped (exit code %errorlevel%).
pause
