#include "Modulo5FS.h"

#include <iostream>

#include "../common/Console.h"
#include "../common/Logger.h"
#include "FileSystem.h"

namespace Modulo5FS {

namespace {
void viewLog(const Session& s, Resource r, const std::string& filename) {
    if (!s.require(r, P_READ, "Leer " + filename)) return;
    std::string content = FileSystem::instance().read(filename);
    Console::header("ARCHIVO: " + filename);
    Console::println(content.empty() ? "(Archivo vacio o sin registros aun)" : content);
}
}  // namespace

void menu(const Session& session) {
    auto& fs = FileSystem::instance();
    while (true) {
        Console::header("MODULO 5: SISTEMA DE ARCHIVOS (FAT) Y SEGURIDAD");
        Console::println(
            "1. Ver bitacora_vuelos.log\n"
            "2. Ver memoria.log\n"
            "3. Ver es.log\n"
            "4. Ver seguridad.log (solo Administrador)\n"
            "5. Ver sistema.log (solo Administrador)\n"
            "6. Inspeccionar directorio de archivos y estadisticas del disco\n"
            "7. Ver tabla FAT y cadena de bloques de un archivo\n"
            "8. Ver Matriz de Control de Acceso y usuarios\n"
            "9. Formatear disco virtual (solo Administrador)\n"
            "10. Desbloquear cuenta (solo Administrador)\n"
            "0. Volver al menu principal");
        int op = Console::readInt("Seleccione una opcion", 0, 10, 0);
        if (op == 0) break;
        switch (op) {
            case 1: viewLog(session, Resource::BITACORA_VUELOS, "bitacora_vuelos.log"); break;
            case 2: viewLog(session, Resource::LOG_MEMORIA, "memoria.log"); break;
            case 3: viewLog(session, Resource::LOG_ES, "es.log"); break;
            case 4: viewLog(session, Resource::LOG_SEGURIDAD, "seguridad.log"); break;
            case 5: viewLog(session, Resource::SISTEMA_ARCHIVOS, "sistema.log"); break;
            case 6:
                if (session.require(Resource::SISTEMA_ARCHIVOS, P_READ, "Inspeccionar directorio")) {
                    fs.printStats();
                    std::cout << "\n";
                    fs.printDirectory();
                }
                break;
            case 7:
                if (session.require(Resource::SISTEMA_ARCHIVOS, P_READ, "Inspeccionar FAT")) {
                    int n = Console::readInt("Cantidad de bloques FAT a mostrar", 16, 128, 32);
                    fs.printFAT(n);
                    std::string fn = Console::readLine("Archivo para ver cadena de bloques (ENTER para omitir): ");
                    if (!fn.empty()) fs.printChain(fn);
                }
                break;
            case 8:
                Console::header("MATRIZ DE CONTROL DE ACCESO");
                session.ac->printMatrix();
                if (session.require(Resource::SISTEMA_ARCHIVOS, P_READ, "Ver usuarios registrados")) {
                    std::cout << "\nUsuarios registrados:\n";
                    session.ac->printUsers();
                }
                break;
            case 9:
                if (session.require(Resource::SISTEMA_ARCHIVOS, P_WRITE, "Formatear disco virtual")) {
                    if (Console::confirm("Seguro que desea borrar todos los logs y formatear el disco?", false)) {
                        fs.format();
                        Logger::log(LogCategory::SISTEMA, "FS",
                                    "Disco virtual formateado por " + session.user.username, true);
                        Console::ok("Disco virtual formateado.");
                    }
                }
                break;
            case 10:
                if (session.require(Resource::SISTEMA_ARCHIVOS, P_WRITE, "Desbloquear cuenta")) {
                    std::string target = Console::readLine("Usuario a desbloquear: ");
                    if (session.ac->unlock(target))
                        Console::ok("Cuenta " + target + " desbloqueada.");
                    else
                        Console::error("No se pudo desbloquear '" + target + "' (no existe o no estaba bloqueada).");
                }
                break;
        }
        Console::pause();
    }
}

}  // namespace Modulo5FS
