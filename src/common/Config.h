#pragma once
// =============================================================================
//  Config.h  -  Parámetros globales del sistema (modificables solo por el
//  Administrador / Director de Operaciones según la matriz de accesos).
// =============================================================================
#include <string>

enum class CpuAlgorithm { FCFS, SJF, SRTF, PRIORIDAD, ROUND_ROBIN };
enum class PageAlgorithm { FIFO, LRU, CLOCK };
enum class DiskAlgorithm { FCFS, SSTF, SCAN, CLOOK };

inline std::string toString(CpuAlgorithm a) {
    switch (a) {
        case CpuAlgorithm::FCFS: return "FCFS";
        case CpuAlgorithm::SJF: return "SJF";
        case CpuAlgorithm::SRTF: return "SRTF";
        case CpuAlgorithm::PRIORIDAD: return "PRIORIDAD";
        case CpuAlgorithm::ROUND_ROBIN: return "ROUND ROBIN";
    }
    return "?";
}

inline std::string toString(PageAlgorithm a) {
    switch (a) {
        case PageAlgorithm::FIFO: return "FIFO";
        case PageAlgorithm::LRU: return "LRU";
        case PageAlgorithm::CLOCK: return "RELOJ";
    }
    return "?";
}

inline std::string toString(DiskAlgorithm a) {
    switch (a) {
        case DiskAlgorithm::FCFS: return "FCFS";
        case DiskAlgorithm::SSTF: return "SSTF";
        case DiskAlgorithm::SCAN: return "SCAN";
        case DiskAlgorithm::CLOOK: return "C-LOOK";
    }
    return "?";
}

struct SystemConfig {
    // --- Reloj de la simulación ---
    int tickMs = 250;                 // duración real (ms) de un "tick" de CPU

    // --- Módulo 1: planificación de CPU ---
    CpuAlgorithm cpuAlgorithm = CpuAlgorithm::PRIORIDAD;
    int quantum = 2;                  // ticks (Round Robin)
    int lowFuelThreshold = 20;        // % de combustible que dispara emergencia
    double fuelBurnPerTick = 1.5;     // % que consume un vuelo en espera de aterrizar

    // --- Módulo 2: sincronización ---
    int numRunways = 2;
    int numTaxiways = 2;
    int bufferSize = 3;               // buffer circular radar -> torre
    int airspaceCapacity = 5;         // semáforo: aeronaves activas simultáneas
    bool agingEnabled = true;
    int agingInterval = 4;            // cada N ticks de espera la prioridad mejora 1 nivel

    // --- Módulo 3: memoria virtual ---
    int numFrames = 6;
    int pageSize = 64;                // bytes (cada traza de radar ocupa 16 bytes)
    int pagesPerFlight = 4;
    PageAlgorithm pageAlgorithm = PageAlgorithm::LRU;
    bool echoMemory = false;          // mostrar cada fallo de página en consola

    // --- Módulo 4: disco (cintas de equipaje) ---
    DiskAlgorithm diskAlgorithm = DiskAlgorithm::SSTF;
    int diskCylinders = 200;
    int diskHeadStart = 50;

    unsigned seed = 2026;             // semilla para resultados reproducibles
};

inline SystemConfig& config() {
    static SystemConfig c;
    return c;
}
