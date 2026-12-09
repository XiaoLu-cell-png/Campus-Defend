@echo off
setlocal EnableExtensions
cd /d "%~dp0"

rem ---- 1. locate Visual Studio ------------------------------------------------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"

set "VCVARS="
if exist "%VSWHERE%" (
    for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
        if exist "%%i\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
    )
)

if not defined VCVARS (
    for %%p in (
        "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
        "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
        "%ProgramFiles%\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"
        "%ProgramFiles%\Microsoft Visual Studio\2019\Professional\VC\Auxiliary\Build\vcvars64.bat"
    ) do (
        if exist %%p set "VCVARS=%%~p"
    )
)

if not defined VCVARS (
    echo [ERROR] 未找到 Visual Studio C++ 工具链。
    echo         请安装 "Visual Studio Installer -^> 使用 C++ 的桌面开发"。
    exit /b 1
)

echo [1/3] 使用: "%VCVARS%"
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1

rem ---- 2. build ---------------------------------------------------------------
if not exist "build" mkdir "build"
if not exist "build\obj" mkdir "build\obj"

echo [2/3] 编译...
cl /nologo /std:c++17 /EHsc /utf-8 /W3 /permissive- /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I src ^
  src\main.cpp ^
  src\core\Renderer.cpp ^
  src\core\Map.cpp ^
  src\core\MapRenderer.cpp ^
  src\core\Game.cpp ^
  src\tower\TowerCatalog.cpp ^
  src\tower\Tower.cpp ^
  src\tower\TowerManager.cpp ^
  src\tower\TowerDraw.cpp ^
  src\monster\Effects.cpp ^
  src\monster\Monster.cpp ^
  src\monster\MonsterManager.cpp ^
  src\monster\MonsterDraw.cpp ^
  src\ui\WaveManager.cpp ^
  src\ui\UI.cpp ^
  /Fo:build\obj\ /Fd:build\CampusWordDefense.pdb ^
  /Fe:build\CampusWordDefense.exe ^
  /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:app.manifest ^
  gdiplus.lib user32.lib gdi32.lib ole32.lib winmm.lib

if errorlevel 1 (
    echo.
    echo [ERROR] 编译失败，请把上面的第一条 error 发到群里。
    exit /b 1
)

echo [3/3] BUILD_OK
echo       运行: build\CampusWordDefense.exe  或双击 run.bat
exit /b 0
