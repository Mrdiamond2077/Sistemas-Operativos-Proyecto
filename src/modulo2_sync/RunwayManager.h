#pragma once
// =============================================================================
//  MÓDULO 2 (José) - RunwayManager.h
//  Gestión de Pistas de Aterrizaje/Despegue y Calles de Rodaje (recursos críticos).
//  Prevención de Deadlocks (Ruptura de las condiciones de Coffman):
//   - Ordenación total de recursos (rompe Espera Circular):
//     Siempre se solicita Pista ANTES que Calle de Rodaje, o en un único
//     bloqueo atómico bajo un mutex maestro (rompe Retención y Espera).
//   - Semáforo contador para limitar la capacidad del espacio aéreo.
// =============================================================================
#include <condition_variable>
#include <mutex>
#include <semaphore>
#include <string>
#include <vector>

struct ResourceAllocation {
    int runwayId = -1;
    int taxiwayId = -1;
};

class RunwayManager {
public:
    RunwayManager(int numRunways, int numTaxiways, int airspaceCapacity);

    // Control de capacidad del espacio aéreo (semáforo)
    void enterAirspace(const std::string& flightId);
    void leaveAirspace(const std::string& flightId);

    // Adquisición atómica de Pista + Rodaje (rompe Retención y Espera / Espera Circular)
    ResourceAllocation acquireRunwayAndTaxiway(const std::string& flightId, bool emergency);
    void releaseRunwayAndTaxiway(const std::string& flightId, const ResourceAllocation& alloc);

    void printStatus() const;
    int totalGrants() const;

private:
    int numRunways_;
    int numTaxiways_;
    std::vector<bool> runwayBusy_;
    std::vector<std::string> runwayOwner_;
    std::vector<bool> taxiwayBusy_;
    std::vector<std::string> taxiwayOwner_;

    mutable std::mutex m_;
    std::condition_variable cv_;
    std::counting_semaphore<> airspaceSem_;
    int waitingEmergencies_ = 0;
    int totalGrants_ = 0;
};
