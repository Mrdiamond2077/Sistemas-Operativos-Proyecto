@echo off
setlocal
if not exist build mkdir build

rem --- 1) MSVC (si Visual Studio Build Tools está instalado) ---
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VCVARS="
if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
)
if not defined VCVARS goto :try_gcc
if not exist "%VCVARS%" goto :try_gcc
call "%VCVARS%" >nul
if errorlevel 1 goto :try_gcc
where cl >nul 2>nul
if errorlevel 1 goto :try_gcc

echo Compilando con MSVC...
cl /nologo /std:c++20 /EHsc /utf-8 /W3 /O2 /Fe:build\aeropuerto_mcp.exe ^
    src\main.cpp ^
    src\common\Console.cpp ^
    src\common\Logger.cpp ^
    src\modulo1_cpu\FlightCatalog.cpp ^
    src\modulo1_cpu\CpuScheduler.cpp ^
    src\modulo1_cpu\Modulo1Cpu.cpp ^
    src\modulo2_sync\RunwayManager.cpp ^
    src\modulo2_sync\Modulo2Sync.cpp ^
    src\modulo3_mem\VirtualMemory.cpp ^
    src\modulo3_mem\Modulo3Mem.cpp ^
    src\modulo4_io\DiskScheduler.cpp ^
    src\modulo4_io\Modulo4IO.cpp ^
    src\modulo5_fs\AccessControl.cpp ^
    src\modulo5_fs\FileSystem.cpp ^
    src\modulo5_fs\Modulo5FS.cpp ^
    src\simulation\AirportSimulation.cpp ^
    /Fo:build\
if errorlevel 1 exit /b 1
echo Compilacion exitosa: build\aeropuerto_mcp.exe
exit /b 0

rem --- 2) GCC/WinLibs portátil (winget) ---
:try_gcc
where g++ >nul 2>nul
if not errorlevel 1 goto :have_gcc

set "PATH=%LOCALAPPDATA%\Microsoft\WinGet\Links;%PATH%"
for /d %%p in ("%LOCALAPPDATA%\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_*") do set "PATH=%%p\mingw64\bin;%PATH%"
where g++ >nul 2>nul
if errorlevel 1 (
    echo No se encontro compilador. Instale una de estas opciones:
    echo   winget install --id Microsoft.VisualStudio.2022.BuildTools --exact --scope user
    echo   winget install --id BrechtSanders.WinLibs.POSIX.UCRT --exact --scope user
    exit /b 1
)

:have_gcc
echo Compilando con g++...
g++ -std=c++20 -O2 -Wall -Wextra -static -pthread -o build\aeropuerto_mcp.exe ^
    src\main.cpp ^
    src\common\Console.cpp ^
    src\common\Logger.cpp ^
    src\modulo1_cpu\FlightCatalog.cpp ^
    src\modulo1_cpu\CpuScheduler.cpp ^
    src\modulo1_cpu\Modulo1Cpu.cpp ^
    src\modulo2_sync\RunwayManager.cpp ^
    src\modulo2_sync\Modulo2Sync.cpp ^
    src\modulo3_mem\VirtualMemory.cpp ^
    src\modulo3_mem\Modulo3Mem.cpp ^
    src\modulo4_io\DiskScheduler.cpp ^
    src\modulo4_io\Modulo4IO.cpp ^
    src\modulo5_fs\AccessControl.cpp ^
    src\modulo5_fs\FileSystem.cpp ^
    src\modulo5_fs\Modulo5FS.cpp ^
    src\simulation\AirportSimulation.cpp
if errorlevel 1 exit /b 1
echo Compilacion exitosa: build\aeropuerto_mcp.exe
exit /b 0
