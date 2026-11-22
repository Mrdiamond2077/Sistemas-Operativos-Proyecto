#pragma once
// =============================================================================
//  MÓDULO 5 (compartido) - AccessControl.h
//  Autenticación (login) + Matriz de Control de Acceso (rol x recurso).
// =============================================================================
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

enum class Role { ADMINISTRADOR, CONTROLADOR, TECNICO };

enum class Resource {
    SIMULACION,        // simulación integrada (autorización de pistas en tiempo real)
    PLANIFICADOR_CPU,  // algoritmos de planificación de CPU
    PRIORIDADES,       // prioridades de los vuelos
    PISTAS,            // pistas / sincronización
    RADAR,             // lectura del radar (memoria del radar)
    SIM_MEMORIA,       // simulador de reemplazo de páginas
    SIM_DISCO,         // simulador de planificación de disco
    BITACORA_VUELOS,   // archivo bitacora_vuelos.log
    LOG_MEMORIA,       // archivo memoria.log
    LOG_ES,            // archivo es.log
    LOG_SEGURIDAD,     // archivo seguridad.log
    SISTEMA_ARCHIVOS,  // FAT, sistema.log, formateo
    PARAMETROS,        // parámetros del sistema
    COUNT
};

enum Perm : uint8_t { P_NONE = 0, P_READ = 1, P_WRITE = 2, P_EXEC = 4, P_ALL = 7 };

std::string toString(Role r);
std::string toString(Resource r);
std::string permString(uint8_t p);

struct User {
    std::string username;
    std::string fullName;
    uint64_t passwordHash = 0;
    Role role = Role::TECNICO;
    int failedAttempts = 0;
    bool locked = false;
};

class AccessControl {
public:
    AccessControl();
    std::optional<User> login(const std::string& username, const std::string& password);
    void loadState();                                  // recupera bloqueos desde seguridad.log
    bool unlock(const std::string& username);           // desbloqueo administrativo
    bool check(Role role, Resource res, uint8_t perm) const;
    uint8_t rights(Role role, Resource res) const;
    void printMatrix() const;
    void printUsers() const;
    static uint64_t hashPassword(const std::string& user, const std::string& password);

private:
    std::vector<User> users_;
    uint8_t matrix_[3][(int)Resource::COUNT]{};
};

// Sesión activa: el usuario autenticado + acceso a la matriz
struct Session {
    User user;
    AccessControl* ac = nullptr;
    bool can(Resource r, uint8_t p) const { return ac->check(user.role, r, p); }
    // Verifica y, si se niega, informa y registra el intento en seguridad.log
    bool require(Resource r, uint8_t p, const std::string& action) const;
};
