@echo off
setlocal
cd /d "%~dp0"
if not exist "build\CampusWordDefense.exe" (
    echo 还没有编译，先运行 build.bat ...
    call build.bat
    if errorlevel 1 exit /b 1
)
start "" "build\CampusWordDefense.exe"
exit /b 0
