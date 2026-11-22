#include "Logger.h"

#include <atomic>
#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "../modulo5_fs/FileSystem.h"
#include "Console.h"

namespace {
std::atomic<FileSystem*> g_fs{nullptr};
std::atomic<long long> g_startNs{std::chrono::steady_clock::now().time_since_epoch().count()};
std::atomic<bool> g_fullWarned{false};

const char* colorFor(LogCategory c) {
    switch (c) {
        case LogCategory::VUELOS: return Color::GREEN;
        case LogCategory::CPU: return Color::CYAN;
        case LogCategory::SYNC: return Color::YELLOW;
        case LogCategory::MEMORIA: return Color::MAGENTA;
        case LogCategory::ES: return Color::BLUE;
        case LogCategory::SEGURIDAD: return Color::RED;
        case LogCategory::SISTEMA: return Color::WHITE;
    }
    return Color::WHITE;
}
}  // namespace

void Logger::setFileSystem(FileSystem* fs) { g_fs = fs; }

void Logger::resetClock() {
    g_startNs = std::chrono::steady_clock::now().time_since_epoch().count();
    g_fullWarned = false;  // nueva simulación / nuevo formato puede volver a persistir
}

double Logger::elapsedSeconds() {
    long long now = std::chrono::steady_clock::now().time_since_epoch().count();
    using period = std::chrono::steady_clock::period;
    return double(now - g_startNs.load()) * period::num / period::den;
}

std::string Logger::fileFor(LogCategory cat) {
    switch (cat) {
        case LogCategory::VUELOS:
        case LogCategory::CPU:
        case LogCategory::SYNC: return "bitacora_vuelos.log";
        case LogCategory::MEMORIA: return "memoria.log";
        case LogCategory::ES: return "es.log";
        case LogCategory::SEGURIDAD: return "seguridad.log";
        case LogCategory::SISTEMA: return "sistema.log";
    }
    return "sistema.log";
}

void Logger::log(LogCategory cat, const std::string& tag, const std::string& msg, bool echo) {
    std::ostringstream ts;
    ts << "[t=" << std::fixed << std::setprecision(2) << std::setw(6) << elapsedSeconds() << "s]";
    std::string paddedTag = "[" + tag + "]";
    if (paddedTag.size() < 12) paddedTag += std::string(12 - paddedTag.size(), ' ');

    if (echo) {
        std::lock_guard<std::mutex> lk(Console::mutex());
        std::cout << Color::GRAY << ts.str() << Color::RESET << colorFor(cat) << paddedTag << Color::RESET
                  << " " << msg << std::endl;
    }
    FileSystem* fs = g_fs.load();
    if (fs) {
        if (!fs->append(fileFor(cat), ts.str() + paddedTag + " " + msg + "\n")) {
            if (!g_fullWarned.exchange(true)) {
                Console::warn("El disco virtual esta lleno: los eventos ya no se persisten (formatee desde el Modulo 5).");
            }
        }
    }
}
