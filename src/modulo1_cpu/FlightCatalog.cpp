#include "FlightCatalog.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <random>
#include <set>
#include <sstream>

#include "../common/Console.h"

FlightCatalog& FlightCatalog::instance() {
    static FlightCatalog c;
    return c;
}

void FlightCatalog::loadDefault() {
    using AT = AircraftType;
    using OP = Operation;
    flights_ = {
        // id        aerolinea     aeronave           tipo          operacion       lleg raf prio comb
        {"V0-301",  "Conviasa",   "ATR-72",          AT::COMERCIAL, OP::ATERRIZAJE, 0, 5, 2, 60},
        {"AVR-1120","Avior",      "Boeing 737",      AT::COMERCIAL, OP::DESPEGUE,   1, 3, 2, 95},
        {"CRG-77",  "Transcarga", "Boeing 727F",     AT::CARGA,     OP::ATERRIZAJE, 2, 6, 7, 45},
        {"LER-450", "Laser",      "MD-82",           AT::COMERCIAL, OP::ATERRIZAJE, 3, 4, 3, 35},
        {"YV-2510", "Privado",    "Cessna Citation", AT::PRIVADO,   OP::DESPEGUE,   4, 2, 5, 90},
        {"ES-880",  "Estelar",    "Airbus A320",     AT::CHARTER,   OP::ATERRIZAJE, 5, 4, 4, 26},
        {"RUT-12",  "Rutaca",     "Boeing 737",      AT::COMERCIAL, OP::DESPEGUE,   6, 3, 2, 98},
        {"CRG-90",  "Transcarga", "ATR-72F",         AT::CARGA,     OP::DESPEGUE,   7, 5, 8, 80},
    };
}

void FlightCatalog::generateRandom(int n, unsigned seed) {
    // Cada generación usa una semilla distinta, pero la semilla base sigue
    // siendo reproducible desde la configuración.
    std::mt19937 rng(seed + generationCounter_++ * 7919U);
    const std::vector<std::pair<std::string, std::string>> airlines = {
        {"Conviasa", "V0"}, {"Avior", "AVR"}, {"Laser", "LER"}, {"Estelar", "ES"},
        {"Rutaca", "RUT"},  {"Turpial", "TUR"}, {"Transcarga", "CRG"}, {"Privado", "YV"}};
    const std::vector<std::string> models = {"Boeing 737", "ATR-72", "Airbus A320", "MD-82", "Embraer 190"};
    std::uniform_int_distribution<int> airlineD(0, (int)airlines.size() - 1);
    std::uniform_int_distribution<int> modelD(0, (int)models.size() - 1);
    std::uniform_int_distribution<int> gapD(0, 2), burstD(2, 7), numD(10, 999), opD(0, 1);
    std::uniform_int_distribution<int> emergencyD(0, 15), charterD(0, 1);
    std::uniform_int_distribution<int> fuelLandD(25, 80), fuelTakeoffD(85, 100);
    std::set<std::string> usedIds;

    flights_.clear();
    int arrival = 0;
    for (int i = 0; i < n; ++i) {
        auto [name, prefix] = airlines[airlineD(rng)];
        AircraftType type = AircraftType::COMERCIAL;
        if (name == "Transcarga") type = AircraftType::CARGA;
        else if (name == "Privado") type = AircraftType::PRIVADO;
        else if (name == "Estelar" && charterD(rng)) type = AircraftType::CHARTER;
        if (i > 0 && emergencyD(rng) == 0) type = AircraftType::EMERGENCIA;  // requerimiento M1

        Operation op = opD(rng) ? Operation::ATERRIZAJE : Operation::DESPEGUE;
        double fuel = op == Operation::ATERRIZAJE ? fuelLandD(rng) : fuelTakeoffD(rng);
        std::string id;
        do {
            id = prefix + "-" + std::to_string(numD(rng));
        } while (!usedIds.insert(id).second);
        int priority = defaultPriority(type);
        flights_.push_back({id, name, models[modelD(rng)], type, op, arrival, burstD(rng), priority, fuel});
        arrival += gapD(rng);
    }
}

bool FlightCatalog::setPriority(const std::string& flightId, int priority) {
    for (auto& f : flights_) {
        if (f.flightId == flightId) {
            f.priority = std::clamp(priority, 0, 9);
            return true;
        }
    }
    return false;
}

void FlightCatalog::print() const {
    std::lock_guard<std::mutex> lk(Console::mutex());
    std::cout << Color::BOLD << std::left << std::setw(4) << "#" << std::setw(10) << "Vuelo" << std::setw(12)
              << "Aerolinea" << std::setw(17) << "Aeronave" << std::setw(11) << "Tipo" << std::setw(12)
              << "Operacion" << std::setw(8) << "Lleg." << std::setw(8) << "Rafaga" << std::setw(6) << "Prio"
              << "Comb%" << Color::RESET << "\n";
    int i = 0;
    for (const auto& f : flights_) {
        std::cout << std::left << std::setw(4) << i++ << std::setw(10) << f.flightId << std::setw(12) << f.airline
                  << std::setw(17) << f.model << std::setw(11) << toString(f.type) << std::setw(12) << toString(f.op)
                  << std::setw(8) << f.arrival << std::setw(8) << f.burst << std::setw(6) << f.priority
                  << std::fixed << std::setprecision(0) << f.fuel << "\n";
    }
    std::cout << Color::GRAY << "(Prioridad: 0 = maxima/emergencia ... 9 = minima. Rafaga y llegada en ticks.)"
              << Color::RESET << std::endl;
}

std::unique_ptr<FlightPCB> FlightCatalog::makePCB(const FlightSpec& s, int pid) {
    auto p = std::make_unique<FlightPCB>();
    p->pid = pid;
    p->flightId = s.flightId;
    p->airline = s.airline;
    p->aircraftModel = s.model;
    p->type = s.type;
    p->operation = s.op;
    p->fuel = s.fuel;
    p->basePriority = p->priority = s.priority;
    p->emergency = (s.type == AircraftType::EMERGENCIA || s.priority == 0);
    p->arrivalTime = s.arrival;
    p->burstTime = p->remainingTime = std::max(1, s.burst);
    p->state = FlightState::NUEVO;
    return p;
}

void FlightCatalog::printPCB(const FlightPCB& p) {
    std::lock_guard<std::mutex> lk(Console::mutex());
    std::cout << Color::CYAN << "+------------- BLOQUE DE CONTROL DE VUELO (PCB) -------------+\n" << Color::RESET;
    auto row = [](const std::string& k, const std::string& v) {
        std::cout << "| " << std::left << std::setw(22) << k << ": " << std::setw(34) << v << "|\n";
    };
    std::ostringstream fuel;
    fuel << std::fixed << std::setprecision(1) << p.fuel << " %";
    row("PID", std::to_string(p.pid));
    row("ID del vuelo", p.flightId);
    row("Aerolinea / Aeronave", p.airline + " / " + p.aircraftModel);
    row("Tipo de aeronave", toString(p.type));
    row("Operacion", toString(p.operation));
    row("Nivel de combustible", fuel.str());
    row("Estado actual", toString(p.state.load()));
    row("Prioridad asignada", std::to_string(p.basePriority) + " (efectiva " + std::to_string(p.priority) + ")");
    row("Emergencia", p.emergency ? "SI" : "NO");
    row("Llegada (tick)", std::to_string(p.arrivalTime));
    row("Rafaga CPU / restante", std::to_string(p.burstTime) + " / " + std::to_string(p.remainingTime));
    std::cout << Color::CYAN << "+------------------------------------------------------------+" << Color::RESET
              << std::endl;
}
