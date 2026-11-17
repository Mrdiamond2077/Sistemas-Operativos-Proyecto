@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo No se encontro vcvars64.bat
    exit /b 1
)
if not exist build mkdir build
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
