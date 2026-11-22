cmake_minimum_required(VERSION 3.16)
project(AeropuertoMCP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Threads REQUIRED)

add_executable(aeropuerto_mcp
    src/main.cpp
    src/common/Console.cpp
    src/common/Logger.cpp
    src/modulo1_cpu/FlightCatalog.cpp
    src/modulo1_cpu/CpuScheduler.cpp
    src/modulo1_cpu/Modulo1Cpu.cpp
    src/modulo2_sync/RunwayManager.cpp
    src/modulo2_sync/Modulo2Sync.cpp
    src/modulo3_mem/VirtualMemory.cpp
    src/modulo3_mem/Modulo3Mem.cpp
    src/modulo4_io/DiskScheduler.cpp
    src/modulo4_io/Modulo4IO.cpp
    src/modulo5_fs/AccessControl.cpp
    src/modulo5_fs/FileSystem.cpp
    src/modulo5_fs/Modulo5FS.cpp
    src/simulation/AirportSimulation.cpp
)
target_link_libraries(aeropuerto_mcp PRIVATE Threads::Threads)
