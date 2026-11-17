#pragma once
// =============================================================================
//  Logger.h  -  Punto único de registro de eventos.
//  Cada evento se muestra en consola (opcional) y se PERSISTE en el sistema de
//  archivos simulado (Módulo 5) en el archivo que corresponda a su categoría.
// =============================================================================
#include <string>

class FileSystem;

enum class LogCategory { VUELOS, CPU, SYNC, MEMORIA, ES, SEGURIDAD, SISTEMA };

class Logger {
public:
    static void setFileSystem(FileSystem* fs);
    static void resetClock();
    static double elapsedSeconds();
    static std::string fileFor(LogCategory cat);
    static void log(LogCategory cat, const std::string& tag, const std::string& msg, bool echo = true);
};
