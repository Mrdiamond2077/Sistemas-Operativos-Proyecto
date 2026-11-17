#pragma once
// =============================================================================
//  Console.h  -  Utilidades de consola compartidas por todos los módulos.
//  Toda la salida concurrente pasa por un único mutex para que las líneas de
//  distintos hilos no se mezclen (la consola también es un recurso crítico).
// =============================================================================
#include <mutex>
#include <string>

namespace Color {
constexpr const char* RESET   = "\033[0m";
constexpr const char* BOLD    = "\033[1m";
constexpr const char* RED     = "\033[31m";
constexpr const char* GREEN   = "\033[32m";
constexpr const char* YELLOW  = "\033[33m";
constexpr const char* BLUE    = "\033[34m";
constexpr const char* MAGENTA = "\033[35m";
constexpr const char* CYAN    = "\033[36m";
constexpr const char* WHITE   = "\033[37m";
constexpr const char* GRAY    = "\033[90m";
}

class Console {
public:
    static void init();
    static std::mutex& mutex();

    static void println(const std::string& text);
    static void colored(const char* color, const std::string& text);
    static void header(const std::string& title);
    static void ok(const std::string& text);
    static void warn(const std::string& text);
    static void error(const std::string& text);

    static std::string readLine(const std::string& prompt);
    static int readInt(const std::string& prompt, int minValue, int maxValue, int defaultValue);
    static bool confirm(const std::string& prompt, bool defaultValue);
    static void pause();
};
