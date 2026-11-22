#pragma once
// =============================================================================
//  MÓDULO 1 (Aracelis) - FlightCatalog.h
//  Plan de vuelos del día (la "carga de trabajo" del planificador).
// =============================================================================
#include <memory>
#include <string>
#include <vector>

#include "FlightPCB.h"

struct FlightSpec {
    std::string flightId;
    std::string airline;
    std::string model;
    AircraftType type;
    Operation op;
    int arrival;     // tick de llegada / detección
    int burst;       // ráfaga de CPU (ticks)
    int priority;    // 0 = máxima
    double fuel;     // % combustible
};

class FlightCatalog {
public:
    static FlightCatalog& instance();

    std::vector<FlightSpec>& flights() { return flights_; }
    void loadDefault();
    void generateRandom(int n, unsigned seed);
    bool setPriority(const std::string& flightId, int priority);
    void print() const;

    static std::unique_ptr<FlightPCB> makePCB(const FlightSpec& s, int pid);
    static void printPCB(const FlightPCB& p);

private:
    FlightCatalog() { loadDefault(); }
    std::vector<FlightSpec> flights_;
    unsigned generationCounter_ = 0;
};
