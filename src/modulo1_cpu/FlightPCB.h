#pragma once
// =============================================================================
//  MÓDULO 1 (Aracelis) - FlightPCB.h
//  Bloque de Control de Vuelo (equivalente al PCB de un sistema operativo).
//  Cada aeronave = un proceso/hilo. Este struct guarda todo lo que el
//  planificador necesita saber de ella.
// =============================================================================
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <string>

// Diagrama clásico de estados de un proceso
enum class FlightState { NUEVO, LISTO, EJECUCION, BLOQUEADO, TERMINADO };
enum class AircraftType { COMERCIAL, CARGA, PRIVADO, CHARTER, EMERGENCIA };
enum class Operation { ATERRIZAJE, DESPEGUE };

inline std::string toString(FlightState s) {
    switch (s) {
        case FlightState::NUEVO: return "NUEVO";
        case FlightState::LISTO: return "LISTO";
        case FlightState::EJECUCION: return "EN EJECUCION";
        case FlightState::BLOQUEADO: return "BLOQUEADO";
        case FlightState::TERMINADO: return "TERMINADO";
    }
    return "?";
}

inline std::string toString(AircraftType t) {
    switch (t) {
        case AircraftType::COMERCIAL: return "COMERCIAL";
        case AircraftType::CARGA: return "CARGA";
        case AircraftType::PRIVADO: return "PRIVADO";
        case AircraftType::CHARTER: return "CHARTER";
        case AircraftType::EMERGENCIA: return "EMERGENCIA";
    }
    return "?";
}

inline std::string toString(Operation o) { return o == Operation::ATERRIZAJE ? "ATERRIZAJE" : "DESPEGUE"; }

// Prioridad por defecto según el tipo (0 = máxima, 9 = mínima)
inline int defaultPriority(AircraftType t) {
    switch (t) {
        case AircraftType::EMERGENCIA: return 0;
        case AircraftType::COMERCIAL: return 2;
        case AircraftType::CHARTER: return 4;
        case AircraftType::PRIVADO: return 5;
        case AircraftType::CARGA: return 7;
    }
    return 5;
}

struct FlightPCB {
    // ---- Identificación ----
    int pid = 0;                       // identificador interno del "proceso"
    std::string flightId;              // ID del vuelo (ej. V0-301)
    std::string airline;
    std::string aircraftModel;
    AircraftType type = AircraftType::COMERCIAL;   // tipo de aeronave
    Operation operation = Operation::ATERRIZAJE;

    // ---- Estado ----
    double fuel = 100.0;                                  // nivel de combustible (%)
    std::atomic<FlightState> state{FlightState::NUEVO};   // estado actual (atómico: lo leen varios hilos)
    int basePriority = 5;                                 // prioridad asignada
    int priority = 5;                                     // prioridad efectiva (puede mejorar por aging)
    bool emergency = false;

    // ---- Datos de planificación (en ticks) ----
    int arrivalTime = 0;     // llegada a la cola de listos
    int burstTime = 1;       // ráfaga de CPU = ticks que la torre necesita para procesar la autorización
    int remainingTime = 1;   // ráfaga restante (SRTF / desalojo)
    int startTime = -1;      // primera vez que obtuvo la CPU
    int finishTime = -1;     // fin de la ráfaga de CPU
    int waitingTime = 0;     // ticks acumulados en la cola de listos
    int completionTick = -1; // tick en que liberó la pista (operación completa)

    // ---- Recursos asignados ----
    int runway = -1;
    int taxiway = -1;

    // ---- Sincronización hilo-del-vuelo <-> despachador de la torre ----
    std::mutex m;
    std::condition_variable cv;
    bool cpuGranted = false;   // la torre le concedió 1 tick de CPU
    bool tickDone = false;     // el hilo terminó su tick
    bool burstDone = false;    // terminó toda su ráfaga

    // El hilo del vuelo lo activa DESPUÉS de enterAirspace(). El despachador
    // no concede CPU hasta verlo: evita esperar a un hilo bloqueado en el semáforo.
    std::atomic<bool> airspaceEntered{false};
};
