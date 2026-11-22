#include "Modulo3Mem.h"

#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

#include "../common/Config.h"
#include "../common/Console.h"
#include "../common/Logger.h"
#include "../modulo5_fs/FileSystem.h"
#include "VirtualMemory.h"

namespace Modulo3Mem {

namespace {
std::vector<std::pair<int, int>> generateWorkload(int count, int numFlights, int maxAddr, unsigned seed) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> pidD(1, numFlights);
    std::uniform_int_distribution<int> addrD(0, maxAddr - 1);
    std::vector<std::pair<int, int>> seq;
    seq.reserve(count);
    for (int i = 0; i < count; ++i) {
        seq.emplace_back(pidD(rng), addrD(rng));
    }
    return seq;
}
}  // namespace

void compareReplacementAlgorithms() {
    Console::header("COMPARACION DE ALGORITMOS DE REEMPLAZO DE PAGINAS");
    int frames = Console::readInt("Cantidad de marcos de memoria fisica", 2, 16, config().numFrames);
    int refs = Console::readInt("Cantidad de trazas de radar a simular", 10, 100, 30);
    int maxAddr = config().pageSize * config().pagesPerFlight;
    auto workload = generateWorkload(refs, 4, maxAddr, config().seed);

    const PageAlgorithm algs[] = {PageAlgorithm::FIFO, PageAlgorithm::LRU, PageAlgorithm::CLOCK};
    {
        std::lock_guard<std::mutex> lk(Console::mutex());
        std::cout << Color::BOLD << std::left << std::setw(14) << "Algoritmo" << std::setw(12) << "Accesos"
                  << std::setw(12) << "Fallos" << std::setw(14) << "Tasa Acierto"
                  << "Swap OUT/IN" << Color::RESET << "\n";
        std::cout << std::string(64, '-') << "\n";
    }

    for (auto a : algs) {
        VirtualMemory vm(frames, config().pageSize, config().pagesPerFlight, a);
        for (int i = 0; i < (int)workload.size(); ++i) {
            int pid = workload[i].first;
            int addr = workload[i].second;
            RadarTrace tr{"V0-" + std::to_string(300 + pid), 8.28, -62.76, 10000 + i * 100, 280};
            vm.accessTrace(pid, tr.flightId, addr, tr, true);
        }
        std::lock_guard<std::mutex> lk(Console::mutex());
        std::cout << std::left << std::setw(14) << toString(a) << std::setw(12) << vm.accesses() << std::setw(12)
                  << vm.pageFaults() << std::fixed << std::setprecision(1) << std::setw(13) << vm.hitRate() << "% "
                  << vm.swapWrites() << "/" << vm.swapIns() << "\n";
    }
    Logger::log(LogCategory::MEMORIA, "MEM-COMP",
                "Comparacion FIFO/LRU/Reloj con " + std::to_string(frames) + " marcos y " + std::to_string(refs) +
                    " referencias.",
                false);
}

void interactiveTraceDemo() {
    Console::header("SIMULADOR PASO A PASO DE TRADUCCION DE DIRECCIONES");
    VirtualMemory vm(config().numFrames, config().pageSize, config().pagesPerFlight, config().pageAlgorithm);
    std::cout << "Configuracion: " << config().numFrames << " marcos, pagina=" << config().pageSize
              << " B, algoritmo=" << toString(config().pageAlgorithm) << "\n";

    while (true) {
        int pid = Console::readInt("PID del vuelo (0 para salir)", 0, 10, 1);
        if (pid == 0) break;
        int maxV = config().pageSize * config().pagesPerFlight - 1;
        int vaddr = Console::readInt("Direccion virtual (0.." + std::to_string(maxV) + ")", 0, maxV, 0);
        RadarTrace tr{"V0-" + std::to_string(300 + pid), 8.29, -62.76, 12000, 310};
        auto r = vm.accessTrace(pid, tr.flightId, vaddr, tr, true);

        std::cout << Color::CYAN << "Traduccion: DV=" << r.virtualAddress << " -> Pag=" << r.virtualPage
                  << ", Offset=" << r.offset << " => Marco=" << r.frame << ", DF=" << r.physicalAddress
                  << (r.pageFault ? " [FALLO DE PAGINA]" : " [ACIERTO]") << Color::RESET << "\n";
        if (!r.evictedInfo.empty()) std::cout << Color::YELLOW << "Victima desalojada: " << r.evictedInfo << Color::RESET << "\n";
        vm.printFrames();
        vm.printPageTable(pid);
    }
    vm.printSwap();
    vm.printStats();
}

void menu(const Session& session) {
    while (true) {
        Console::header("MODULO 3 (DIEGO): MEMORIA VIRTUAL DEL RADAR DE TRAFICO");
        Console::println(
            "1. Comparar algoritmos de reemplazo (FIFO vs LRU vs Reloj)\n"
            "2. Simulador paso a paso (traduccion virtual -> fisica + Swap)\n"
            "3. Consultar memoria.log (Controlador / Tecnico / Administrador)\n"
            "4. Cambiar algoritmo de reemplazo y marcos (Administrador)\n"
            "0. Volver al menu principal");
        int op = Console::readInt("Seleccione una opcion", 0, 4, 0);
        if (op == 0) break;
        switch (op) {
            case 1:
                if (session.require(Resource::SIM_MEMORIA, P_EXEC, "Comparar reemplazo de paginas"))
                    compareReplacementAlgorithms();
                break;
            case 2:
                if (session.require(Resource::SIM_MEMORIA, P_EXEC, "Simulador de traduccion de direcciones"))
                    interactiveTraceDemo();
                break;
            case 3: {
                // Evitar require() sobre RADAR para el técnico: generaría un DENEGADO falso.
                bool allowed = session.can(Resource::RADAR, P_READ)
                                   ? session.require(Resource::RADAR, P_READ, "Leer trazas de radar/memoria")
                                   : session.require(Resource::LOG_MEMORIA, P_READ, "Leer memoria.log");
                if (allowed) {
                    std::string content = FileSystem::instance().read("memoria.log");
                    Console::header("CONTENIDO DE memoria.log");
                    Console::println(content.empty() ? "(Sin registros aun)" : content);
                }
                break;
            }
            case 4:
                if (session.require(Resource::PARAMETROS, P_WRITE, "Configurar Memoria Virtual")) {
                    Console::println("0=FIFO, 1=LRU, 2=RELOJ");
                    int a = Console::readInt("Algoritmo", 0, 2, (int)config().pageAlgorithm);
                    config().pageAlgorithm = static_cast<PageAlgorithm>(a);
                    config().numFrames = Console::readInt("Numero de marcos fisicos", 2, 32, config().numFrames);
                    config().echoMemory = Console::confirm("Mostrar fallos de pagina en vivo?", config().echoMemory);
                    Console::ok("Memoria virtual configurada.");
                }
                break;
        }
        Console::pause();
    }
}

}  // namespace Modulo3Mem
