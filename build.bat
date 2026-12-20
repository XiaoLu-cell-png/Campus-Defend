@echo off
setlocal EnableExtensions
cd /d "%~dp0"
set "VCVARS="
if exist "D:\C++\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=D:\C++\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2019\Professional\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2019\Professional\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS (
  set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
  if exist "%VSWHERE%" for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
)
if not defined VCVARS (
  echo [ERROR] Visual Studio C++ toolchain not found.
  echo Install "Desktop development with C++" in Visual Studio Installer.
  exit /b 1
)
echo [1/3] Using "%VCVARS%"
call "%VCVARS%" >nul
if errorlevel 1 exit /b 1
if not exist "build" mkdir "build"
if not exist "build\obj" mkdir "build\obj"
echo [2/3] Compiling...
cl /nologo /std:c++17 /EHsc /utf-8 /W3 /permissive- /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I src ^
  src\main.cpp ^
  src\core\Renderer.cpp ^
  src\core\Map.cpp ^
  src\core\MapRenderer.cpp ^
  src\core\Game.cpp ^
  src\core\EventSystem.cpp ^
  src\core\Sound.cpp ^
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
  src\ui\ProfileStore.cpp ^
  /Fo:build\obj\ /Fd:build\CampusWordDefense.pdb ^
  /Fe:build\CampusWordDefense.exe ^
  /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:app.manifest ^
  gdiplus.lib user32.lib gdi32.lib ole32.lib winmm.lib
if errorlevel 1 (
  echo [ERROR] Build failed.
  exit /b 1
)
echo [3/3] BUILD_OK
echo Run: build\CampusWordDefense.exe
exit /b 0