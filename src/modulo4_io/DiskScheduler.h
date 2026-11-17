#pragma once
// =============================================================================
//  MÓDULO 4 (Montoya) - DiskScheduler.h
//  Subsistema de E/S y Planificación de Cintas de Equipaje (Disco Magnético).
//  Posiciones de la cinta = cilindros del disco [0 .. maxCylinder - 1].
//  Algoritmos: FCFS, SSTF, SCAN (Ascensor), C-LOOK.
// =============================================================================
#include <string>
#include <vector>

#include "../common/Config.h"

struct BaggageRequest {
    std::string flightId;
    int cylinder = 0;  // posición en la cinta (0 .. maxCylinder - 1)
};

struct DiskPlanResult {
    DiskAlgorithm alg;
    int initialHead = 0;
    int totalMovement = 0;
    double averageSeek = 0.0;
    std::vector<int> sequence;  // orden de cilindros visitados (sin incluir initialHead si no es extremo)
};

class DiskScheduler {
public:
    static DiskPlanResult schedule(DiskAlgorithm alg, int initialHead, int maxCylinders,
                                   const std::vector<BaggageRequest>& requests, bool directionUp = true);

    static std::vector<BaggageRequest> generateRandomRequests(int count, int maxCylinders, unsigned seed);
    static void printResult(const DiskPlanResult& res);
};
