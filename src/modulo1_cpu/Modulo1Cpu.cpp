#include "Modulo1Cpu.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <memory>
#include <vector>

#include "../common/Config.h"
#include "../common/Console.h"
#include "../common/Logger.h"
#include "CpuScheduler.h"
#include "FlightCatalog.h"

namespace Modulo1Cpu {

namespace {
struct CpuSimResult {
    CpuAlgorithm alg;
    double avgWait = 0;
    double avgTurnaround = 0;
    double avgResponse = 0;
    int totalTicks = 0;
    int dispatches = 0;
    int preemptions = 0;
    std::string gantt;
};

CpuSimResult runOffline(CpuAlgorithm alg, int quantum, bool aging, int agingInterval) {
    const auto& specs = FlightCatalog::instance().flights();
    std::vector<std::unique_ptr<FlightPCB>> pcbs;
    for (int i = 0; i < (int)specs.size(); ++i) {
        pcbs.push_back(FlightCatalog::makePCB(specs[i], i + 1));
    }

    CpuScheduler sched(alg, quantum, aging, agingInterval, FlightState::TERMINADO);
    int n = (int)pcbs.size();
    int done = 0;
    int now = 0;
    std::string gantt;

    while (done < n && now < 500) {
        for (auto& p : pcbs) {
            if (p->arrivalTime == now && p->state == FlightState::NUEVO) {
                sched.admit(p.get(), now);
            }
        }
        FlightPCB* cur = sched.dispatch(now);
        if (cur) {
            gantt += "[" + std::to_string(now) + ":" + cur->flightId + "]";
            if (sched.tickExecuted(now)) done++;
        } else {
            gantt += "[" + std::to_string(now) + ":IDLE]";
        }
        now++;
    }

    CpuSimResult res;
    res.alg = alg;
    res.totalTicks = now;
    res.dispatches = sched.dispatches();
    res.preemptions = sched.preemptions();
    res.gantt = gantt;

    double sumW = 0, sumT = 0, sumR = 0;
    for (const auto& p : pcbs) {
        int turnaround = (p->finishTime > 0 ? p->finishTime : now) - p->arrivalTime;
        int resp = (p->startTime >= 0 ? p->startTime : now) - p->arrivalTime;
        sumW += p->waitingTime;
        sumT += turnaround;
        sumR += resp;
    }
    if (n > 0) {
        res.avgWait = sumW / n;
        res.avgTurnaround = sumT / n;
        res.avgResponse = sumR / n;
    }
    return res;
}
}  // namespace

void compareAlgorithms() {
    Console::header("COMPARACION DE ALGORITMOS DE PLANIFICACION DE CPU");
    const CpuAlgorithm algs[] = {CpuAlgorithm::FCFS, CpuAlgorithm::SJF, CpuAlgorithm::SRTF,
                                 CpuAlgorithm::PRIORIDAD, CpuAlgorithm::ROUND_ROBIN};
    std::vector<CpuSimResult> results;
    for (auto a : algs) {
        results.push_back(runOffline(a, config().quantum, config().agingEnabled, config().agingInterval));
    }

    {
        std::lock_guard<std::mutex> lk(Console::mutex());
        std::cout << Color::BOLD << std::left << std::setw(14) << "Algoritmo" << std::setw(12) << "Esp.Prom"
                  << std::setw(12) << "Ret.Prom" << std::setw(12) << "Resp.Prom" << std::setw(12) << "Despachos"
                  << "Desalojos" << Color::RESET << "\n";
        std::cout << std::string(72, '-') << "\n";
        for (const auto& r : results) {
            std::cout << std::left << std::setw(14) << toString(r.alg) << std::fixed << std::setprecision(2)
                      << std::setw(12) << r.avgWait << std::setw(12) << r.avgTurnaround << std::setw(12)
                      << r.avgResponse << std::setw(12) << r.dispatches << r.preemptions << "\n";
        }
        std::cout << "\n" << Color::CYAN << "Diagrama de Gantt (algoritmo activo: "
                  << toString(config().cpuAlgorithm) << "):" << Color::RESET << "\n";
        for (const auto& r : results) {
            if (r.alg == config().cpuAlgorithm) {
                std::cout << r.gantt << "\n";
            }
        }
        std::cout << std::flush;
    }

    Logger::log(LogCategory::CPU, "CPU-COMP",
                "Comparacion ejecutada sobre " + std::to_string(FlightCatalog::instance().flights().size()) +
                    " vuelos (quantum=" + std::to_string(config().quantum) + ").",
                false);
}

void menu(const Session& session) {
    while (true) {
        Console::header("MODULO 1 (ARACELIS): CONTROL DE VUELOS Y PLANIFICADOR CPU");
        Console::println(
            "1. Ver catalogo de vuelos del dia\n"
            "2. Inspeccionar Bloque de Control de Vuelo (PCB)\n"
            "3. Comparar algoritmos de planificacion (FCFS, SJF, SRTF, Prioridad, RR)\n"
            "4. Cambiar prioridad de un vuelo (Controlador / Administrador)\n"
            "5. Generar catalogo aleatorio / restaurar por defecto (Administrador)\n"
            "6. Seleccionar algoritmo de CPU activo y quantum (Administrador)\n"
            "0. Volver al menu principal");
        int op = Console::readInt("Seleccione una opcion", 0, 6, 0);
        if (op == 0) break;
        switch (op) {
            case 1:
                if (session.require(Resource::PLANIFICADOR_CPU, P_READ, "Ver catalogo de vuelos"))
                    FlightCatalog::instance().print();
                break;
            case 2:
                if (session.require(Resource::PLANIFICADOR_CPU, P_READ, "Inspeccionar PCB")) {
                    const auto& fl = FlightCatalog::instance().flights();
                    FlightCatalog::instance().print();
                    if (fl.empty()) {
                        Console::warn("No hay vuelos para inspeccionar.");
                        break;
                    }
                    int idx = Console::readInt("Indice del vuelo", 0, (int)fl.size() - 1, 0);
                    auto pcb = FlightCatalog::makePCB(fl[idx], idx + 1);
                    FlightCatalog::printPCB(*pcb);
                }
                break;
            case 3:
                if (session.require(Resource::PLANIFICADOR_CPU, P_EXEC, "Comparar algoritmos CPU"))
                    compareAlgorithms();
                break;
            case 4:
                if (session.require(Resource::PRIORIDADES, P_WRITE, "Cambiar prioridad de vuelo")) {
                    FlightCatalog::instance().print();
                    std::string id = Console::readLine("ID del vuelo (ej. CRG-77): ");
                    int pr = Console::readInt("Nueva prioridad (0=maxima, 9=minima)", 0, 9, 2);
                    if (FlightCatalog::instance().setPriority(id, pr)) {
                        Console::ok("Prioridad de " + id + " actualizada a " + std::to_string(pr));
                        Logger::log(LogCategory::CPU, "PRIORIDAD",
                                    session.user.username + " cambio prioridad de " + id + " a " + std::to_string(pr),
                                    false);
                    } else {
                        Console::error("No se encontro el vuelo " + id);
                    }
                }
                break;
            case 5:
                if (session.require(Resource::PARAMETROS, P_WRITE, "Regenerar catalogo")) {
                    if (Console::confirm("Generar nuevo catalogo aleatorio? (No = restaurar defecto)", true)) {
                        int n = Console::readInt("Cantidad de vuelos", 4, 20, 8);
                        FlightCatalog::instance().generateRandom(n, config().seed);
                        Console::ok("Catalogo aleatorio generado.");
                    } else {
                        FlightCatalog::instance().loadDefault();
                        Console::ok("Catalogo por defecto restaurado.");
                    }
                }
                break;
            case 6:
                if (session.require(Resource::PARAMETROS, P_WRITE, "Cambiar algoritmo CPU")) {
                    CpuAlgorithm oldAlg = config().cpuAlgorithm;
                    int oldQuantum = config().quantum;
                    Console::println("0=FCFS, 1=SJF, 2=SRTF, 3=PRIORIDAD, 4=ROUND ROBIN");
                    int a = Console::readInt("Algoritmo", 0, 4, (int)config().cpuAlgorithm);
                    config().cpuAlgorithm = static_cast<CpuAlgorithm>(a);
                    config().quantum = Console::readInt("Quantum (para Round Robin)", 1, 10, config().quantum);
                    Logger::log(LogCategory::SEGURIDAD, "PARAMETROS",
                                session.user.username + " cambio CPU " + toString(oldAlg) + "/" +
                                    std::to_string(oldQuantum) + " -> " + toString(config().cpuAlgorithm) + "/" +
                                    std::to_string(config().quantum),
                                false);
                    Console::ok("Algoritmo activo: " + toString(config().cpuAlgorithm));
                }
                break;
        }
        Console::pause();
    }
}

}  // namespace Modulo1Cpu
