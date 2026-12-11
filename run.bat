@echo off
cd /d "%~dp0"
if not exist "build\CampusWordDefense.exe" call build.bat
if errorlevel 1 exit /b 1
start "" "build\CampusWordDefense.exe"