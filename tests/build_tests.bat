@echo off
setlocal EnableExtensions
cd /d "%~dp0.."

set "VCVARS="
if exist "D:\C++\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=D:\C++\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Professional\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Enterprise\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS if exist "C:\Program Files\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=C:\Program Files\Microsoft Visual Studio\2019\Community\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS (
  set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
  if exist "%VSWHERE%" for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath 2^>nul`) do set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
)
if not defined VCVARS (
  echo [ERROR] Visual Studio C++ toolchain not found.
  exit /b 1
)

call "%VCVARS%" >nul
if errorlevel 1 exit /b 1
if not exist "build\tests\obj" mkdir "build\tests\obj"

echo [1/4] Compiling ProfileStore tests...
cl /nologo /std:c++17 /EHsc /utf-8 /W3 /permissive- /DNOMINMAX /I src /I tests ^
  tests\ProfileStoreTests.cpp src\ui\ProfileStore.cpp ^
  /Fo:build\tests\obj\ /Fd:build\tests\profile_store_tests.pdb ^
  /Fe:build\tests\profile_store_tests.exe
if errorlevel 1 (
  echo [ERROR] ProfileStore tests failed to compile.
  exit /b 1
)

echo [2/4] Running ProfileStore tests...
"build\tests\profile_store_tests.exe"
if errorlevel 1 exit /b 1

echo [3/4] Compiling Registry tests...
cl /nologo /std:c++17 /EHsc /utf-8 /W3 /permissive- /DNOMINMAX /I src /I tests ^
  tests\RegistryTests.cpp ^
  /Fo:build\tests\obj\ /Fd:build\tests\registry_tests.pdb ^
  /Fe:build\tests\registry_tests.exe
if errorlevel 1 (
  echo [ERROR] Registry tests failed to compile.
  exit /b 1
)

echo [4/4] Running Registry tests...
"build\tests\registry_tests.exe"
if errorlevel 1 exit /b 1

echo TEST_OK
exit /b 0
