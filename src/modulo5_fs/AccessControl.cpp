#include "AccessControl.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "../common/Console.h"
#include "../common/Logger.h"
#include "FileSystem.h"

namespace {
// Comparación de hashes en tiempo constante (evita timing attacks).
bool constantTimeEqual(uint64_t a, uint64_t b) {
    uint64_t diff = 0;
    for (int i = 0; i < 8; ++i) {
        uint64_t shift = static_cast<uint64_t>(i) * 8;
        diff |= ((a >> shift) & 0xFFULL) ^ ((b >> shift) & 0xFFULL);
    }
    return diff == 0;
}

void persistAccountState(const User& u) {
    std::ostringstream line;
    line << "[ESTADO-CUENTA] user=" << u.username << " locked=" << (u.locked ? 1 : 0)
         << " attempts=" << u.failedAttempts << "\n";
    FileSystem::instance().append("seguridad.log", line.str());
}
}  // namespace

std::string toString(Role r) {
    switch (r) {
        case Role::ADMINISTRADOR: return "Administrador/Director";
        case Role::CONTROLADOR: return "Controlador Aereo";
        case Role::TECNICO: return "Tecnico Mantenimiento";
    }
    return "?";
}

std::string toString(Resource r) {
    switch (r) {
        case Resource::SIMULACION: return "Simulacion integrada";
        case Resource::PLANIFICADOR_CPU: return "Planificador CPU";
        case Resource::PRIORIDADES: return "Prioridades de vuelo";
        case Resource::PISTAS: return "Pistas (sincronizacion)";
        case Resource::RADAR: return "Radar (lectura)";
        case Resource::SIM_MEMORIA: return "Simulador reemplazo pag.";
        case Resource::SIM_DISCO: return "Simulador disco (E/S)";
        case Resource::BITACORA_VUELOS: return "bitacora_vuelos.log";
        case Resource::LOG_MEMORIA: return "memoria.log";
        case Resource::LOG_ES: return "es.log";
        case Resource::LOG_SEGURIDAD: return "seguridad.log";
        case Resource::SISTEMA_ARCHIVOS: return "Sistema de archivos/FAT";
        case Resource::PARAMETROS: return "Parametros del sistema";
        case Resource::COUNT: break;
    }
    return "?";
}

std::string permString(uint8_t p) {
    std::string s;
    s += (p & P_READ) ? 'R' : '-';
    s += (p & P_WRITE) ? 'W' : '-';
    s += (p & P_EXEC) ? 'X' : '-';
    return s;
}

// FNV-1a de 64 bits con "sal" = nombre de usuario. Nunca se guarda la clave en claro.
uint64_t AccessControl::hashPassword(const std::string& user, const std::string& password) {
    uint64_t h = 14695981039346656037ULL;  // FNV-1a 64 offset basis (0xCBF29CE484222325)
    std::string data = "MCP-AEROPUERTO:" + user + ":" + password;
    for (unsigned char c : data) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

AccessControl::AccessControl() {
    users_ = {
        {"director", "Director de Operaciones", hashPassword("director", "admin123"), Role::ADMINISTRADOR},
        {"controlador", "Controlador Aereo de Turno", hashPassword("controlador", "torre123"), Role::CONTROLADOR},
        {"tecnico", "Tecnico de Mantenimiento", hashPassword("tecnico", "mant123"), Role::TECNICO},
    };

    auto set = [&](Role r, Resource res, uint8_t p) { matrix_[(int)r][(int)res] = p; };

    // Administrador / Director: acceso total
    for (int i = 0; i < (int)Resource::COUNT; ++i) matrix_[(int)Role::ADMINISTRADOR][i] = P_ALL;

    // Controlador Aéreo: lectura de radar, autorización de pistas y cambio de prioridades
    set(Role::CONTROLADOR, Resource::SIMULACION, P_READ | P_EXEC);   // autoriza pistas en tiempo real
    set(Role::CONTROLADOR, Resource::PISTAS, P_READ | P_EXEC);
    set(Role::CONTROLADOR, Resource::PRIORIDADES, P_READ | P_WRITE);
    set(Role::CONTROLADOR, Resource::PLANIFICADOR_CPU, P_READ);      // ve la cola, no ejecuta algoritmos
    set(Role::CONTROLADOR, Resource::RADAR, P_READ);
    set(Role::CONTROLADOR, Resource::BITACORA_VUELOS, P_READ);
    set(Role::CONTROLADOR, Resource::PARAMETROS, P_READ);

    // Técnico de Mantenimiento: exclusivo logs de memoria, E/S y simulador de reemplazo de páginas
    set(Role::TECNICO, Resource::SIM_MEMORIA, P_READ | P_EXEC);
    set(Role::TECNICO, Resource::LOG_MEMORIA, P_READ);
    set(Role::TECNICO, Resource::LOG_ES, P_READ);
}

std::optional<User> AccessControl::login(const std::string& username, const std::string& password) {
    for (auto& u : users_) {
        if (u.username != username) continue;
        if (u.locked) {
            Console::error("Cuenta BLOQUEADA por intentos fallidos. Contacte al Director de Operaciones.");
            Logger::log(LogCategory::SEGURIDAD, "LOGIN", "Intento de acceso a cuenta bloqueada: " + username, false);
            return std::nullopt;
        }
        if (constantTimeEqual(u.passwordHash, hashPassword(username, password))) {
            u.failedAttempts = 0;
            persistAccountState(u);
            Logger::log(LogCategory::SEGURIDAD, "LOGIN",
                        "Inicio de sesion exitoso: " + username + " (" + toString(u.role) + ")", false);
            return u;
        }
        u.failedAttempts++;
        Logger::log(LogCategory::SEGURIDAD, "LOGIN",
                    "Clave incorrecta para " + username + " (intento " + std::to_string(u.failedAttempts) + "/3)",
                    false);
        if (u.failedAttempts >= 3) {
            u.locked = true;
            Logger::log(LogCategory::SEGURIDAD, "LOGIN", "Cuenta bloqueada: " + username, false);
            Console::error("Demasiados intentos. La cuenta '" + username + "' ha sido bloqueada.");
        } else {
            Console::error("Credenciales invalidas (intento " + std::to_string(u.failedAttempts) + " de 3).");
        }
        persistAccountState(u);
        return std::nullopt;
    }
    Logger::log(LogCategory::SEGURIDAD, "LOGIN", "Usuario inexistente: " + username, false);
    Console::error("Credenciales invalidas.");
    return std::nullopt;
}

void AccessControl::loadState() {
    std::istringstream in(FileSystem::instance().read("seguridad.log"));
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("[ESTADO-CUENTA] ", 0) != 0) continue;
        std::istringstream fields(line);
        std::string token, user, lockedValue, attemptsValue;
        fields >> token;  // marcador
        while (fields >> token) {
            std::size_t eq = token.find('=');
            if (eq == std::string::npos) continue;
            std::string key = token.substr(0, eq);
            std::string value = token.substr(eq + 1);
            if (key == "user") user = value;
            else if (key == "locked") lockedValue = value;
            else if (key == "attempts") attemptsValue = value;
        }
        for (auto& u : users_) {
            if (u.username != user) continue;
            u.locked = (lockedValue == "1");
            if (!attemptsValue.empty()) {
                try {
                    u.failedAttempts = std::clamp(std::stoi(attemptsValue), 0, 3);
                } catch (...) {
                    u.failedAttempts = 0;
                }
            }
        }
    }
}

bool AccessControl::unlock(const std::string& username) {
    for (auto& u : users_) {
        if (u.username != username) continue;
        if (!u.locked) return false;
        u.locked = false;
        u.failedAttempts = 0;
        persistAccountState(u);
        Logger::log(LogCategory::SEGURIDAD, "CUENTA", "Cuenta desbloqueada: " + username, false);
        return true;
    }
    return false;
}

uint8_t AccessControl::rights(Role role, Resource res) const {
    if ((int)role < 0 || (int)role >= 3 || res >= Resource::COUNT) return P_NONE;
    return matrix_[(int)role][(int)res];
}

bool AccessControl::check(Role role, Resource res, uint8_t perm) const {
    if ((int)role < 0 || (int)role >= 3 || res >= Resource::COUNT) return false;
    return (matrix_[(int)role][(int)res] & perm) == perm;
}

void AccessControl::printMatrix() const {
    std::lock_guard<std::mutex> lk(Console::mutex());
    std::cout << Color::BOLD << std::left << std::setw(28) << "Recurso / Objeto" << std::setw(16) << "Director"
              << std::setw(16) << "Controlador" << std::setw(16) << "Tecnico" << Color::RESET << "\n";
    std::cout << std::string(76, '-') << "\n";
    for (int i = 0; i < (int)Resource::COUNT; ++i) {
        std::cout << std::left << std::setw(28) << toString((Resource)i);
        for (int r = 0; r < 3; ++r) {
            uint8_t p = matrix_[r][i];
            std::cout << (p ? Color::GREEN : Color::GRAY) << std::setw(16) << permString(p) << Color::RESET;
        }
        std::cout << "\n";
    }
    std::cout << Color::GRAY << "R = lectura, W = escritura/modificacion, X = ejecucion" << Color::RESET << std::endl;
}

void AccessControl::printUsers() const {
    std::lock_guard<std::mutex> lk(Console::mutex());
    for (const auto& u : users_) {
        std::cout << "  " << std::left << std::setw(14) << u.username << std::setw(28) << toString(u.role)
                  << (u.locked ? "[BLOQUEADA]" : "[ACTIVA]") << "\n";
    }
    std::cout << std::flush;
}

bool Session::require(Resource r, uint8_t p, const std::string& action) const {
    if (can(r, p)) return true;
    Console::error("ACCESO DENEGADO: el rol " + toString(user.role) + " no tiene permiso " + permString(p) +
                   " sobre '" + toString(r) + "'.");
    Logger::log(LogCategory::SEGURIDAD, "ACCESO",
                "DENEGADO a " + user.username + " (" + toString(user.role) + "): " + action, false);
    return false;
}
