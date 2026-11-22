#include "Modulo4IO.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <vector>

#include "../common/Config.h"
#include "../common/Console.h"
#include "../common/Logger.h"
#include "../modulo5_fs/FileSystem.h"
#include "DiskScheduler.h"

namespace Modulo4IO {

void compareDiskAlgorithms() {
    Console::header("COMPARACION DE ALGORITMOS DE CINTAS DE EQUIPAJE (DISCO)");
    int head = Console::readInt("Posicion inicial del brazo mecanico", 0, config().diskCylinders - 1,
                                config().diskHeadStart);
    int n = Console::readInt("Cantidad de solicitudes de equipaje", 4, 30, 10);
    bool dirUp = Console::confirm("Direccion inicial ascendente (hacia cilindro mayor)?", true);

    auto reqs = DiskScheduler::generateRandomRequests(n, config().diskCylinders, config().seed);
    {
        std::lock_guard<std::mutex> lk(Console::mutex());
        std::cout << Color::GRAY << "Solicitudes generadas (" << config().diskCylinders << " cilindros): ";
        for (size_t i = 0; i < reqs.size(); ++i) {
            std::cout << reqs[i].cylinder << (i + 1 < reqs.size() ? ", " : "");
        }
        std::cout << Color::RESET << "\n\n";
    }

    const DiskAlgorithm algs[] = {DiskAlgorithm::FCFS, DiskAlgorithm::SSTF, DiskAlgorithm::SCAN, DiskAlgorithm::CLOOK};
    std::vector<DiskPlanResult> results;
    for (auto a : algs) {
        auto r = DiskScheduler::schedule(a, head, config().diskCylinders, reqs, dirUp);
        DiskScheduler::printResult(r);
        results.push_back(r);
    }

    // Tabla resumen
    {
        std::lock_guard<std::mutex> lk(Console::mutex());
        std::cout << "\n" << Color::BOLD << std::left << std::setw(14) << "Algoritmo" << std::setw(20)
                  << "Recorrido Total" << "Seek Promedio" << Color::RESET << "\n";
        std::cout << std::string(48, '-') << "\n";
        for (const auto& r : results) {
            std::cout << std::left << std::setw(14) << toString(r.alg) << std::setw(20) << r.totalMovement
                      << std::fixed << std::setprecision(2) << r.averageSeek << "\n";
        }
    }

    Logger::log(LogCategory::ES, "DISCO-COMP",
                "Comparacion FCFS/SSTF/SCAN/C-LOOK con " + std::to_string(n) + " solicitudes desde cilindro " +
                    std::to_string(head) + ".",
                false);
}

void menu(const Session& session) {
    while (true) {
        Console::header("MODULO 4 (MONTOYA): E/S Y CINTAS DE EQUIPAJE (DISCO)");
        Console::println(
            "1. Comparar algoritmos de planificacion (FCFS, SSTF, SCAN, C-LOOK)\n"
            "2. Consultar es.log (Tecnico / Administrador)\n"
            "3. Configurar algoritmo activo, cilindros y cabeza inicial (Administrador)\n"
            "0. Volver al menu principal");
        int op = Console::readInt("Seleccione una opcion", 0, 3, 0);
        if (op == 0) break;
        switch (op) {
            case 1:
                if (session.require(Resource::SIM_DISCO, P_EXEC, "Comparar planificacion de disco"))
                    compareDiskAlgorithms();
                break;
            case 2:
                if (session.require(Resource::LOG_ES, P_READ, "Leer es.log")) {
                    std::string content = FileSystem::instance().read("es.log");
                    Console::header("CONTENIDO DE es.log");
                    Console::println(content.empty() ? "(Sin registros aun)" : content);
                }
                break;
            case 3:
                if (session.require(Resource::PARAMETROS, P_WRITE, "Configurar Modulo 4")) {
                    Console::println("0=FCFS, 1=SSTF, 2=SCAN, 3=C-LOOK");
                    int a = Console::readInt("Algoritmo", 0, 3, (int)config().diskAlgorithm);
                    config().diskAlgorithm = static_cast<DiskAlgorithm>(a);
                    config().diskCylinders = Console::readInt("Total de cilindros", 50, 500, config().diskCylinders);
                    config().diskHeadStart = std::clamp(config().diskHeadStart, 0, config().diskCylinders - 1);
                    config().diskHeadStart =
                        Console::readInt("Posicion inicial cabeza", 0, config().diskCylinders - 1, config().diskHeadStart);
                    config().diskHeadStart = std::clamp(config().diskHeadStart, 0, config().diskCylinders - 1);
                    Console::ok("Parametros de E/S actualizados.");
                }
                break;
        }
        Console::pause();
    }
}

}  // namespace Modulo4IO
