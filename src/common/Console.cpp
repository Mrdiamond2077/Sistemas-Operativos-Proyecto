#include "Console.h"

#include <cstdlib>
#include <iostream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif

void Console::init() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(h, &mode)) {
        SetConsoleMode(h, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

std::mutex& Console::mutex() {
    static std::mutex m;
    return m;
}

void Console::println(const std::string& text) {
    std::lock_guard<std::mutex> lk(mutex());
    std::cout << text << std::endl;
}

void Console::colored(const char* color, const std::string& text) {
    std::lock_guard<std::mutex> lk(mutex());
    std::cout << color << text << Color::RESET << std::endl;
}

void Console::header(const std::string& title) {
    std::lock_guard<std::mutex> lk(mutex());
    std::string line(title.size() + 6, '=');
    std::cout << "\n" << Color::CYAN << Color::BOLD << line << "\n"
              << "   " << title << "\n" << line << Color::RESET << std::endl;
}

void Console::ok(const std::string& text) { colored(Color::GREEN, "[OK] " + text); }
void Console::warn(const std::string& text) { colored(Color::YELLOW, "[AVISO] " + text); }
void Console::error(const std::string& text) { colored(Color::RED, "[ERROR] " + text); }

std::string Console::readLine(const std::string& prompt) {
    {
        std::lock_guard<std::mutex> lk(mutex());
        std::cout << prompt << std::flush;
    }
    std::string line;
    if (!std::getline(std::cin, line)) {
        std::cout << "\nEntrada finalizada. Saliendo..." << std::endl;
        std::exit(0);
    }
    // quitar \r (entradas redirigidas desde archivos Windows)
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    while (!line.empty() && line.front() == ' ') line.erase(line.begin());
    return line;
}

int Console::readInt(const std::string& prompt, int minValue, int maxValue, int defaultValue) {
    while (true) {
        std::string s = readLine(prompt + " [" + std::to_string(defaultValue) + "]: ");
        if (s.empty()) return defaultValue;
        try {
            size_t used = 0;
            int v = std::stoi(s, &used);
            if (used == s.size() && v >= minValue && v <= maxValue) return v;
        } catch (...) {
        }
        warn("Valor invalido. Debe estar entre " + std::to_string(minValue) + " y " +
             std::to_string(maxValue) + ".");
    }
}

bool Console::confirm(const std::string& prompt, bool defaultValue) {
    std::string s = readLine(prompt + (defaultValue ? " [S/n]: " : " [s/N]: "));
    if (s.empty()) return defaultValue;
    return s[0] == 's' || s[0] == 'S' || s[0] == 'y' || s[0] == 'Y';
}

void Console::pause() { readLine("\nPresione ENTER para continuar..."); }
