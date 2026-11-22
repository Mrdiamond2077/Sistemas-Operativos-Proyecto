// =============================================================================
//  Sistema Automatizado para Control de las Operaciones del Aeropuerto
//  Internacional Manuel Carlos Piar (Puerto Ordaz)
//
//  División por módulos:
//   - Módulo 1 (Aracelis): Control de Vuelos (PCB) y Planificación de CPU
//   - Módulo 2 (José)    : Concurrencia, Sincronización, Aging y Deadlocks
//   - Módulo 3 (Diego)   : Subsistema de Memoria Virtual del Radar (Swap)
//   - Módulo 4 (Montoya) : E/S y Planificación de Cintas de Equipaje (Disco)
//   - Módulo 5 (Común)   : Sistema de Archivos FAT + Matriz de Control de Acceso
// =============================================================================
#include <exception>
#include <iostream>
#include <optional>
#include <string>

#include "common/Config.h"
#include "common/Console.h"
#include "common/Logger.h"
#include "modulo1_cpu/Modulo1Cpu.h"
#include "modulo2_sync/Modulo2Sync.h"
#include "modulo3_mem/Modulo3Mem.h"
#include "modulo4_io/Modulo4IO.h"
#include "modulo5_fs/AccessControl.h"
#include "modulo5_fs/FileSystem.h"
#include "modulo5_fs/Modulo5FS.h"
#include "simulation/AirportSimulation.h"

namespace {
std::optional<Session> authenticate(AccessControl& ac) {
    Console::header("INICIO DE SESION - TORRE DE CONTROL MANUEL CARLOS PIAR");
    Console::println("Credenciales de demostracion: consulte INFORME_PROYECTO.md, seccion 5.");

    while (true) {
        std::string user = Console::readLine("Usuario (o 'salir'): ");
        if (user == "salir" || user == "exit") return std::nullopt;
        std::string pass = Console::readLine("Contrasena: ");
        if (auto u = ac.login(user, pass)) {
            Console::ok("Bienvenido, " + u->fullName + " [" + toString(u->role) + "]");
            return Session{*u, &ac};
        }
    }
}
}  // namespace

int runApp() {
    Console::init();

    auto& fs = FileSystem::instance();
    if (!fs.mount("aeropuerto_mcp.bin")) {
        Console::error("No se pudo montar el disco virtual 'aeropuerto_mcp.bin'.");
        return 1;
    }
    Logger::setFileSystem(&fs);

    AccessControl ac;
    ac.loadState();
    auto session = authenticate(ac);
    if (!session) return 0;

    while (true) {
        Console::header("SISTEMA DE CONTROL - AEROPUERTO MANUEL CARLOS PIAR");
        std::cout << Color::GRAY << "Sesion activa: " << session->user.username << " ("
                  << toString(session->user.role) << ")" << Color::RESET << "\n\n";
        Console::println(
            "1. Ejecutar Simulacion Integrada en Tiempo Real (Todos los Modulos)\n"
            "2. Modulo 1 (Aracelis): Control de Vuelos y Planificacion de CPU\n"
            "3. Modulo 2 (Jose)    : Concurrencia, Sincronizacion y Deadlocks\n"
            "4. Modulo 3 (Diego)   : Memoria Virtual del Radar de Trafico\n"
            "5. Modulo 4 (Montoya) : E/S y Planificacion de Cintas de Equipaje\n"
            "6. Modulo 5 (Comun)   : Bitacora (Sistema de Archivos FAT) y Seguridad\n"
            "7. Cambiar de usuario (Cerrar sesion)\n"
            "0. Salir");

        int op = Console::readInt("Seleccione una opcion", 0, 7, 1);
        if (op == 0) break;

        switch (op) {
            case 1:
                AirportSimulation::run(*session);
                Console::pause();
                break;
            case 2: Modulo1Cpu::menu(*session); break;
            case 3: Modulo2Sync::menu(*session); break;
            case 4: Modulo3Mem::menu(*session); break;
            case 5: Modulo4IO::menu(*session); break;
            case 6: Modulo5FS::menu(*session); break;
            case 7:
                Logger::log(LogCategory::SEGURIDAD, "LOGOUT", "Cierre de sesion: " + session->user.username, false);
                session = authenticate(ac);
                if (!session) return 0;
                break;
        }
    }

    Console::ok("Sistema apagado de forma segura.");
    return 0;
}

int main() {
    try {
        return runApp();
    } catch (const std::exception& e) {
        Console::ok(std::string("Salida controlada: ") + e.what());
        return 0;
    }
}
