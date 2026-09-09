@echo off
cd /d "%~dp0"
cmake -S . -B build-admin -DARENA_ADMIN=ON -DBUILD_TESTING=OFF --log-level=WARNING
if errorlevel 1 exit /b 1
cmake --build build-admin --config Release --target ArenaColiseum --parallel 4
if errorlevel 1 exit /b 1
start "" "build-admin\Release\ArenaColiseumAdmin.exe"
