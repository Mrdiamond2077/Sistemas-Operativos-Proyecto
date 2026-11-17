#include "Modulo2Sync.h"

#include <chrono>
#include <iostream>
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
            buffer.push(req);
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
        "     -> SE ROMPE en RunwayManager::acquireRunwayAndTaxiway(): el avion solicita\n"
        "        Pista + Calle de Rodaje de forma ATOMICA bajo un unico mutex y condition_variable.\n"
        "        Si falta cualquiera de los dos, no retiene ninguno y libera el mutex al esperar.\n"
        "  3. No expropiacion (No Preemption): No se quita un recurso por la fuerza.\n"
        "     -> SE MANTIENE por seguridad aeronautica (no se desaloja un avion en plena pista).\n"
        "  4. Espera circular (Circular Wait): Ciclo cerrado de procesos esperando recursos.\n"
        "     -> SE ROMPE al asignar ambos recursos en orden canonico (Pista -> Rodaje) dentro\n"
        "        de una sola transaccion atomica; es imposible que A espere a B y B espere a A.\n\n"
        "Conclusion: Al romper las condiciones 2 y 4, el sistema es formalmente LIBRE DE DEADLOCKS.");
}

void menu(const Session& session) {
    while (true) {
        Console::header("MODULO 2 (JOSE): CONCURRENCIA Y SINCRONIZACION");
        Console::println(
            "1. Demostracion Productor-Consumidor (Buffer Circular + Semaforos)\n"
            "2. Demostracion de Envejecimiento (Aging - Anti-Inanicion)\n"
            "3. Demostracion teorica: Prevencion de Deadlocks (Coffman)\n"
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
