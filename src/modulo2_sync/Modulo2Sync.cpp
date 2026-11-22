#include "Modulo2Sync.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <thread>
#include <vector>

#include "../common/Config.h"
#include "../common/Console.h"
#include "../common/Logger.h"
#include "Aging.h"
#include "CircularBuffer.h"
#include "RunwayManager.h"

namespace Modulo2Sync {

void demoProducerConsumer() {
    Console::header("DEMO PRODUCTOR-CONSUMIDOR (BUFFER CIRCULAR)");
    int cap = Console::readInt("Capacidad del buffer circular", 2, 10, config().bufferSize);
    int items = Console::readInt("Cantidad de peticiones de radar a generar", 4, 20, 8);

    CircularBuffer<std::string> buffer(cap);

    std::thread producer([&] {
        for (int i = 1; i <= items; ++i) {
            std::string req = "REQ-VUELO-" + std::to_string(100 + i);
            if (!buffer.push(req)) break;  // stop(): no seguir produciendo
            Logger::log(LogCategory::SYNC, "PRODUCTOR",
                        "Radar envio " + req + " | Ocupacion buffer: " + std::to_string(buffer.size()) + "/" +
                            std::to_string(buffer.capacity()),
                        true);
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
        }
        buffer.stop();
    });

    std::thread consumer([&] {
        while (auto item = buffer.pop()) {
            Logger::log(LogCategory::SYNC, "CONSUMIDOR",
                        "Torre recibio " + *item + " | Ocupacion restante: " + std::to_string(buffer.size()) + "/" +
                            std::to_string(buffer.capacity()),
                        true);
            std::this_thread::sleep_for(std::chrono::milliseconds(160));
        }
    });

    producer.join();
    consumer.join();
    Console::ok("Producidos: " + std::to_string(buffer.totalProduced()) +
                " | Consumidos: " + std::to_string(buffer.totalConsumed()) + " (sin perdida ni desbordamiento).");
}

void demoAging() {
    Console::header("DEMO PREVENCION DE INANICION (AGING)");
    int basePrio = Console::readInt("Prioridad inicial del vuelo de carga (0=max, 9=min)", 1, 9, 8);
    int interval = Console::readInt("Intervalo de envejecimiento (ticks)", 1, 10, config().agingInterval);
    int totalTicks = Console::readInt("Ticks totales simulados en espera", 5, 40, 20);

    std::cout << "\nEvolucion de la prioridad efectiva (menor numero = mayor prioridad):\n";
    for (int t = 0; t <= totalTicks; ++t) {
        int eff = Aging::agedPriority(basePrio, t, interval);
        std::cout << "  Tick " << (t < 10 ? " " : "") << t << " -> prioridad efectiva = " << eff;
        if (eff == 1 && t > 0) std::cout << " (tope maximo no-emergencia)";
        std::cout << "\n";
    }
    Console::ok("El vuelo de baja prioridad evita quedar bloqueado indefinidamente.");
}

void printCoffmanProof() {
    Console::header("PREVENCION DE DEADLOCKS (CONDICIONES DE COFFMAN)");
    Console::println(
        "Para que ocurra un interbloqueo (Deadlock) deben cumplirse SIMULTANEAMENTE 4 condiciones:\n"
        "  1. Exclusion mutua: Los recursos (pistas/rodajes) no pueden compartirse.\n"
        "     -> SE MANTIENE porque dos aviones no pueden usar la misma pista a la vez.\n"
        "  2. Retencion y espera (Hold and Wait): Un proceso retiene un recurso y espera otro.\n"
        "     -> SE ROMPE PARA EL PAR Pista/Rodaje: RunwayManager::acquireRunwayAndTaxiway()\n"
        "        solicita ambos de forma ATOMICA bajo un unico mutex y condition_variable.\n"
        "        El cupo de espacio aereo se adquiere antes, pero no participa en ningun ciclo.\n"
        "  3. No expropiacion (No Preemption): No se quita un recurso por la fuerza.\n"
        "     -> SE MANTIENE por seguridad aeronautica (no se desaloja un avion en plena pista).\n"
        "  4. Espera circular (Circular Wait): Ciclo cerrado de procesos esperando recursos.\n"
        "     -> SE ROMPE al asignar ambos recursos en orden canonico (Pista -> Rodaje) dentro\n"
        "        de una sola transaccion atomica; es imposible que A espere a B y B espere a A.\n\n"
        "Conclusion: Al asignar Pista+Rodaje atomicamente y en orden canonico se eliminan los\n"
        "ciclos de espera; el grafo de espera del sistema es ACICLICO (sin deadlock).");
}

void demoCoffman() {
    Console::header("PRUEBA CONCURRENTE DE PREVENCION DE DEADLOCK (COFFMAN)");
    int flights = Console::readInt("Cantidad de vuelos en la prueba", 2, 8, 6);
    auto mgr = std::make_shared<RunwayManager>(2, 2, flights);
    std::atomic<int> completed{0};

    std::vector<std::thread> threads;
    threads.reserve(flights);
    for (int i = 0; i < flights; ++i) {
        std::string id = "COFF-" + std::to_string(i + 1);
        bool emergency = (i % 4 == 0);
        threads.emplace_back([mgr, &completed, id, emergency] {
            mgr->enterAirspace(id);
            auto alloc = mgr->acquireRunwayAndTaxiway(id, emergency);
            Logger::log(LogCategory::SYNC, "COFFMAN",
                        id + " tiene Pista #" + std::to_string(alloc.runwayId + 1) + " + Rodaje #" +
                            std::to_string(alloc.taxiwayId + 1),
                        true);
            std::this_thread::sleep_for(std::chrono::milliseconds(80));
            mgr->releaseRunwayAndTaxiway(id, alloc);
            mgr->leaveAirspace(id);
            completed.fetch_add(1, std::memory_order_relaxed);
        });
    }

    for (auto& t : threads) t.join();
    Console::ok("Vuelos completados: " + std::to_string(completed.load()) + "/" + std::to_string(flights) +
                " | concesiones: " + std::to_string(mgr->totalGrants()) + " | sin interbloqueo.");
}

void menu(const Session& session) {
    while (true) {
        Console::header("MODULO 2 (JOSE): CONCURRENCIA Y SINCRONIZACION");
        Console::println(
            "1. Demostracion Productor-Consumidor (Buffer Circular + Semaforos)\n"
            "2. Demostracion de Envejecimiento (Aging - Anti-Inanicion)\n"
            "3. Prevencion de Deadlocks (Coffman): teoria + prueba concurrente\n"
            "4. Configurar pistas, buffer y aging (solo Administrador)\n"
            "0. Volver al menu principal");
        int op = Console::readInt("Seleccione una opcion", 0, 4, 0);
        if (op == 0) break;
        switch (op) {
            case 1:
                if (session.require(Resource::PISTAS, P_EXEC, "Demo Productor-Consumidor")) demoProducerConsumer();
                break;
            case 2:
                if (session.require(Resource::PISTAS, P_READ, "Demo Aging")) demoAging();
                break;
            case 3:
                printCoffmanProof();
                demoCoffman();
                break;
            case 4:
                if (session.require(Resource::PARAMETROS, P_WRITE, "Configurar Modulo 2")) {
                    config().numRunways = Console::readInt("Numero de pistas", 1, 4, config().numRunways);
                    config().numTaxiways = Console::readInt("Numero de calles de rodaje", 1, 4, config().numTaxiways);
                    config().bufferSize = Console::readInt("Tamano buffer circular", 2, 16, config().bufferSize);
                    config().agingEnabled = Console::confirm("Activar Aging?", config().agingEnabled);
                    config().agingInterval = Console::readInt("Intervalo de Aging (ticks)", 1, 15, config().agingInterval);
                    Console::ok("Parametros de sincronizacion actualizados.");
                }
                break;
        }
        Console::pause();
    }
}

}  // namespace Modulo2Sync
