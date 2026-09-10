@echo off
setlocal
cd /d "%~dp0"
cmake --preset msvc-release
if errorlevel 1 exit /b 1
cmake --build --preset msvc-release --target ArenaColiseum
exit /b %ERRORLEVEL%
