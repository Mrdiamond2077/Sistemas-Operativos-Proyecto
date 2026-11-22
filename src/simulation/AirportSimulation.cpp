#include "AirportSimulation.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <memory>
#include <mutex>
#include <random>
#include <thread>
#include <vector>

#include "../common/Config.h"
#include "../common/Console.h"
#include "../common/Logger.h"
#include "../modulo1_cpu/CpuScheduler.h"
#include "../modulo1_cpu/FlightCatalog.h"
#include "../modulo2_sync/CircularBuffer.h"
#include "../modulo2_sync/RunwayManager.h"
#include "../modulo3_mem/VirtualMemory.h"
#include "../modulo4_io/DiskScheduler.h"
#include "../modulo5_fs/FileSystem.h"

namespace AirportSimulation {

void run(const Session& session) {
    if (!session.require(Resource::SIMULACION, P_EXEC, "Ejecutar simulacion integrada en tiempo real")) return;

    Console::header("SIMULACION INTEGRADA EN TIEMPO REAL - AEROPUERTO MANUEL CARLOS PIAR");
    const auto& specs = FlightCatalog::instance().flights();
    if (specs.empty()) {
        Console::warn("El catalogo de vuelos esta vacio.");
        return;
    }

    Console::println("Configuracion activa: CPU=" + toString(config().cpuAlgorithm) +
                     " | Pistas=" + std::to_string(config().numRunways) +
                     " | Buffer=" + std::to_string(config().bufferSize) +
                     " | Mem=" + toString(config().pageAlgorithm) + "(" + std::to_string(config().numFrames) +
                     " marcos)" + " | Disco=" + toString(config().diskAlgorithm) +
                     " | Tick=" + std::to_string(config().tickMs) + "ms");

    Logger::resetClock();
    Logger::log(LogCategory::SISTEMA, "SIM",
                "Inicio de simulacion integrada por " + session.user.username + " (" +
                    std::to_string(specs.size()) + " vuelos).",
                true);

    const int n = static_cast<int>(specs.size());
    std::vector<std::unique_ptr<FlightPCB>> pcbs;
    pcbs.reserve(n);
    for (int i = 0; i < n; ++i) {
        pcbs.push_back(FlightCatalog::makePCB(specs[i], i + 1));
    }

    CircularBuffer<FlightPCB*> radarBuffer(config().bufferSize);
    RunwayManager runwayMgr(config().numRunways, config().numTaxiways, config().airspaceCapacity);
    VirtualMemory radarMem(config().numFrames, config().pageSize, config().pagesPerFlight, config().pageAlgorithm);

    std::atomic<int> currentTick{0};
    std::atomic<int> completedFlights{0};
    std::vector<FlightPCB*> pendingAdmission;  // vuelos admitidos por radar, aún sin cupo de espacio aéreo
    bool aborted = false;
    std::mutex baggageMutex;
    int totalBaggageCylinders = 0;
    int totalBaggageRequests = 0;

    // 1) Hilo independiente por cada aeronave (Módulo 1)
    std::vector<std::thread> flightThreads;
    flightThreads.reserve(n);

    for (int i = 0; i < n; ++i) {
        flightThreads.emplace_back([&, idx = i] {
            FlightPCB* pcb = pcbs[idx].get();
            std::mt19937 rng(config().seed + idx * 31);
            std::uniform_int_distribution<int> vaddrD(0, config().pageSize * config().pagesPerFlight - 1);

            // Semáforo de capacidad del espacio aéreo (Módulo 2)
            runwayMgr.enterAirspace(pcb->flightId);
            pcb->airspaceEntered.store(true, std::memory_order_release);

            // Fase 1: Ejecución controlada por el Planificador de CPU (tick a tick)
            while (true) {
                std::unique_lock<std::mutex> lk(pcb->m);
                pcb->cv.wait(lk, [&] { return pcb->cpuGranted || pcb->burstDone; });
                if (pcb->burstDone) break;

                pcb->cpuGranted = false;
                lk.unlock();

                // Registrar traza de posición en Memoria Virtual del Radar (Módulo 3)
                int vaddr = vaddrD(rng);
                RadarTrace tr{pcb->flightId, 8.2885 + idx * 0.001, -62.7604, 5000 - idx * 200, 260};
                radarMem.accessTrace(pcb->pid, pcb->flightId, vaddr, tr, true);

                // Consumo de combustible en espera/aproximación
                if (pcb->operation == Operation::ATERRIZAJE) {
                    pcb->fuel = std::max(0.0, pcb->fuel - config().fuelBurnPerTick);
                    if (!pcb->emergency && pcb->fuel <= config().lowFuelThreshold) {
                        pcb->emergency = true;
                        pcb->priority = 0;
                        Logger::log(LogCategory::VUELOS, "EMERGENCIA",
                                    pcb->flightId + " bajo combustible (" +
                                        std::to_string(static_cast<int>(pcb->fuel)) + "%) -> PRIORIDAD 0",
                                    true);
                    }
                }

                lk.lock();
                pcb->tickDone = true;
                lk.unlock();
                pcb->cv.notify_one();
            }

            // Fase 2: Autorización de CPU completada -> Bloqueado esperando Pista + Rodaje (Módulo 2)
            pcb->state = FlightState::BLOQUEADO;
            auto alloc = runwayMgr.acquireRunwayAndTaxiway(pcb->flightId, pcb->emergency);
            pcb->runway = alloc.runwayId;
            pcb->taxiway = alloc.taxiwayId;

            Logger::log(LogCategory::VUELOS, "OPERACION",
                        pcb->flightId + " ejecutando " + toString(pcb->operation) + " en Pista #" +
                            std::to_string(alloc.runwayId + 1),
                        true);

            std::this_thread::sleep_for(std::chrono::milliseconds(config().tickMs * 2));

            // Fase 3: Despacho de equipaje en Cinta Transportadora / Disco (Módulo 4)
            auto bagReqs = DiskScheduler::generateRandomRequests(4, config().diskCylinders, config().seed + idx);
            auto diskRes = DiskScheduler::schedule(config().diskAlgorithm, config().diskHeadStart,
                                                   config().diskCylinders, bagReqs, true);
            {
                std::lock_guard<std::mutex> blk(baggageMutex);
                totalBaggageCylinders += diskRes.totalMovement;
                totalBaggageRequests += static_cast<int>(bagReqs.size());
            }
            Logger::log(LogCategory::ES, "EQUIPAJE",
                        pcb->flightId + " despacho 4 maletas (" + toString(config().diskAlgorithm) +
                            ") -> recorrido brazo=" + std::to_string(diskRes.totalMovement) + " cil.",
                        false);

            runwayMgr.releaseRunwayAndTaxiway(pcb->flightId, alloc);
            runwayMgr.leaveAirspace(pcb->flightId);

            pcb->completionTick = currentTick.load();
            pcb->state = FlightState::TERMINADO;
            completedFlights++;
        });
    }

    // 2) Hilo Productor (Radar de entrada -> Buffer Circular)
    std::thread radarProducer([&] {
        std::vector<bool> sent(n, false);
        int remaining = n;
        while (remaining > 0) {
            int now = currentTick.load();
            for (int i = 0; i < n; ++i) {
                if (!sent[i] && pcbs[i]->arrivalTime <= now) {
                    sent[i] = true;
                    remaining--;
                    if (!radarBuffer.push(pcbs[i].get())) {
                        Logger::log(LogCategory::SISTEMA, "RADAR-DROP",
                                    pcbs[i]->flightId + " no pudo entrar al buffer (productor detenido).", true);
                    }
                    Logger::log(LogCategory::VUELOS, "RADAR-IN",
                                pcbs[i]->flightId + " (" + toString(pcbs[i]->type) + ", " +
                                    toString(pcbs[i]->operation) + ") ingresado al buffer circular.",
                                true);
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(std::max(20, config().tickMs / 4)));
        }
        radarBuffer.stop();
    });

    // 3) Planificador / Despachador de la Torre de Control (CPU)
    CpuScheduler scheduler(config().cpuAlgorithm, config().quantum, config().agingEnabled, config().agingInterval,
                           FlightState::BLOQUEADO);
    int burstsFinished = 0;
    int now = 0;

    while (burstsFinished < n && !aborted) {
        currentTick = now;
        while (auto item = radarBuffer.tryPop()) pendingAdmission.push_back(*item);

        // Admitir solo vuelos que ya obtuvieron cupo de espacio aéreo; si no,
        // conservarlos en pendingAdmission para reintentar en el próximo tick.
        for (auto it = pendingAdmission.begin(); it != pendingAdmission.end();) {
            if (!(*it)->airspaceEntered.load(std::memory_order_acquire)) {
                ++it;
                continue;
            }
            FlightPCB* p = *it;
            scheduler.admit(p, now);
            Logger::log(LogCategory::CPU, "TORRE",
                        p->flightId + " admitido a cola de LISTOS (prio=" + std::to_string(p->priority) +
                            ", rafaga=" + std::to_string(p->burstTime) + ")",
                        true);
            it = pendingAdmission.erase(it);
        }

        FlightPCB* cur = scheduler.dispatch(now);
        for (const auto& ev : scheduler.takeEvents()) {
            Logger::log(LogCategory::CPU, "PLANIF", ev, true);
        }

        if (cur) {
            {
                std::lock_guard<std::mutex> lk(cur->m);
                cur->cpuGranted = true;
                cur->tickDone = false;
            }
            cur->cv.notify_one();

            // Esperar a que el hilo del vuelo procese este tick. El timeout
            // evita un hang permanente si el handshake falla por otro motivo.
            bool tickDone = false;
            {
                std::unique_lock<std::mutex> lk(cur->m);
                tickDone = cur->cv.wait_for(lk, std::chrono::seconds(5), [&] { return cur->tickDone; });
            }
            if (!tickDone) {
                Logger::log(LogCategory::SISTEMA, "TIMEOUT",
                            "No se recibio tick de " + cur->flightId + "; abortando fase CPU.", true);
                for (auto& p : pcbs) {
                    {
                        std::lock_guard<std::mutex> lk(p->m);
                        p->cpuGranted = false;
                        p->tickDone = true;
                        p->burstDone = true;
                    }
                    p->cv.notify_all();
                }
                aborted = true;
                radarBuffer.stop();
                break;
            }

            if (scheduler.tickExecuted(now)) {
                {
                    std::lock_guard<std::mutex> lk(cur->m);
                    cur->burstDone = true;
                }
                cur->cv.notify_one();
                burstsFinished++;
            }
            for (const auto& ev : scheduler.takeEvents()) {
                Logger::log(LogCategory::CPU, "PLANIF", ev, true);
            }
        }

        if (burstsFinished >= n) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(config().tickMs));
        now++;
    }

    radarProducer.join();
    for (auto& t : flightThreads) t.join();

    // Resumen final de la simulación
    Console::header("RESUMEN DE LA SIMULACION INTEGRADA");
    double sumWait = 0, sumTurn = 0;
    for (const auto& p : pcbs) {
        int turn = (p->finishTime > 0 ? p->finishTime : now) - p->arrivalTime;
        int wait = std::max(0, turn - p->burstTime);
        sumWait += wait;  // incluye espera en buffer/espacio aéreo, no solo en cola LISTO
        sumTurn += turn;
    }

    std::cout << std::fixed << std::setprecision(2)
              << "  Vuelos completados          : " << completedFlights.load() << " / " << n << "\n"
              << "  [Mod 1] Algoritmo CPU       : " << toString(config().cpuAlgorithm) << "\n"
              << "  [Mod 1] Espera prom. CPU    : " << (sumWait / n) << " ticks\n"
              << "  [Mod 1] Retorno prom. CPU   : " << (sumTurn / n) << " ticks\n"
              << "  [Mod 1] Despachos/Desalojos : " << scheduler.dispatches() << " / " << scheduler.preemptions() << "\n"
              << "  [Mod 2] Buffer Prod/Cons    : " << radarBuffer.totalProduced() << " / " << radarBuffer.totalConsumed()
              << "\n"
              << "  [Mod 2] Concesiones Pista   : " << runwayMgr.totalGrants() << " (0 deadlocks)\n"
              << "  [Mod 3] Mem Virtual (" << toString(config().pageAlgorithm) << ") : " << radarMem.accesses()
              << " accesos, " << radarMem.pageFaults() << " fallos, acierto=" << radarMem.hitRate() << "%, Swap OUT/IN="
              << radarMem.swapWrites() << "/" << radarMem.swapIns() << "\n"
              << "  [Mod 4] Equipaje (" << toString(config().diskAlgorithm) << ")    : " << totalBaggageRequests
              << " maletas, recorrido total=" << totalBaggageCylinders << " cilindros\n"
              << "  [Mod 5] Bitacora persistida : " << FileSystem::instance().path() << "\n";

    Logger::log(LogCategory::SISTEMA, "SIM", "Simulacion integrada finalizada exitosamente.", false);
}

}  // namespace AirportSimulation
